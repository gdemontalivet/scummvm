/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisanativelegs.h"
#include "engine.h"
#include "cabinlegtrig.h"
#include "animation.h"
#include "collisionlinescenepublish.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String&e,const char*s){e=s;return false;}
class NoCallbacks:public CollisionLineScenePublicationHost {
 bool notifyPrimaryLineSceneSelection(CollisionLineSceneIdentity&,bool&,uint32)override{return false;}
 bool notifyFallbackLineSceneSelection(CollisionLineSceneResult&,bool&,uint32)override{return false;}
 bool finalLineSceneCategory(const CollisionLineSceneIdentity&,uint32&)override{return false;}
};
bool flags(const CollisionLineScene&scene,const CollisionLineSceneIdentity&scope,uint32&out){
 const SbcCollision*resource=nullptr;
 if(scope.kind==kCollisionLineRoot&&scene.registries&&scene.registries->roots){
  for(const auto&p:scene.registries->roots->proxies)if(p.identity==scope.proxy){if(resource)return false;resource=p.resource;}
 }else if(scope.kind==kCollisionLineSecondary){
  for(const auto&r:scene.secondary)if(r.identity==scope.identity){if(resource)return false;resource=r.resource;}
 }else return false; // Reached C8/C9/terrain need their actual flags owner.
 if(!resource||scope.pair>=resource->pairs.size()||!resource->pairs[scope.pair].materialFlagsKnown)return false;
 out=resource->pairs[scope.pair].materialFlags;return true;
}
}
bool loadLisaNativeLegResources(const Common::Path&game,LisaNativeLegResources&out,Common::String&e){
 Common::File file;ArcIndex arc;if(!file.open(Common::FSNode(game.join("nativePC/arc/em/em0a.arc")))||!arc.load(file,e))return false;
 LisaNativeLegResources next;
 for(const char*name:{"ik\\em0a_l_leg","ik\\em0a_r_leg"}){
  uint found=~0U;for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==name&&arc.entries()[i].type==0x5a7fea62){if(found!=~0U)return fail(e,"Duplicate actual Lisa leg resource");found=i;}
  Common::Array<byte> bytes;CabinLegDefinition definition;
  if(found==~0U||!arc.readEntry(file,found,bytes,e)||!decodeCabinLegDefinition(bytes,definition,e))return fail(e,"Actual Lisa three-joint leg definition refused");
  next.definitions.push_back(definition);
 }
 out=next;return true;
}
LisaNativeLeg1570::LisaNativeLeg1570(ProbeEngine&e,const CabinNativeLife&life,const void*parent):_engine(e),_life(life),_sourceParent(parent){}
LisaNativeLeg1570::~LisaNativeLeg1570(){if(_bound){Common::String ignored;for(uint i=0;i<2;++i)detachCabinLegGraph900210(_graph,i,_life.flags0C,ignored);}}
bool LisaNativeLeg1570::removeVirtual3C(){return _bound&&removeCabinLegController67FFF0(_controllerLife,_graph,_life.flags0C,_engine._status);}
bool LisaNativeLeg1570::postVirtual28()const{if(!_bound)return false;Common::String error;if(!postCabinLegController6802A0(_controllerLife,_graph,error)){_engine._status=error;return false;}return true;}
bool LisaNativeLeg1570::import(const CabinMotionRuntime&m,const SourceActorWorldState&w,CabinLegPhysicalModel&out,Common::String&e){
 if(!m.bound||m.child!=-1||!m.mirrorModel||m.refresh.bones.size()!=m.mirrorModel->bones.size())return fail(e,"Lisa1570 has no actual main physical locals/model");
 auto p=out;p.currentWorldBound=true;p.epoch=m.updateEpoch;p.bones.resize(m.refresh.bones.size());memcpy(p.animationMap,m.animationMap,256);
 memcpy(p.root.words,w.world.words,64);
 for(uint i=0;i<p.bones.size();++i){auto&b=p.bones[i];const auto&local=m.refresh.bones[i];const auto parent=m.mirrorModel->bones[i].parent;b.parent=parent==255?-1:int(parent);
  b.rotation=CabinLegPoint(local.rotation.x(),local.rotation.y(),local.rotation.z(),local.rotation.w());b.position=CabinLegPoint(local.position.x(),local.position.y(),local.position.z(),0);b.scale=CabinLegPoint(local.scale.x(),local.scale.y(),local.scale.z(),0);
 }
 out=p;return true;
}
bool LisaNativeLeg1570::bind(const LisaNativeLegResources&r,const CabinMotionRuntime&m,const SourceActorWorldState&w,Common::String&e){
 if(_bound||!_sourceParent||!_life.present||r.definitions.size()!=2||!import(m,w,_physical,e))return false;
 //7F46C0 initializes498=0; registration supplies1000000. Normal main
 //uses the original ordinary7C5100 WORLD path interleaved with callbacks.
 if(!bindCabinLegGraph(r.definitions,_physical,_life.flags0C,0,w.modelFlags108,_graph,e))return false;
 _graph.controller1570=this;_identity=_life.handle.low;_bound=true;_controllerLife.parent1CD0=_sourceParent;_controllerLife.loaded1CD4=2;
 for(uint i=0;i<2;++i){auto&weight=_weights.legs[i];weight.current=_graph.solvers[i].profile.weight;weight.enabled=_graph.solvers[i].profile.solverEnabled;weight.hasTimeOwner=true;}
 return true;
}
bool LisaNativeLeg1570::query(const CabinLegGroundQuery&q,CabinLegGroundHit&out){
 if(!_bound||!_life.present||_life.handle.low!=_identity||!_engine._roomCollision)return false;
 static const uint32 original[]={0x7fffffff,0x3fffffff,0,0,10,0,1,1,0,1};
 if(memcmp(original,q.filters,sizeof(original)))return false;
 const auto config=sourceCollisionLineConfig();CollisionPreparedLine line;
 if(!prepareCollisionLine(Math::Vector3d(q.upper.x,q.upper.y,q.upper.z),Math::Vector3d(q.lower.x,q.lower.y,q.lower.z),false,false,config,line))return false;
 CollisionExtendedQuery profile;profile.filter.groupMask=q.groupMask;profile.filter.triangleMask=q.triangleMask;profile.filter.bucketMask=q.bucketMask;profile.filter.options=q.options;profile.shape=&line;
 const auto&scene=_engine._roomCollision->lineScene;CollisionLineSceneResult selected;uint32 returned=0;
 if(!queryCollisionLineScene(scene,profile,config.padding,nullptr,selected,returned))return false;
 CollisionLineSceneNotification notification;notification.bound=true;NoCallbacks callbacks;uint32 classification=0;
 if(!publishCollisionLineSceneContact(scene,config.rules,notification,callbacks,selected,classification))return false;
 CabinLegGroundHit result;result.outcome=classification;
 if(classification){const auto&hit=selected.contact.selected;result.point=CabinLegPoint(hit.point.x(),hit.point.y(),hit.point.z(),0);result.normal=CabinLegPoint(hit.normal.x(),hit.normal.y(),hit.normal.z(),0);
  if(!flags(scene,selected.owner,result.materialFlags))return false;result.materialAvailable=true;
 }
 out=result;return true;
}
bool LisaNativeLeg1570::prepareFrame48(const CabinMotionRuntime&state,Common::String&e){
 if(!_bound||_controllerLife.parent1CD0!=_sourceParent||!_controllerLife.parent1CD0||!_life.present||_life.handle.low!=_identity||_graph.controller1570!=this||
    !state.frameOpen||state.child!=-1||state.maintenanceEpoch!=state.updateEpoch||state.snapshotEpoch!=state.updateEpoch||state.sampledEpoch!=state.updateEpoch||state.clockEpoch!=state.updateEpoch||state.transitionEpoch==state.updateEpoch||_preparedEpoch==state.updateEpoch)return fail(e,"Lisa1570 preparation must follow94 sampling/clock and precede48 transitions");
 auto graph=_graph;auto weights=_weights;
 cabinLegEnabled6800E0(weights,(_life.query&0x40)?0:1,1);weights.units=state.model.units;
 for(uint i=0;i<2;++i){weights.legs[i].timeOwnerFlags=_life.flags0C;weights.legs[i].timeOwnerUnits=state.model.units;}
 bool detach[2];cabinLegWeights680050(weights,state.model.units,detach);
 for(uint i=0;i<2;++i){if(detach[i]&&!detachCabinLegGraph900210(graph,i,_life.flags0C,e))return false;graph.solvers[i].profile.weight=weights.legs[i].current;graph.solvers[i].profile.solverEnabled=weights.legs[i].enabled;}
 _graph=graph;_weights=weights;_preparedEpoch=state.updateEpoch;_preparedClock=state.clockSteps;e.clear();return true;
}
bool LisaNativeLeg1570::publish(const CabinAssets&a,CabinMotionRuntime&state,const SourceActorWorldState&w,bool clocked,Common::String&e){
 if(!_bound||_controllerLife.parent1CD0!=_sourceParent||!_controllerLife.parent1CD0||!_life.present||_life.handle.low!=_identity||_graph.controller1570!=this||state.child!=-1||state.refresh.bones.size()!=a.lisa.bones.size()||state.jointFlags90.size()!=a.lisa.bones.size()||a.lisa.mesh.skin.size()!=a.lisa.mesh.vertices.size())return fail(e,"Lisa1570 publication lost its actual source lifetime/model");
 if(clocked?(!state.frameOpen||state.transitionEpoch!=state.updateEpoch||state.worldEpoch==state.updateEpoch):(state.frameOpen||state.worldEpoch!=state.updateEpoch))return fail(e,"Registered Lisa WORLD has no correctly ordered model phase");
 if(clocked&&(_preparedEpoch!=state.updateEpoch||state.clockSteps!=_preparedClock))return fail(e,"Lisa WORLD requires its preceding1570 preparation without a second skeletal clock");
 auto physical=_physical;auto graph=_graph;if(!import(state,w,physical,e))return false;graph.model=&physical;
 for(uint i=0;i<2;++i)graph.solvers[i].ground.actorY=state.actor.position.y();
 for(uint i=0;i<graph.bones.size();++i)graph.bones[i].flags90=state.jointFlags90[i];
 CabinLegSourcePackedXY trig(kSourceModernPacked);std::vector<CabinLegGroundOwner*> ground={this,this};
 if(!evaluateCabinLegGraph(graph,physical,CabinLegPoint(state.actor.scale.x(),state.actor.scale.y(),state.actor.scale.z(),0),0,state.updateEpoch,ground,&trig,e))return false;
 Common::SharedPtr<CabinMotionPose> pose(new CabinMotionPose);pose->epoch=state.updateEpoch;
 for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)pose->actorWorld(r,c)=w.world.words[c*4+r];auto inverse=pose->actorWorld;if(!inverse.inverse())return fail(e,"Registered Lisa source root is singular");
 Common::Array<Math::Matrix4> skin;
 for(uint b=0;b<physical.bones.size();++b){Math::Matrix4 world;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c){const float value=physical.bones[b].world.words[c*4+r];if(!std::isfinite(value))return fail(e,"Registered Lisa WORLD contains nonfinite physical data");world(r,c)=value;}pose->worldJoints.push_back(world);pose->modelJoints.push_back(inverse*world);skin.push_back(pose->modelJoints[b]*a.lisa.bones[b].inverseBind);}
 for(uint vertex=0;vertex<a.lisa.mesh.vertices.size();++vertex){Math::Vector3d point;const auto&influence=a.lisa.mesh.skin[vertex];
  for(uint i=0;i<ARRAYSIZE(influence.weight);++i)if(influence.weight[i]){if(influence.bone[i]>=skin.size())return fail(e,"Registered Lisa skin has an invalid source bone");auto v=a.lisa.mesh.vertices[vertex];skin[influence.bone[i]].transform(&v,true);point+=v*influence.weight[i];}
  for(uint k=0;k<3;++k)if(!std::isfinite(point.getData()[k]))return fail(e,"Registered Lisa skin contains nonfinite model data");
  pose->modelVertices.push_back(point);pose->actorWorld.transform(&point,true);for(uint k=0;k<3;++k)if(!std::isfinite(point.getData()[k]))return fail(e,"Registered Lisa skin contains nonfinite world data");pose->worldVertices.push_back(point);
 }
 if(!poseNormals(a.lisa.mesh,a.lisa.bones,pose->modelJoints,pose->modelNormals))return fail(e,"Registered Lisa normal skin refused");
 for(const auto&n:pose->modelNormals){Math::Vector3d normal;for(uint r=0;r<3;++r)normal.getData()[r]=inverse(0,r)*n.x()+inverse(1,r)*n.y()+inverse(2,r)*n.z();if(!(normal.length()>1e-8f))return false;normal.normalize();pose->worldNormals.push_back(normal);}
 Common::SharedPtr<CabinParentPoseFrame> cache(new CabinParentPoseFrame);cache->epoch=state.updateEpoch;cache->modelClockAndHierarchyComplete=true;memcpy(cache->animationMap,state.animationMap,256);memcpy(cache->root.words,w.world.words,64);cache->physicalJoints.resize(physical.bones.size());
 for(uint b=0;b<physical.bones.size();++b)memcpy(cache->physicalJoints[b].words,physical.bones[b].world.words,64);
 auto next=state;next.published=pose;next.currentWorldCache=cache;++next.cacheRevision;next.worldEpoch=next.updateEpoch;next.frameOpen=false;
 if(clocked&&!publishCabinMotionControllerFrame(next,e))return false;
 _physical=physical;graph.model=&_physical;graph.publishedPass=graph.passes;_graph=graph;state=next;e.clear();return true;
}
bool LisaNativeLeg1570::translatePhysical(const Math::Vector3d&delta,Common::String&e){
 if(!_bound||!_life.present||_life.handle.low!=_identity)return fail(e,"Lisa body translation has no current registered leg model");
 auto next=_physical;
 for(auto&bone:next.bones)for(uint k=0;k<3;++k){bone.world.words[12+k]+=delta.getData()[k];if(!std::isfinite(bone.world.words[12+k]))return fail(e,"Lisa physical body translation is nonfinite");}
 _physical=next;return true; // Source rootB0, locals, solver records and history stay unchanged.
}
} }
