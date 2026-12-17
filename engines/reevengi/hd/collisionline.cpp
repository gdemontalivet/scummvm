/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionline.h"
namespace Reevengi { namespace HD {
static float mul(float a,float b) { volatile float r=a*b;return r; }
static float add(float a,float b) { volatile float r=a+b;return r; }
static float dotYX(const Math::Vector3d &a,const Math::Vector3d &b) {
 return add(add(mul(a.y(),b.y()),mul(a.x(),b.x())),mul(a.z(),b.z()));
}
static float dotXY(const Math::Vector3d &a,const Math::Vector3d &b) {
 return add(add(mul(a.x(),b.x()),mul(a.y(),b.y())),mul(a.z(),b.z()));
}
static bool finite(float v) { return v>=-3.4028234663852886e+38f && v<=3.4028234663852886e+38f; }
static bool vector(const Math::Vector3d &v) { return finite(v.x()) && finite(v.y()) && finite(v.z()); }
static bool valid(const CollisionLineQuery &q,const CollisionLineSelection &s) {
 return !q.edgeContact && vector(q.origin) && vector(q.movement) && vector(q.direction) &&
  finite(q.length) && q.length>=0 && finite(s.fraction);
}
static Math::Vector3d point(const CollisionLineQuery &q,float f) {
 return Math::Vector3d(add(mul(q.movement.x(),f),q.origin.x()),
  add(mul(q.movement.y(),f),q.origin.y()),add(mul(q.movement.z(),f),q.origin.z()));
}
static void publish(const CollisionLineQuery &q,const Math::Vector3d &p,const Math::Vector3d &n,
 float offset,float f,CollisionLineSelection &s) {
 s.point=p;s.normal=q.direction*-1;s.plane.normal=n;s.plane.offset=offset;s.fraction=f;s.hit=true;
}
// a471a0. The strict region comparisons deliberately accept seam boundaries.
static uint region(const Math::Vector3d &a,const Math::Vector3d &b,const Math::Vector3d &c,const Math::Vector3d &p) {
 const auto ab=b-a,ac=c-a,ap=p-a;
 const float aa=dotYX(ab,ab),abac=dotYX(ac,ab),cc=dotYX(ac,ac),d=dotYX(ap,ab),e=dotYX(ap,ac);
 const float u=mul(d,cc)-mul(e,abac),v=mul(e,aa)-mul(d,abac);
 if(mul(cc,aa)-mul(abac,abac)<add(v,u))return u<0 ? 6:(v<0 ? 5:4);
 if(u<0)return v<0 ? 3:2;
 return v<0 ? 1:0;
}
static float edgeSide(const Math::Vector3d &a,const Math::Vector3d &b,const Math::Vector3d &p,const Math::Vector3d &n,bool last) {
 const auto e=b-a,r=a-p;
 const float x=mul(e.z(),r.y())-mul(e.y(),r.z());
 const float y=mul(e.x(),r.z())-mul(e.z(),r.x());
 const float z=mul(e.y(),r.x())-mul(e.x(),r.y());
 // The third edge sums Y then X; the first two sum X then Y.
 return last ? add(add(mul(y,n.y()),mul(x,n.x())),mul(z,n.z())):
  add(add(mul(x,n.x()),mul(y,n.y())),mul(z,n.z()));
}
bool accumulateCollisionLineTriangle(const Math::Vector3d vertices[3],const Math::Vector3d &normal,
 const CollisionLineQuery &q,CollisionLineSelection &state,bool &accepted) {
 if(!vertices || !valid(q,state) || !vector(normal))return false;
 for(uint i=0;i<3;++i)if(!vector(vertices[i]))return false;
 const float offset=-dotYX(vertices[0],normal),denom=dotXY(normal,q.movement);
 if((!q.twoSided && denom>0) || fabsf(denom)<.0001f){accepted=false;return true;}
 // a481f0's SSE groups the final Z term with the offset before adding XY.
 const float distance=add(add(mul(normal.x(),q.origin.x()),mul(normal.y(),q.origin.y())),
  add(mul(normal.z(),q.origin.z()),offset));
 const float f=mul(-1.f/denom,distance);
 if(f>state.fraction || f<0 || f>1){accepted=false;return true;}
 const auto p=point(q,f);
 for(uint edge=0;edge<3;++edge)if(edgeSide(vertices[edge],vertices[(edge+1)%3],p,normal,edge==2)<-.1f){accepted=false;return true;}
 auto next=state;publish(q,p,normal,offset,f,next);state=next;accepted=true;return true;
}
bool accumulateCollisionLinePair(const Math::Vector3d vertices[6],const Math::Vector3d &normal,
 const byte seam[4],const CollisionLineQuery &q,CollisionLineSelection &state,uint &selected,bool &accepted) {
 if(!vertices || !seam || !valid(q,state) || !vector(normal))return false;
 for(uint i=0;i<6;++i)if(!vector(vertices[i]))return false;
 if(seam[0]>=6 || seam[1]>=6 || seam[2]>=6 || seam[3]>=3)return false;
 const float offset=-dotYX(normal,vertices[0]),facing=dotYX(normal,q.direction);
 if((!q.twoSided && facing>0) || fabsf(facing)<.0001f){accepted=false;return true;}
 const float denom=dotYX(q.movement,normal),distance=add(dotXY(normal,q.origin),offset);
 const float f=mul(-1.f/denom,distance);
 if(f>state.fraction || f<0 || f>1){accepted=false;return true;}
 const auto p=point(q,f);uint side=0;
 if(region(vertices[seam[0]],vertices[seam[1]],vertices[seam[2]],p)) {
  if(region(vertices[seam[0]],vertices[seam[1]],vertices[3+seam[3]],p)){accepted=false;return true;}
  side=1;
 }
 auto next=state;publish(q,p,normal,offset,f,next);state=next;selected=side;accepted=true;return true;
}
static bool validBox(const CollisionBox &box) {
 if(!vector(box.minimum) || !vector(box.maximum))return false;
 for(uint a=0;a<3;++a)if(box.minimum.getData()[a]>box.maximum.getData()[a])return false;
 return true;
}
static bool lineBox(const CollisionBox &box,const Math::Vector3d &middle,const Math::Vector3d &half) {
 float delta[3],extent[3],absolute[3];
 for(uint a=0;a<3;++a) {
  const float center=mul(add(box.maximum.getData()[a],box.minimum.getData()[a]),.5f);
  delta[a]=middle.getData()[a]-center;extent[a]=box.maximum.getData()[a]-center;absolute[a]=fabsf(half.getData()[a]);
  if(fabsf(delta[a])>add(absolute[a],extent[a]))return false;
 }
 const float epsilon=1.1920928955078125e-7f;
 if(fabsf(mul(half.y(),delta[0])-mul(half.x(),delta[1]))>
  add(mul(add(absolute[0],epsilon),extent[1]),mul(add(absolute[1],epsilon),extent[0])))return false;
 if(fabsf(mul(half.z(),delta[1])-mul(delta[2],half.y()))>
  add(mul(add(absolute[2],epsilon),extent[1]),mul(add(absolute[1],epsilon),extent[2])))return false;
 if(fabsf(mul(delta[2],half.x())-mul(half.z(),delta[0]))>
  add(mul(add(absolute[2],epsilon),extent[0]),mul(add(absolute[0],epsilon),extent[2])))return false;
 return true;
}
bool queryCollisionLineTree(const CollisionTree &tree,const Math::Vector3d &from,const Math::Vector3d &to,
 uint leafCount,Common::Array<uint> &leaves) {
 if(tree.nodes.empty() || !leafCount || !vector(from) || !vector(to))return false;
 Math::Vector3d middle,half;
 for(uint a=0;a<3;++a){middle.getData()[a]=mul(add(from.getData()[a],to.getData()[a]),.5f);half.getData()[a]=to.getData()[a]-middle.getData()[a];}
 Common::Array<uint> stack,next;stack.push_back(0);uint visits=0;
 while(!stack.empty()) {
  const uint index=stack.back();stack.pop_back();if(index>=tree.nodes.size() || ++visits>1000000)return false;
  const auto &node=tree.nodes[index];
  for(uint lane=0;lane<4;++lane) {
   const bool internal=(node.flags&(1U<<(lane*8+lane)))!=0,leaf=(node.flags&(1U<<(lane*8+lane+4)))!=0;
   if(!internal && !leaf)continue;
   if(!validBox(node.bounds[lane]))return false;
   if(!lineBox(node.bounds[lane],middle,half))continue;
   const uint child=node.child[lane];
   if(internal){if(child>=tree.nodes.size())return false;stack.push_back(child);}
   else{if(child>=leafCount)return false;next.push_back(child);}
  }
 }
 leaves=next;return true;
}
static bool fold(const SbcCollision &scene,const Common::Array<uint> &leaves,const CollisionLineQuery &query,
 uint32 mask,SbcLineResult &result,bool *changed) {
 auto next=result;bool replaced=false;
 for(uint id:leaves) {
  if(id>=scene.pairs.size())return false;
  const auto &pair=scene.pairs[id];if(!collisionAttributeMatches(mask,pair.category))continue;
  const uint count=pair.face[1]==65535 ? 1:2;Math::Vector3d vertices[6],normal;
  for(uint side=0;side<count;++side) {
   const uint face=pair.face[side];if(face>=scene.mesh.triangles.size())return false;
   const auto &triangle=scene.mesh.triangles[face];if(!side)normal=triangle.surfaceNormal;
   for(uint v=0;v<3;++v){if(triangle.vertex[v]>=scene.mesh.vertices.size())return false;vertices[side*3+v]=scene.mesh.vertices[triangle.vertex[v]];}
  }
  auto selection=next.selected;bool accepted=false;uint side=0;
  if(count==1) {
   if(!accumulateCollisionLineTriangle(vertices,normal,query,selection,accepted))return false;
  } else {
   const byte seam[]={byte(pair.edgeData[0]),byte(pair.edgeData[0]>>8),byte(pair.edgeData[1]),byte(pair.edgeData[1]>>8)};
   if(!accumulateCollisionLinePair(vertices,normal,seam,query,selection,side,accepted))return false;
  }
  if(accepted){next.selected=selection;next.selected.category=pair.category;next.pair=id;next.face=pair.face[side];replaced=true;}
 }
 result=next;if(changed)*changed=replaced;return true;
}
bool querySbcLine(const SbcCollision &scene,const CollisionBox &bounds,const CollisionLineQuery &query,
 uint32 mask,SbcLineResult &result,bool *changed) {
 if(!valid(query,result.selected))return false;
 Common::Array<uint> leaves;if(!queryCollisionTree(scene.trees[0],bounds,scene.pairs.size(),leaves))return false;
 return fold(scene,leaves,query,mask,result,changed);
}
bool querySbcLine(const SbcCollision &scene,const CollisionBox &bounds,const Math::Vector3d endpoints[2],
 uint cullingKind,const CollisionLineQuery &query,uint32 mask,SbcLineResult &result,bool *changed) {
 if(cullingKind==7)return querySbcLine(scene,bounds,query,mask,result,changed);
 if(cullingKind!=2 || !endpoints || !valid(query,result.selected))return false;
 Common::Array<uint> leaves;if(!queryCollisionLineTree(scene.trees[0],endpoints[0],endpoints[1],scene.pairs.size(),leaves))return false;
 return fold(scene,leaves,query,mask,result,changed);
}
} }
