/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisiontree.h"
#include "engines/reevengi/hd/collisionqueryframe.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
static bool treeVector(const Math::Vector3d &v){return fabsf(v.x())<1000000 && fabsf(v.y())<1000000 && fabsf(v.z())<1000000;}
static bool validBox(const CollisionBox &box){
 if(!treeVector(box.minimum) || !treeVector(box.maximum))return false;
 for(uint a=0;a<3;++a)if(box.minimum.getData()[a]>box.maximum.getData()[a])return false;return true;
}
static bool boxesMeet(const CollisionBox &a,const CollisionBox &b){
 for(uint i=0;i<3;++i)if(a.minimum.getData()[i]>b.maximum.getData()[i] || b.minimum.getData()[i]>a.maximum.getData()[i])return false;return true;
}
static bool nodeInternal(const CollisionTreeNode &node,uint lane){return node.flags&(1U<<(lane*8+lane));}
static bool nodeLeaf(const CollisionTreeNode &node,uint lane){return node.flags&(1U<<(lane*8+lane+4));}
static bool validateTree(const CollisionTree &tree,uint leaves){
 if(tree.nodes.empty() || tree.nodes.size()>65535 || !validBox(tree.bounds) || !leaves)return false;
 Common::Array<byte> colors;colors.resize(tree.nodes.size());for(auto &v:colors)v=0;
 struct Frame {uint node,lane;};Common::Array<Frame> stack;stack.push_back({0,0});colors[0]=1;
 while(!stack.empty()){
  auto &frame=stack.back();const auto &node=tree.nodes[frame.node];
  if(frame.lane==4){colors[frame.node]=2;stack.pop_back();continue;}
  const uint lane=frame.lane++;if(!nodeInternal(node,lane) && !nodeLeaf(node,lane))continue;
  if(!validBox(node.bounds[lane]))return false;const uint child=node.child[lane];
  if(nodeInternal(node,lane)){
   if(child>=tree.nodes.size() || colors[child]==1)return false;
   if(!colors[child]){colors[child]=1;stack.push_back({child,0});}
  }else if(child>=leaves)return false;
 }
 return true;
}
bool decodeSbcCollision(const Common::Array<byte> &data,SbcCollision &scene,Common::String &error){
 error="Unsupported or malformed indexed single-object SBC";SbcCollision next;
 if(data.size()<164 || READ_BE_UINT32(data.data())!=MKTAG('S','B','C',0xff) || READ_LE_UINT32(data.data()+4)!=2011120600 || READ_LE_UINT16(data.data()+16)!=1)return false;
 const uint pairs=READ_LE_UINT32(data.data()+20),faces=READ_LE_UINT32(data.data()+24),vertices=READ_LE_UINT32(data.data()+28),attributes=READ_LE_UINT16(data.data()+18);
 if(READ_LE_UINT32(data.data()+128) || READ_LE_UINT32(data.data()+132)!=pairs || READ_LE_UINT32(data.data()+136) || READ_LE_UINT32(data.data()+140)!=faces || READ_LE_UINT32(data.data()+144) || READ_LE_UINT32(data.data()+148)!=vertices)return false;
 if(!pairs || pairs>65535 || !attributes || !decodeCollisionMesh(data,next.mesh,error))return false;
 for(uint axis=0;axis<3;++axis){next.objectBounds.minimum.getData()[axis]=READ_LE_FLOAT32(data.data()+84+axis*4);next.objectBounds.maximum.getData()[axis]=READ_LE_FLOAT32(data.data()+100+axis*4);}
 if(!validBox(next.objectBounds)){error="Invalid SBC object bounds";return false;}
 error="Invalid SBC collision hierarchy or pair table";uint64 offset=164;
 for(uint t=0;t<2;++t){
  if(offset+64>data.size())return false;const byte *header=data.data()+offset;
  if(READ_BE_UINT32(header)!=MKTAG('B','V','H','C') || READ_LE_UINT32(header+4)!=2008120100 || READ_LE_UINT32(header+8)!=1){error=Common::String::format("Unsupported SBC tree%u header",t);return false;}
  auto &tree=next.trees[t];for(uint a=0;a<3;++a){tree.bounds.minimum.getData()[a]=READ_LE_FLOAT32(header+16+a*4);tree.bounds.maximum.getData()[a]=READ_LE_FLOAT32(header+32+a*4);}
  const uint nodes=READ_LE_UINT32(header+48);if(!nodes || nodes>65535 || offset+64+uint64(nodes)*112>data.size())return false;
  tree.nodes.resize(nodes);for(uint i=0;i<nodes;++i){const byte *row=header+64+i*112;auto &node=tree.nodes[i];node.flags=READ_LE_UINT32(row);
   for(uint lane=0;lane<4;++lane){node.child[lane]=READ_LE_UINT16(row+4+lane*2);for(uint a=0;a<3;++a){node.bounds[lane].minimum.getData()[a]=READ_LE_FLOAT32(row+16+a*16+lane*4);node.bounds[lane].maximum.getData()[a]=READ_LE_FLOAT32(row+64+a*16+lane*4);}}
  }
  if(!validateTree(tree,t ? 1U : pairs)){error=Common::String::format("Invalid SBC tree%u topology or bounds",t);return false;}offset+=64+uint64(nodes)*112;
 }
 const uint64 attributeStart=offset+uint64(faces)*32+uint64(vertices)*16,pairStart=attributeStart+uint64(attributes)*32;
 if(pairStart+uint64(pairs)*10!=data.size()){error="SBC pair table span differs";return false;}
 for(uint i=0;i<pairs;++i){const byte *row=data.data()+pairStart+i*10;CollisionPair pair;
  pair.face[0]=READ_LE_UINT16(row);pair.face[1]=READ_LE_UINT16(row+2);pair.edgeData[0]=READ_LE_UINT16(row+4);pair.edgeData[1]=READ_LE_UINT16(row+6);pair.attribute=READ_LE_UINT16(row+8);
  if(pair.face[0]>=faces || (pair.face[1]!=65535 && pair.face[1]>=faces) || pair.attribute>=attributes){error=Common::String::format("Invalid SBC pair%u face or attribute reference",i);return false;}
  if(pair.face[1]!=65535 && (byte(pair.edgeData[0])>=6 || byte(pair.edgeData[0]>>8)>=6 || byte(pair.edgeData[1])>=6)){error="Invalid SBC pair seam vertex reference";return false;}
  pair.category=READ_LE_UINT32(data.data()+attributeStart+uint64(pair.attribute)*32);
  pair.materialFlags=READ_LE_UINT32(data.data()+attributeStart+uint64(pair.attribute)*32+4);pair.materialFlagsKnown=true;next.pairs.push_back(pair);
 }
 scene=next;error.clear();return true;
}
bool queryCollisionTree(const CollisionTree &tree,const CollisionBox &box,uint leafCount,Common::Array<uint> &leaves){
 if(tree.nodes.empty() || !leafCount || !validBox(box))return false;
 Common::Array<uint> stack,next;stack.push_back(0);uint visits=0;
 while(!stack.empty()){
  const uint index=stack.back();stack.pop_back();if(index>=tree.nodes.size() || ++visits>1000000)return false;
  const auto &node=tree.nodes[index];
  for(uint lane=0;lane<4;++lane){
   if(!nodeInternal(node,lane) && !nodeLeaf(node,lane))continue;
   if(!validBox(node.bounds[lane]))return false;if(!boxesMeet(node.bounds[lane],box))continue;
   const uint child=node.child[lane];
   if(nodeInternal(node,lane)){if(child>=tree.nodes.size())return false;stack.push_back(child);}
   else{if(child>=leafCount)return false;next.push_back(child);}
  }
 }
 leaves=next;return true;
}
static bool priorWorldNormal(CollisionTriangleSelection &selection,const CollisionQueryFrame *frame) {
 return !frame || collisionQueryWorldNormal(*frame,selection.sweep.outwardNormal,selection.sweep.outwardNormal);
}
bool querySbcSphere(const SbcCollision &scene,const CollisionBox &bounds,const Math::Vector3d &position,float radius,
 const Math::Vector3d &movement,uint32 mask,const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,SbcSphereResult &result,bool *changed,
 const CollisionQueryFrame *priorFrame,const CollisionQueryFrame *candidateFrame){
 if(!treeVector(position) || !treeVector(movement) || !(radius>=0 && radius<10000))return false;
 Common::Array<uint> leaves;if(!queryCollisionTree(scene.trees[0],bounds,scene.pairs.size(),leaves))return false;
 auto next=result;bool replaced=false;
 for(uint id:leaves){const auto &pair=scene.pairs[id];if(!collisionAttributeMatches(mask,pair.category))continue;
  for(uint side=0;side<2;++side){const uint face=pair.face[side];if(face==65535 && side)continue;if(face>=scene.mesh.triangles.size())return false;
   auto triangle=scene.mesh.triangles[face];triangle.collisionFlags=pair.category;Math::Vector3d vertices[3];
   for(uint c=0;c<3;++c){if(triangle.vertex[c]>=scene.mesh.vertices.size())return false;vertices[c]=scene.mesh.vertices[triangle.vertex[c]];}
   auto selection=next.selected;if(!priorWorldNormal(selection,replaced ? candidateFrame:priorFrame))return false;
   bool accepted=false;if(!accumulateSphereTriangle(vertices,triangle,position,radius,movement,rules,mode,tolerance,frontOnly,selection,accepted))return false;
   if(accepted){next.selected=selection;next.pair=id;next.face=face;replaced=true;}
  }
 }
 result=next;if(changed)*changed=replaced;return true;
}
bool querySbcSphereRecovery(const SbcCollision &scene,const CollisionBox &bounds,const Math::Vector3d &position,float radius,
 const Math::Vector3d &movement,uint32 mask,const CollisionSurfaceRules &rules,uint16 mode,float tolerance,bool frontOnly,SbcSphereResult &result,bool *changed,
 const CollisionQueryFrame *priorFrame,const CollisionQueryFrame *candidateFrame){
 if(!treeVector(position) || !treeVector(movement) || !(radius>=0 && radius<10000))return false;
 Common::Array<uint> leaves;if(!queryCollisionTree(scene.trees[0],bounds,scene.pairs.size(),leaves))return false;
 auto next=result;bool replaced=false;
 for(uint id:leaves){const auto &pair=scene.pairs[id];if(!collisionAttributeMatches(mask,pair.category))continue;
  const uint count=pair.face[1]==65535 ? 1:2;SceneTriangle triangles[2];Math::Vector3d vertices[6];
  for(uint side=0;side<count;++side){const uint face=pair.face[side];if(face>=scene.mesh.triangles.size())return false;
   triangles[side]=scene.mesh.triangles[face];triangles[side].collisionFlags=pair.category;
   for(uint c=0;c<3;++c){const uint vertex=triangles[side].vertex[c];if(vertex>=scene.mesh.vertices.size())return false;vertices[side*3+c]=scene.mesh.vertices[vertex];}
  }
  auto selection=next.selected;if(!priorWorldNormal(selection,replaced ? candidateFrame:priorFrame))return false;
  bool accepted=false;uint selected=0;
  if(count==1){if(!accumulateSphereTriangle(vertices,triangles[0],position,radius,movement,rules,mode,tolerance,frontOnly,selection,accepted))return false;}
  else{const byte seam[]={byte(pair.edgeData[0]),byte(pair.edgeData[0]>>8),byte(pair.edgeData[1])};
   if(!accumulateSpherePair(vertices,triangles,seam,position,radius,movement,rules,mode,tolerance,frontOnly,selection,selected,accepted))return false;
  }
  if(accepted){next.selected=selection;next.pair=id;next.face=pair.face[selected];replaced=true;}
 }
 result=next;if(changed)*changed=replaced;return true;
}
} }
