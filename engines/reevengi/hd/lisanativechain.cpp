/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "lisanativechain.h"
#include "collisionrootmotion.h"
#include "cabinnativepost.h"
#include "render.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
float product(float a,float b){volatile float value=a*b;return value;}
float add(float a,float b){volatile float value=a+b;return value;}
}
LisaNativeChain::LisaNativeChain(LisaNativeActor&p):_parent(p){
 cabinNativeConstructIdentity5F66C0(p._engine._nativeActorSerial,_life);
 cabinNativeIdentityBits(_life,0xfffffcdfU,0xc0U);_life.handle.high=0xffff0000U;_life.query=0xa2;
 //693B90 ->680CF0 ->46CA30 ->46C6A0: the actual actor body is
 //nonbox111E=0, zero offset and10 extents. Its local actor40/rotation
 //remain constructor zero after47F4E0 attaches the chain to parent22.
 //World chain points/skin bounds are separate and never become this body.
 _routeBody.extentX=_routeBody.extentY=_routeBody.extentZ=10;
}
LisaNativeChain::~LisaNativeChain(){retire();}
bool LisaNativeChain::currentParent()const{
 if(_retired||!_parent.bound()||!_parent._motion.published)return false;
 const auto binding=_parent._engine._nativeActorLives.resolve4EC610(_parentIdentity);
 return binding.life==&_parent._life&&binding.owner==&_parent;
}
bool LisaNativeChain::bound()const{
 if(!_bound||_retired||!_life.present||(_life.stateLow3()!=1&&_life.stateLow3()!=2))return false;
 const auto binding=_parent._engine._nativeActorLives.resolve4EC610(_life.handle);
 return binding.life==&_life&&binding.owner==this;
}
bool LisaNativeChain::removeVirtual3C(){
 if(!_bound||_retired||!_life.present)return false;
 class Host final:public CabinNativeRemovalHost{
  const void *_linked;
 public:explicit Host(const void*p):_linked(p){}
  bool removeLinkedFB4(Common::String&e)override{if(!_linked)return true;e="Reached chain linkedFB4 needs its actual removal owner";return false;}
 }host(_linkedFB4);
 auto&e=_parent._engine;
 //694180 removes the actor BEFORE its unit. The main may already be
 //unregistered; currentParent() is deliberately not a removal precondition.
 if(!removeCabinNative5F6880(_life,&e._nativeActorLives,host,e._status))return false;
 if(_unitPresent)removeChainUnit7C35A0(_unit,_callbacks,_life.flags0C);
 return true;
}
bool LisaNativeChain::retire(){
 if(_retired)return true;auto&e=_parent._engine;
 if((_life.handle.high>>16)!=0xffffU){if(!e._nativeActorLives.unregister4EC260(_life,e._status))return false;_life.handle.high|=0xffff0000U;}
 cabinNativeMarkRemovedFlags5356A0(_life);if(_unitPresent)unbindChainUnitA0A250(_unit,_callbacks,_life.flags0C);_unitPresent=false;_life.present=false;_bound=false;_retired=true;return true;
}
bool LisaNativeChain::setQuery(uint32 mask,bool set){if(!bound()||!currentParent())return false;if(set)_life.query|=mask;else _life.query&=~mask;return true;}
const RouteActorBox*LisaNativeChain::routeBody()const{return bound()&&currentParent()&&_life.present?&_routeBody:nullptr;}
bool LisaNativeChain::bind(uint selector){
 auto&e=_parent._engine;const auto&a=_parent._resources->assets;
 if(_bound||_retired||!_parent.bound()||selector!=22||a.chainParentJoint!=22||a.chain.groups.size()!=1||a.chain.nodes.size()!=8||a.chainModel.bones.size()!=9||a.parentCollisionA.size()!=5||a.parentCollisionB.size()!=5)return false;
 const auto&g=a.chain.groups[0];
 // Admit the original Cabin resource profile only. Other chain families need
 // their own model callbacks, angle/segment shapes and inter-group owners.
 if(a.chain.attributes||g.first||g.count!=8||g.attributes!=0x240f||a.chainNodes.nodes.size()!=8)return false;
 for(const auto&n:a.chain.nodes)if(n.flags[5]!=1||n.flags[6]!=1)return false;
 _parentIdentity=_parent._life.handle;
 Math::Matrix4 anchor;if(!_parent.worldJoint(22,false,anchor))return false;
 _joints.resize(a.chainModel.bones.size());
 for(uint b=0;b<_joints.size();++b){const auto&bone=a.chainModel.bones[b];_joints[b]=(bone.parent==255?anchor:_joints[bone.parent])*bone.localBind;}
 for(uint n=0;n<8;++n){const uint b=a.chainNodes.nodes[n];if(b>=_joints.size())return false;
  ChainPoint point;point.position=point.previous=point.beforeForces=_joints[b].getPosition();ChainFrame frame;frame.frame=_joints[b];
  if(n+1<8){const auto direction=a.chainModel.bones[a.chainNodes.nodes[n+1]].localBind.getPosition();point.length=direction.length();if(!(point.length>0))return false;frame.restDirection=direction/point.length;}
  _points.push_back(point);_frames.push_back(frame);
 }
 _life.present=true;_life.flags0C=1;_life.query|=1;bool registered=false;
 if(!e._nativeActorLives.register4EC3A0(_life,this,_life.handle.low,0,registered,e._status)||!registered){_life.present=false;return false;}
 _life.flags0C|=0xc00;
 // A0A700 per-node modifiers and A0A780 unit modifier attach to this
 // SAME owned physical skeleton. No second pose, points or physics clock.
 _callbacks.modelOwner=&_joints;memset(_callbacks.animationMap,255,256);
 for(uint b=0;b<a.chainModel.bones.size();++b){const auto&bone=a.chainModel.bones[b];_callbacks.animationMap[bone.animationId]=b;_callbacks.parents.push_back(bone.parent==255?-1:int(bone.parent));_callbacks.heads.push_back(-1);_callbacks.flags94.push_back(0);}
 _callbacks.nodes.resize(9);_unit.parent54=this;_unit.root=8;
 _callbacks.nodes[8].flags48=a.chain.callbackFlags48;_callbacks.nodes[8].priority50=a.chain.callbackPriority50;
 ChainGroupLife group;group.owner4=&_unit;group.count=8;_unit.groups.push_back(group);_unitPresent=true;
 for(uint n=0;n<8;++n)if(!registerChainCallback7C37A0(_callbacks,n,a.chain.nodes[n].animationId,_life.flags0C))return false;
 _unit.groups[0].active18=true;
 if(!registerChainUnitRoot7C37A0(_unit,_callbacks,a.chain.nodes[0].animationId,_life.flags0C))return false;
 _bound=true;_parentEpoch=_parent._motion.worldEpoch;
 return publish();
}
bool LisaNativeChain::sceneContacts(){
 auto&e=_parent._engine;const auto&a=_parent._resources->assets;
 const auto&families=e._roomCollision->lineRegistries;
 if(!families.bound||families.roots!=&e._roomCollision->registry||!families.secondary.empty()||!families.shapes.empty()||!families.models.empty()||!families.finalEntries.empty())return false;
 auto profile=sourceYawnSegmentSphereProfile();profile.filter.groupMask=2;profile.filter.triangleMask=0x100;profile.filter.bucketMask=1;
 const auto manager=sourceYawnSphereManager();
 auto config=profile.motion;config.shape.type=5;config.slide.rules=manager.rules;config.slide.staticStop=manager.staticStop;config.slide.dynamicStop=manager.dynamicStop;
 config.speedBoundary=manager.speedBoundary;config.smallMotionSquared=manager.smallMotionSquared;config.slowDot=manager.slowDot;config.fastDot=manager.fastDot;
 config.margin=config.overlapAllowance;
 //9341A0: actual sphere796A10, from the pre-force130 point to the current
 // A0 target; source bit4 records collision, followed by92FBE0 response.
 for(uint n=0;n<8;++n){const auto&node=a.chain.nodes[n];if(!node.radius)continue;
  config.shape.radius=node.radius;CollisionMotionState state;state.slide.position=_points[n].beforeForces;state.slide.movement=_points[n].position-state.slide.position;state.slide.adjustContact=true;
  if(!resolveCollisionRootSphereMotion(e._roomCollision->registry,profile.filter,0,2,true,profile.callbacks,config,state))return false;
  if(state.flags){_points[n].contactFlags|=4;if(!applyChainContact(a.chain,0,n,state.resolved-_points[n].position,_points[n]))return false;++_contacts;}
 }
 return true;
}
bool LisaNativeChain::limitEdges(){
 const auto&a=_parent._resources->assets;auto q=_parent._body.profile;
 q.filter.groupMask=2;q.filter.triangleMask=0x100;q.filter.bucketMask=1;
 // Actual693D20 override: clamp every overlength edge, then test the
 // shortened point BACK toward its predecessor; offset hit by node radius.
 for(uint n=1;n<8;++n){auto delta=_points[n].position-_points[n-1].position;
  const float length=sqrtf(add(add(product(delta.x(),delta.x()),product(delta.y(),delta.y())),product(delta.z(),delta.z()))),rest=_points[n-1].length;
  if(!std::isfinite(length)||!std::isfinite(rest))return false;if(length<=rest)continue;
  //693DEE..693E1C normalizes first, THEN multiplies by rest length.
  //delta*(rest/length) reassociates the original scalar SSE rounding.
  if(length>=1.1920928955078125e-7f){const float inverse=1.f/length;for(uint k=0;k<3;++k)delta.getData()[k]=product(delta.getData()[k],inverse);}
  Math::Vector3d point;for(uint k=0;k<3;++k)point.getData()[k]=add(product(delta.getData()[k],rest),_points[n-1].position.getData()[k]);LisaGroundHit hit;
  if(!_parent.queries().line(q,point,_points[n-1].position,false,hit))return false;
  if(hit.classification)for(uint k=0;k<3;++k)point.getData()[k]=add(product(hit.normal.getData()[k],a.chain.nodes[n].radius),hit.point.getData()[k]);
  _points[n].position=point;
 }
 return true;
}
bool LisaNativeChain::publish(){
 if(!currentParent())return false;const auto&a=_parent._resources->assets;Math::Matrix4 anchor;if(!_parent.worldJoint(22,false,anchor))return false;
 const uint root=a.chainNodes.nodes[0];
 _joints.resize(a.chainModel.bones.size());
 for(uint b=0;b<_joints.size();++b){const auto&bone=a.chainModel.bones[b];_joints[b]=(bone.parent==255?anchor:_joints[bone.parent])*bone.localBind;}
 const auto&bone=a.chainModel.bones[root];const auto reference=bone.parent==255?anchor:_joints[bone.parent];
 for(uint n=0;n<8;++n){
  if(!_unitPresent||!_unit.groups[0].active18||_callbacks.modelOwner!=&_joints||_callbacks.nodes[n].physical!=int(a.chainNodes.nodes[n]))return false;
  _frames[n].frame.setPosition(_points[n].position);
 }
 if(!finalizeChainFrames(a.chain,0,reference,false,_points,_frames))return false;
 for(uint n=0;n<8;++n)_joints[a.chainNodes.nodes[n]]=_frames[n].frame;
 Common::Array<Math::Matrix4> skin;for(uint b=0;b<_joints.size();++b)skin.push_back(_joints[b]*a.chainModel.bones[b].inverseBind);
 Common::Array<Math::Vector3d> vertices,normals;
 for(uint v=0;v<a.chainModel.mesh.vertices.size();++v){Math::Vector3d point;const auto&weights=a.chainModel.mesh.skin[v];
  for(uint k=0;k<ARRAYSIZE(weights.weight);++k)if(weights.weight[k]){if(weights.bone[k]>=skin.size())return false;auto p=a.chainModel.mesh.vertices[v];skin[weights.bone[k]].transform(&p,true);point+=p*weights.weight[k];}
  for(uint k=0;k<3;++k)if(!std::isfinite(point.getData()[k]))return false;vertices.push_back(point);
 }
 if(!poseNormals(a.chainModel.mesh,a.chainModel.bones,_joints,normals))return false;
 _vertices=vertices;_normals=normals;_parentEpoch=_parent._motion.worldEpoch;return true;
}
bool LisaNativeChain::reposition(){
 if(!bound()||!currentParent())return false;return publish();
}
bool LisaNativeChain::advanceGroup(float seconds){
 const auto&a=_parent._resources->assets;
 Math::Matrix4 anchor;if(!_parent.worldJoint(22,false,anchor))return false;
 // Only pinned points follow the new pose. Other nodes retain their world
 // inertia; publishing a parent placement must never reset the chain history.
 Math::Matrix4 current[9];for(uint b=0;b<a.chainModel.bones.size();++b){const auto&bone=a.chainModel.bones[b];current[b]=(bone.parent==255?anchor:current[bone.parent])*bone.localBind;}
 for(uint n=0;n<8;++n)if(a.chain.nodes[n].flags[1])_points[n].position=current[a.chainNodes.nodes[n]].getPosition();
 ChainBinding collision;collision.collisionA=a.parentCollisionA;collision.collisionB=a.parentCollisionB;
 Common::Array<ChainCapsule> capsules;if(!buildChainCapsules(a.chain,collision,_parent._motion.published->worldJoints,1,capsules))return false;
 _clock+=MIN(seconds,.05000000074505806f);
 //92C860 uses a strict greater-than threshold, with the final fractional
 // step retained. Original CTC has one pass of each applicable solver.
 while(_clock>a.chain.step){ChainForceInput force;force.delta=a.chain.step;force.previousDelta=_previousDelta;
  for(auto&p:_points)p.contactFlags=0;
  if(!advanceChainForces(a.chain,0,force,_points))return false;
  for(uint pass=0;pass<a.chain.iterations[0];++pass)if(!solveChainStretch(a.chain,0,_points))return false;
  for(uint pass=0;pass<a.chain.iterations[3];++pass)if(!resolveChainSelfContacts(a.chain,0,1,_points))return false;
  for(uint pass=0;pass<a.chain.iterations[2];++pass)if(!resolveChainBodyContacts(a.chain,0,capsules,_points))return false;
  for(uint pass=0;pass<a.chain.iterations[4];++pass)if(!sceneContacts())return false;
  _previousDelta=force.delta;_clock-=a.chain.step;++_steps;
 }
 return true;
}
bool LisaNativeChain::advance(float seconds){
 if(!bound()||!currentParent()||!_unitPresent||!_unit.groups[0].active18||!(seconds>=0&&seconds<=.1f))return false;
 const auto&a=_parent._resources->assets;
 // Unit virtual54=A0A6A0 assigns group modifiers priority(root+1).
 // The actual original resource therefore runs693D20 BEFORE node0's
 //929C60/92C860 force steps, once even on a zero-substep model frame.
 // The actual registered list determines callback order and whether the
 // callbacks run. Frame finalization still uses the admitted chain path;
 // this is not a replacement for the full source hierarchy dispatcher.
 for(int at=_callbacks.heads[a.chainNodes.nodes[0]];at>=0;at=_callbacks.nodes[at].next){
  if(at==0){if(!advanceGroup(seconds))return false;}
  else if(uint(at)==_unit.root){if(!limitEdges())return false;}
  else return false;
 }
 return publish();
}
void LisaNativeChain::draw(Graphics::Surface&screen,const RoomProjection&projection,Common::Array<float>&depth,const ActorFlash&flash){
 if(!bound()||!currentParent()||!(_life.query&2)||!(_parent._life.query&2)||_vertices.empty())return;const auto&m=_parent._resources->assets.chainModel;
 drawPlayer(screen,m.mesh,projection,Math::Vector3d(),0,depth,_parent._engine._showTextures?&m.materials:nullptr,_parent._engine._showTextures?&m.textures:nullptr,&_vertices,&flash,&_normals);
}
} }
