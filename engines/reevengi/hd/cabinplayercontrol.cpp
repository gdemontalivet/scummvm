/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinplayercontrol.h"
#include "math/quat.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String&e,const char*m){e=m;return false;}
float add(float a,float b){volatile float v=a+b;return v;}
float word(uint32 v){float f;memcpy(&f,&v,4);return f;}
bool syncQuery(CabinPlayerScriptFields&s,Common::String&e){if(!s.querySpatialBindingKnown)return fail(e,"Player query/spatial binding is unknown");if(s.querySpatialBound){if(s.querySpatialFlags10&8)s.queryFF4|=0x10;else s.queryFF4&=~0x10U;}return true;}
bool clearProp(CabinPlayerControlState&s,CabinPlayerControlHost&h,Common::String&e){if(!s.contextCf2e84Known)return fail(e,"Player held-prop context ownership is unknown");if(s.contextCf2e84Present){CabinPlayerOwnedActor*p=nullptr;if(!h.resolve(s.held1D64,p,e))return false;if(p&&!p->removeVirtual3C(e))return false;s.held1D64=CabinPlayerOwnerHandle();}return true;}
bool shapeOwners(const CabinPlayerControlState&s,CabinPlayerControlHost&h,Common::String&e){if(!s.leg1570Known||!s.chain1574Known)return fail(e,"Player optional model ownership is unknown");if(s.leg1570Present&&!h.leg1570())return fail(e,"Actual player1570 solver is unbound");if(s.chain1574Present&&!h.chain1574())return fail(e,"Actual player1574 solver is unbound");return true;}
bool ownedPose(CabinPlayerControlState&s,CabinPlayerControlHost&h,Common::String&e){for(auto handle:{s.weapon15D4,s.secondary15E0}){CabinPlayerOwnedActor*p=nullptr;if(!h.resolve(handle,p,e))return false;if(p&&(!p->refreshVirtual48(e)||!p->refreshVirtual4C(e)))return false;}CabinPlayerOwnedActor*p=nullptr;if(!h.resolve(s.weapon15D4,p,e))return false;return !p||p->refreshVirtual8C(e);}
}
bool publishCabinPlayerPartView64(CabinPlayerAssets&a,CabinPlayerMotionRuntime&motion,const uint32(&words)[2],Common::String&e){
 if(!a.loaded||a.sourceMod.empty())return fail(e,"Player part renderer lacks actual original MOD");
 Common::Array<uint> all,selected;for(uint i=0;i<512;++i)all.push_back(i);for(uint i=0;i<64;++i)if(words[i>>5]&(1U<<(i&31)))selected.push_back(i);
 SceneMesh complete,mesh;if(!decodePlayerMesh(a.sourceMod,complete,e,&all))return false;for(const auto&t:complete.triangles)if(t.part>=64)return fail(e,"Original player model has unbound part words above63");
 if(!decodePlayerMesh(a.sourceMod,mesh,e,&selected))return false;
 if(mesh.materialNames!=a.body.mesh.materialNames)return fail(e,"Player selected part changes original material-table identity");
 auto next=a;next.body.mesh=mesh;auto posed=motion;
 if(!rebindCabinPlayerGeometryFromPublishedPose(next,posed,e))return false;a=next;motion=posed;e.clear();return true;
}
bool cabinPlayerGoodCondition4FB220(const CabinPlayerCondition&s){return s.health>=s.maxHealth/2&&!(s.poisonFlags1584&5);}
bool cabinPlayerPartPrimary4FB3B0(uint32(&w)[2],uint32 part){if(part>=64)return false;w[0]&=~0x01fffc00U;w[part>>5]|=1U<<(part&31);return true;}
bool cabinPlayerPartSecondary4FB340(uint32(&w)[2],uint32 part){if(part>=64)return false;w[0]&=0x3fffffffU;w[1]&=0xffffff80U;w[part>>5]|=1U<<(part&31);return true;}
void cabinPlayerMotionSource4FBBD0(CabinPlayerScriptFields&s,uint32 mode){switch(mode){case 0:{bool held=s.motionSource15EC==1;s.motionSource15EC=held?2:0;s.motionSource15F0=held?4:0;s.motionSource15F4=0;return;}case 1:s.motionSource15EC=0;break;case 2:s.motionSource15EC=1;break;case 3:s.motionSource15EC=3;break;default:return;}s.motionSource15F0=s.motionSource15F4=0;}
bool cabinPlayerQuery476160(CabinPlayerScriptFields&s,uint32 mask,Common::String&e){if(!syncQuery(s,e))return false;s.queryFF4|=mask;if(s.querySpatialBound&&(mask&0x10))s.querySpatialFlags10|=8;return true;}
bool cabinPlayerQuery476120(CabinPlayerScriptFields&s,uint32 mask,Common::String&e){if(!syncQuery(s,e))return false;s.queryFF4&=mask;if(s.querySpatialBound&&(~mask&0x10))s.querySpatialFlags10&=~8U;return true;}
void cabinPlayerContact479CC0(CabinPlayerControlState&s){s.contactNormal16A0=Math::Vector4d(word(0x80000000U),word(0x4104fc24),word(0x408e06ff),0);s.contactDirty16E8=1;}
bool cabinPlayerEquipment6A4C50(CabinPlayerControlState&s,uint32 mode,CabinPlayerControlHost&h,Common::String&e){
 if(mode>3)return fail(e,"Player equipment modes4/5 are separate unbound prop factories");
 if(s.equipmentMode1C9C==mode){e.clear();return true;}
 if(!s.partsKnown||!s.contextCf2e84Known)return fail(e,"Player part/held-prop ownership is unknown");
 CabinPlayerOwnedActor*p=nullptr;
 if(mode>=2){
  if(!h.resolve(s.weapon15D4,p,e))return false;
  if(p&&!p->writeFlags11D0(p->flags11D0()|0x30,e))return false;
  if(!cabinPlayerPartPrimary4FB3B0(s.parts110,23)||!cabinPlayerPartSecondary4FB340(s.parts110,37)||!h.publishParts(s.parts110,e)||!clearProp(s,h,e))return false;
  CabinPlayerOwnerHandle prop;bool created=false;if(!h.createCrankProp(s,mode==3,prop,created,e))return false;
  if(created)s.held1D64=prop;s.equipmentMode1C9C=mode;e.clear();return true;
 }
 if(mode==0){if(!clearProp(s,h,e)||!h.resolve(s.weapon15D4,p,e))return false;}
 else if(!h.resolve(s.weapon15D4,p,e))return false;
 if(p&&!p->writeFlags11D0(mode?(p->flags11D0()|0x30):(p->flags11D0()&~0x30U),e))return false;
 uint primary=mode==0&&p?p->primaryPart11D4():10,secondary=mode==0&&p?p->secondaryPart11D8():30;
 if(!cabinPlayerPartPrimary4FB3B0(s.parts110,primary)||!cabinPlayerPartSecondary4FB340(s.parts110,secondary))return fail(e,"Player actual weapon part selector exceeds admitted0..63");
 if(!h.publishParts(s.parts110,e))return false;
 if(mode==1&&!clearProp(s,h,e))return false;s.equipmentMode1C9C=mode;e.clear();return true;
}
bool cabinPlayerFinishCrank6A5190(CabinPlayerControlState&s,const CabinPlayerCondition&condition,CabinPlayerControlHost&h,Common::String&e){
 if(!cabinPlayerQuery476160(s.script,4,e))return false;
 if(s.equipmentMode1C9C){
  if(!s.partsKnown||!clearProp(s,h,e))return false;CabinPlayerOwnedActor*p=nullptr;
  if(!h.resolve(s.weapon15D4,p,e))return false;if(p&&!p->writeFlags11D0(p->flags11D0()&~0x30U,e))return false;
  if(!cabinPlayerPartPrimary4FB3B0(s.parts110,p?p->primaryPart11D4():10)||!cabinPlayerPartSecondary4FB340(s.parts110,p?p->secondaryPart11D8():30)||!h.publishParts(s.parts110,e))return false;
 }
 s.equipmentMode1C9C=0;s.crankOffset1A00=s.crankOffset1A20=Math::Vector4d();
 return h.disableCrankSolver1990(e)&&cabinPlayerReset6A4A00(s,condition,h,e);
}
bool cabinPlayerResume6A5090(CabinPlayerControlState&s,const CabinPlayerCondition&condition,uint32 blend,CabinPlayerControlHost&h,Common::String&e){
 if(!s.script.querySpatialBindingKnown)return fail(e,"Player resume query ownership is unknown");
 s.script.busy13D8=0;s.timer13E0=0;s.cached195C=CabinPlayerOwnerHandle();
 if(!cabinPlayerQuery476160(s.script,12,e))return false;
 uint32 motion=cabinPlayerGoodCondition4FB220(condition)?(s.script.parameter143C==0?0x200:0):0x27;
 if(!h.assign(motion,0,0x11,blend,e))return false;cabinPlayerMotionSource4FBBD0(s.script,0);
 if(!cabinPlayerQuery476120(s.script,~0x40U,e))return false;s.script.primary1430=1;s.script.action1434=0;s.script.phase1438=1;s.script.parameter143C=0;e.clear();return true;
}
bool cabinPlayerReset6A4A00(CabinPlayerControlState&s,const CabinPlayerCondition&condition,CabinPlayerControlHost&h,Common::String&e){
 if(!s.script.querySpatialBindingKnown)return fail(e,"Player reset query ownership is unknown");if(!s.bodyProfileKnown)return fail(e,"Actual player1894/189C body profile is unknown");if(!shapeOwners(s,h,e)||!h.admitReset(s,e))return false;
 s.script.busy13D8=0;s.timer13E0=0;
 if(!cabinPlayerQuery476160(s.script,4,e)||!cabinPlayerQuery476160(s.script,8,e)||!cabinPlayerQuery476120(s.script,~0x40U,e))return false;
 s.displacement10D0=Math::Vector4d(0,0,0,0);
 if(s.model1530&0x10){if(!h.restoreSavedWeapon(s.savedWeapon1D40,s.savedArgument1D44,s,e))return false;s.model1530&=~0x10U;}
 s.script.primary1430=1;s.script.action1434=0;s.script.phase1438=10;s.script.parameter143C=0;
 //6A4260(0,0) after source parameter143C was set0.
 if(!h.assign(cabinPlayerGoodCondition4FB220(condition)?0x200:0x27,0,0x11,0,e))return false;
 s.floorReady1884=1;if(!refreshLisaBodyDimensions(s.body10E0,s.radius1894,s.lower189C,10))return fail(e,"Actual46FEC0 player profile refused");
 if(s.script.parameter143C&4)s.script.parameter1500=3;
 s.flags158C=0;s.speed15B0=0;if(s.script.motionSource15EC==1)cabinPlayerMotionSource4FBBD0(s.script,0);
 if(s.chain1574Present)h.chain1574()->restartFlag320()=1;
 cabinPlayerContact479CC0(s);
 if(!h.synchronousModelPass(s,e))return false;
 //69F7C0 uses4FB610=current WEAPON CLASS15D0, not actor1460/item ID.
 if(s.leg1570Present){if(!syncQuery(s.script,e))return false;if(!(s.script.queryFF4&0x40)&&(!cabinPlayerGoodCondition4FB220(condition)||s.currentWeaponClass15D0==0||s.currentWeaponClass15D0==1)){
  float height;if(!h.leg1570()->height6802E0(height,e))return false;if(!std::isfinite(height))return fail(e,"Player actual6802E0 returned nonfinite height");s.height1FBC=height;
  if(!h.verticalCacheMove681070(s,add(height,0.f),e))return false;
 }}
 if(s.chain1574Present){if(!h.chain1574()->advanceVirtual20(e))return false;h.chain1574()->units1C()=1;}
 if(!h.reposeWithoutClock(s,e)||!ownedPose(s,h,e))return false;
 s.script.primary1430=1;s.script.action1434=0;s.script.phase1438=10;s.script.parameter143C=0;e.clear();return true;
}
bool CabinPlayerNativeControlBridge::assign(uint32 motion,uint32 start,uint32 flags,uint32 blend,Common::String&e){return assignCabinPlayerMotion(_assets,_motion,motion,start,flags,float(blend),e);}
bool CabinPlayerNativeControlBridge::admitReset(const CabinPlayerControlState&s,Common::String&e){
 if(!_assets.loaded||!_motion.bound||_motion.character!=_assets.character||_motion.weaponResource!=_assets.weaponResource||_motion.modelChannelCount!=2||_motion.auxiliaryLanesPerChannel!=4||_motion.frameOpen||!std::isfinite(_units)||_units<0||_units>1000000||!s.script.querySpatialBindingKnown||!s.bodyProfileKnown||!shapeOwners(s,*this,e))return e.empty()?fail(e,"Native player reset bindings are incomplete"):false;
 //Both normal source player model initializers invoke572880 through virtualCC.
 //Do not fake an allocation failure/NULL to bypass the actual leg solver.
 if(!s.leg1570Present||!leg1570())return fail(e,"Original normal player1570 leg solver is required");return admitRegisteredHierarchy(s,e);
}
bool CabinPlayerNativeControlBridge::beforeVirtual48(CabinPlayerControlState&s,Common::String&e){
 if(!shapeOwners(s,*this,e))return false;
 if(s.chain1574Present){auto*c=chain1574();c->units1C()=_units;if(!c->advanceVirtual20(e))return false;}
 if(s.leg1570Present){if(!syncQuery(s.script,e))return false;auto*l=leg1570();if(!l->configure6800E0(!(s.script.queryFF4&0x40),e))return false;l->units1C()=_units;if(!l->advanceVirtual20(_motion,e))return false;}
 return true;
}
bool CabinPlayerNativeControlBridge::synchronousModelPass(CabinPlayerControlState&s,Common::String&e){
 if(!beginCabinPlayerMotionFrame(_motion,_units,e)||!maintainCabinPlayerMotionFrame(_assets,_motion,e)||!snapshotCabinPlayerMotionPrevious(_motion,e)||!sampleCabinPlayerMotionModel(_assets,_motion,e)||!advanceCabinPlayerMotionClock(_assets,_motion,e))return false;
 if(!beforeVirtual48(s,e))return false;SourceActorWorldState world;if(!sourceLocal(s,world,e)||!prepareCabinPlayerRegisteredTransitions(_assets,_motion,false,e)||!sourceWorld(s,world,e))return false;
 const auto clocks=_motion.clockSteps,epoch=_motion.updateEpoch;const float frame=_motion.model.slots[0].frame,secondary=_motion.model.slots[1].frame,inactive=_motion.model.slots[2].frame,units=_motion.model.units;
 if(!publishRegisteredHierarchy(s,world,false,e))return false;
 if(_motion.frameOpen||_motion.worldEpoch!=epoch||_motion.clockSteps!=clocks||_motion.clockEpoch!=epoch||_motion.model.slots[0].frame!=frame||_motion.model.slots[1].frame!=secondary||_motion.model.slots[2].frame!=inactive||_motion.model.units!=units)return fail(e,"Player registered hierarchy violated world/clock phase ownership");
 if(!publishCabinPlayerMotionControllerFrame(_motion,e))return false;++synchronousPasses;return true;
}
bool CabinPlayerNativeControlBridge::reposeWithoutClock(CabinPlayerControlState&s,Common::String&e){
 if(!beforeVirtual48(s,e))return false;SourceActorWorldState world;if(!sourceLocal(s,world,e)||!prepareCabinPlayerRegisteredTransitions(_assets,_motion,true,e)||!sourceWorld(s,world,e))return false;
 const auto clocks=_motion.clockSteps,epoch=_motion.updateEpoch;const float frame=_motion.model.slots[0].frame,secondary=_motion.model.slots[1].frame,inactive=_motion.model.slots[2].frame,units=_motion.model.units;
 if(!publishRegisteredHierarchy(s,world,true,e))return false;
 if(_motion.frameOpen||_motion.worldEpoch!=epoch||_motion.clockSteps!=clocks||_motion.clockEpoch!=epoch||_motion.model.slots[0].frame!=frame||_motion.model.slots[1].frame!=secondary||_motion.model.slots[2].frame!=inactive||_motion.model.units!=units)return fail(e,"Player no-clock hierarchy violated source pass ownership");++reposes;return true;
}
bool CabinPlayerNativeControlBridge::verticalCacheMove681070(CabinPlayerControlState&s,float height,Common::String&e){
 if(!std::isfinite(height)||!_motion.currentWorldCache)return fail(e,"Player vertical adjustment has no finite actual cached pose");
 auto motion=_motion;motion.actor.position.y()=add(height,motion.actor.position.y());
 LisaBodyMoveState body;body.position=motion.actor.position;body.home10C0=s.home10C0;body.flags1440=s.flags1440;
 auto cache=Common::SharedPtr<CabinParentPoseFrame>(new CabinParentPoseFrame(*motion.currentWorldCache));
 for(const auto&b:cache->physicalJoints)body.currentBonePoints.push_back(Math::Vector4d(b.words[12],b.words[13],b.words[14],b.words[15]));
 if(!moveLisaBodyCachedWorld(body,Math::Vector3d(0,height,0),true))return fail(e,"Actual681070 cache-only player move refused");
 for(uint i=0;i<body.currentBonePoints.size();++i)for(uint c=0;c<4;++c)cache->physicalJoints[i].words[12+c]=body.currentBonePoints[i].getData()[c];
 motion.currentWorldCache=cache;s.home10C0=body.home10C0;s.flags1440=body.flags1440;_motion=motion;return true;
}
} }
