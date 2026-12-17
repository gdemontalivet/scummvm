/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionlinebounds.h"
namespace Reevengi { namespace HD {
static bool finite(float v) {return v>=-1.e30f && v<=1.e30f;}
static bool point(const Math::Vector3d &p) {return finite(p.x()) && finite(p.y()) && finite(p.z());}
static bool boxValid(const CollisionBox &b) {
 if(!point(b.minimum) || !point(b.maximum))return false;
 for(uint a=0;a<3;++a)if(b.minimum.getData()[a]>b.maximum.getData()[a])return false;
 return true;
}
static float mul(float a,float b) {volatile float v=a*b;return v;}
bool collisionLineIntersectsBox(const CollisionBox &box,const Math::Vector3d &first,
 const Math::Vector3d &second,bool &hit) {
 if(!boxValid(box) || !point(first) || !point(second))return false;
 const auto delta=second-first;
 const float squared=(mul(delta.y(),delta.y())+mul(delta.x(),delta.x()))+mul(delta.z(),delta.z());
 if(!finite(squared))return false;
 if(squared<1.1920928955078125e-7f) {
  bool inside=true;
  for(uint a=0;a<3;++a)inside=inside && first.getData()[a]>=box.minimum.getData()[a] && first.getData()[a]<=box.maximum.getData()[a];
  hit=inside;return true;
 }
 const float reciprocal=1.f/sqrtf(squared);
 float near=-3.4028234663852886e+38f,far=3.4028234663852886e+38f;
 const uint axes[]={0,2,1};
 for(uint axis:axes) {
  const float direction=mul(delta.getData()[axis],reciprocal);
  const float start=first.getData()[axis],lo=box.minimum.getData()[axis],hi=box.maximum.getData()[axis];
  if(fabsf(direction)<.0010000000474974513f) {
   if(start<lo || start>hi){hit=false;return true;}
   continue;
  }
  const float inverse=1.f/direction;
  const float a=mul(lo-start,inverse),b=mul(hi-start,inverse),end=mul(delta.getData()[axis],inverse);
  if((a<0 && b<0) || (end<a && end<b)){hit=false;return true;}
  near=MAX(near,MIN(a,b));far=MIN(far,MAX(a,b));
  if(far<near){hit=false;return true;}
 }
 hit=true;return true;
}
bool queryCollisionLineRegistryTree(const CollisionRegistryTree &tree,
 const Math::Vector3d &first,const Math::Vector3d &second,uint proxyCount,Common::Array<uint> &proxies) {
 if(!point(first) || !point(second))return false;
 Common::Array<uint> next,stack;
 if(tree.root==~0U){proxies=next;return true;}
 if(tree.root>=tree.nodes.size() || !tree.nodes[tree.root].active)return false;
 bool meets=false;
 if(!collisionLineIntersectsBox(tree.nodes[tree.root].bounds,first,second,meets))return false;
 if(!meets){proxies=next;return true;}
 stack.push_back(tree.root);uint visits=0;
 while(!stack.empty()) {
  const uint id=stack.back();stack.pop_back();
  if(id>=tree.nodes.size() || !tree.nodes[id].active || ++visits>1000000)return false;
  const auto &node=tree.nodes[id];
  if(node.right==~0U) {
   if(node.left>=proxyCount)return false;next.push_back(node.left);
  }else for(uint child:{node.left,node.right}) {
   if(child>=tree.nodes.size() || !tree.nodes[child].active ||
      !collisionLineIntersectsBox(tree.nodes[child].bounds,first,second,meets))return false;
   if(meets)stack.push_back(child);
  }
 }
 proxies=next;return true;
}
} }
