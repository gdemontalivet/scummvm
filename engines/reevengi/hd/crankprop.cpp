/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/crankprop.h"
#include "engines/reevengi/hd/cabinrootloop.h"
#include "engines/reevengi/hd/motionmodelupdate.h"
#include "common/file.h"
#include "common/fs.h"
#include <cmath>
namespace Reevengi { namespace HD {
void bindPoolCrankProp680A10(CrankPropState &s,const CabinNativeLife &owner,uint32 part,uint32 clip){s.owner1470=owner.handle;s.part1478=part;s.clip147C=clip;}
bool updateCrankOwner680A70(CrankPropState &s,CrankPropHost &h,Common::String &e){
 CrankPropOwnerFields owner;bool present=false;if(!h.resolveCrankOwner(s.owner1470,owner,present,e))return false;
 if(present){if(s.part1478>=64){e="Crank owner part is outside the bound two source words";return false;}
  if(owner.parts110[s.part1478>>5]&(1U<<(s.part1478&31)))return h.crankQuery2((owner.queryFF4&2)!=0,e)&&h.crankActorUpdate573040(e);
 }
 return h.crankRemove3C(e);
}
bool synchronizeCrankProp680730(CrankPropState &s,CrankPropHost &h,Common::String &e){
 CrankPropOwnerFields owner;bool present=false;if(!h.resolveCrankOwner(s.owner1470,owner,present,e))return false;
 if(present)s.frame4EC=s.previous4F0=owner.frame4EC;
 return updateCrankOwner680A70(s,h,e);
}
class NativeCrankMotionOwner:public MotionAssignmentHost,public MotionRefreshHost,public MotionBindingHost,public MotionRootSampleHost,public MotionChannelClockHost {
 NativeCrankProp &_a;Common::String &_e;
 const MotionTrack *track(uint32 h){if(!h)return nullptr;uint c=h>>16,t=(h&65535)-1;return c<_a._clips.size()&&t<_a._clips[c].tracks.size()?&_a._clips[c].tracks[t]:nullptr;}
 bool read(const MotionRefreshReader &r,float frame,bool rotation,Math::Vector4d &v){if(!r.words[0]){v=rotation?Math::Vector4d(0,0,0,1):Math::Vector4d();return true;}const auto *t=track(r.words[0]);if(!t){_e="Crank motion reader has no original track";return false;}v=sampleTrack(*t,frame);return true;}
public:
 NativeCrankMotionOwner(NativeCrankProp &a,Common::String &e):_a(a),_e(e){}
 bool sampleAssignedCache(MotionChannelSlot &,MotionAssignmentState &s,uint,float)override{return !s.auxiliaryCount&&!s.auxiliaryOffset&&s.auxiliaryCache.size()==4;}
 bool bindChannel(MotionRefreshState &s,MotionControllerModel &m,uint c)override{
  const uint id=motionRefreshSlot(s,m,c).id;Common::Array<MotionBindingTrack> tracks;byte map[256];memset(map,255,256);
  for(uint b=0;b<_a._asset.bones.size();++b)if(_a._asset.bones[b].animationId!=255)map[_a._asset.bones[b].animationId]=b;
  if(id!=0xffff){if(id>=_a._clips.size())return false;const auto &clip=_a._clips[id];for(uint i=0;i<clip.tracks.size();++i){const auto &t=clip.tracks[i];MotionBindingTrack b;b.bone=t.boneId;b.service=t.usage;b.handle=(id<<16)|(i+1);b.initialDataOffset=t.sourceDataOffset;b.weight=t.sourceWeight;tracks.push_back(b);}}
  return bindOrdinaryMotionChannel(s,m,c,id==0xffff?nullptr:&_a._resources[id],tracks,map,4,*this);
 }
 bool resetPose(MotionRefreshState &s,MotionControllerModel &)override{for(uint i=0;i<s.bones.size();++i){s.bones[i].position=s.bones[i].bindPosition;if(!cabinBindQuaternion(_a._asset.bones[i].localBind,s.bones[i].rotation,_e))return false;s.bones[i].scale=Math::Vector3d(1,1,1);}return true;}
 bool sampleRoot(MotionRefreshState &s,uint c,float frame,Math::Vector3d &p,Math::Vector4d &q)override{Math::Vector4d v;if(!read(s.channels[c].positionReader,frame,false,v)||!read(s.channels[c].rotationReader,frame,true,q))return false;p=Math::Vector3d(v.x(),v.y(),v.z());return true;}
 bool sampleRoot(uint c,float frame,Math::Vector3d &p,Math::Vector4d &q)override{return sampleRoot(_a._refresh,c,frame,p,q);}
 bool transitionCurve(MotionChannelSlot &,uint,float ratio,float &v)override{return evaluateMotionTransitionCurve(0,0,ratio,v);}
 bool releaseBoneOwners(MotionChannelSlot &,uint c)override{for(auto &b:_a._refresh.transitions)if(b.owner==int(c))b.owner=-1;return true;}
 bool wrapRoot(MotionChannelSlot &,uint c,bool reverse,uint count)override{auto &r=_a._refresh.channels[c];return wrapCabinMotionRoots(r.roots,r.loopPosition,r.loopRotation,reverse,count,_e);}
 bool sampleCache(MotionChannelSlot &,uint c,float)override{if(c)return true;if(_a._assignment.auxiliaryCount||_a._assignment.auxiliaryOffset)return false;for(auto &r:_a._assignment.auxiliaryCache)r.previous=r.current;return true;}
 bool assign(){MotionControllerBinding b;b.motion=_a.source.clip147C;b.channel=0;b.start=0;b.speed=1;b.options=0;b.duration=0;bool resolved=false;if(!assignMotionChannel(_a._model.slots[0],_a._assignment,b,&_a._resources[b.motion],true,*this,resolved)||!resolved){_e="Crank primary model assignment/cache refused";return false;}return true;}
 bool step(){
  auto &a=_a;auto &m=a._model;auto &r=a._refresh;m.units=a._units;
  //680730 copies PRIMARY MODEL cursors, not the separate1000 wrapper clock.
  m.slots[0].frame=a.source.frame4EC;m.slots[0].previous=a.source.previous4F0;
  if(!maintainMotionController(a._controller,&m,nullptr)){_e="Crank model wrapper maintenance refused";return false;}
  if(!refreshMotionChannels(r,m,*this)){_e="Crank four-channel root/bone refresh refused";return false;}
  MotionChannelSlot slots[4];MotionRootState roots[4];for(uint c=0;c<4;++c){slots[c]=motionRefreshSlot(r,m,c);roots[c]=r.channels[c].roots;}
  float sample,next;if(!motionRootSampleFrames(slots[0],m.units,sample,next))return false;
  MotionRootResult result;if(!sampleMotionRoots(slots,roots,4,m.units,*this,a.actor,result)){_e="Crank original service-root sample refused";return false;}
  for(uint c=0;c<4;++c){r.channels[c].roots=roots[c];if(!advanceMotionChannel(motionRefreshSlot(r,m,c),m.units,c,*this)){_e="Crank model channel clock/cache refused";return false;}}
  if(!publishMotionControllerFrame(a._controller,&m))return false;
  // Existing native ordinary skin/hierarchy boundary. Rebind root at the
  // sampled cursor so presentation cannot apply the owned root a second time.
  SceneActorRoot root;if(!bindSceneActorRoot(a._clips[a.source.clip147C],sample,root)||!poseSceneActor(a._asset,a._clips[a.source.clip147C],sample,root,a.actor,a.pose,_e,nullptr,&a.normals))return false;
  a._posed=true;++a.clockSteps;return true;
 }
};
NativeCrankProp::NativeCrankProp(CabinNativeLifeRegistry &registry,CabinNativeSerial &serial,CrankPropPlayerBinding &player,const Common::Path &game,const Math::Vector3d &offset,bool hex,Common::String &e):_registry(registry),_player(player),_game(game){
 if(!player.life||!player.motion||!player.parts110||!player.queryFF4||!player.motion->bound||registry.resolve4EC610(player.life->handle).owner!=player.owner()){e="Crank creation requires the actual registered player/model/parts owner";return;}
 cabinNativeConstructIdentity5F66C0(serial,life);cabinNativeIdentityBits(life,0xfffffcdfU,0xc0);
 //7C4570/535520 constructor flags, then753BB0 group19 publication. Fresh
 // native allocations have no opaque pre-constructor high bits to preserve.
 life.flags0C=((0xf4ff9U&0xfc01ffffU)|0x10000U);life.flags0C=(life.flags0C&~0x3f8U)|(19U<<3);
 life.present=true;life.query=0x2a2;bindPoolCrankProp680A10(source,*player.life,37,player.motion->character==1);source.kind1480=hex;
 actor.position=player.motion->actor.position+offset;actor.rotation=player.motion->actor.rotation;_refresh.channelCount=4;_assignment.auxiliaryCache.resize(4);_valid=true;e.clear();
}
NativeCrankProp::~NativeCrankProp(){if((life.handle.high>>16)<64){Common::String e;_registry.unregister4EC260(life,e);}}
bool NativeCrankProp::load(Common::String &e){
 Common::File f;ArcIndex arc;const uint id=source.kind1480?61:60;const Common::String name=Common::String::format("model\\item\\i%03u\\i%03up",id,id);
 if(!f.open(Common::FSNode(_game.join(source.kind1480?"nativePC/arc/model/item/i061p.arc":"nativePC/arc/room/st03/r301.arc")))||!arc.load(f,e)||!loadSceneActorModel(f,arc,name,_asset,e))return false;
 // Hex and Square use the same i060p motion bank. The pool archive owns it.
 if(source.kind1480){f.close();if(!f.open(Common::FSNode(_game.join("nativePC/arc/room/st03/r301.arc")))||!arc.load(f,e))return false;}
 Common::Array<byte> data;bool found=false;for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path=="motion\\item\\i060p"&&arc.entries()[i].type==0x76820d81){if(found){e="Duplicate crank motion resource";return false;}found=true;if(!arc.readEntry(f,i,data,e))return false;}
 if(!found||!decodeMotions(data,_clips,e)||!decodeMotionChannelResources(data,_resources,e)||_clips.size()!=2||source.clip147C>=_clips.size()){e="Original crank motion profile is unavailable";return false;}
 _refresh.resourceBound=true;for(const auto &bone:_asset.bones){MotionRefreshBone b;b.position=b.bindPosition=bone.localBind.getPosition();b.scale=Math::Vector3d(1,1,1);if(!cabinBindQuaternion(bone.localBind,b.rotation,e))return false;_refresh.bones.push_back(b);_refresh.transitions.push_back(MotionTransitionBone());}
 for(uint channel=0;channel<4;++channel)_refresh.channels[channel].bones.resize(_asset.bones.size());
 NativeCrankMotionOwner motion(*this,e);if(!motion.assign())return false;_loaded=true;return true;
}
bool NativeCrankProp::activate(Common::String &e){
 if(!_valid||_loaded||(life.stateLow3()!=1&&life.stateLow3()!=2)){e="Crank source constructor/first execution state is unavailable";return false;}
 life.flags0C=(life.flags0C&0xfffffffaU)|2;life.query|=1;
 bool registered=false;if(!life.suppressRegisterFE0){if(!_registry.register4EC3A0(life,this,life.handle.low,int16(life.handle.high&65535),registered,e))return false;life.flags0C|=0xc00;life.registrationFE1=life.registrationFE2=0;}
 if(!load(e))return false;life.query=(life.query&~0xcU)|0x10U;e.clear();return true;
}
bool NativeCrankProp::resolveCrankOwner(CabinNativeHandle handle,CrankPropOwnerFields &out,bool &present,Common::String &e){
 const auto resolved=_registry.resolve4EC610(handle);present=resolved.life!=nullptr;if(!present)return true;
 if(resolved.owner!=_player.owner()||resolved.life!=_player.life){e="Resolved crank owner has no bound native player fields";return false;}
 for(uint i=0;i<2;++i)out.parts110[i]=_player.parts110[i];out.queryFF4=*_player.queryFF4;out.frame4EC=_player.motion->model.slots[0].frame;return true;
}
bool NativeCrankProp::crankQuery2(bool value,Common::String &){if(value)life.query|=2;else life.query&=~2U;return true;}
bool NativeCrankProp::crankActorUpdate573040(Common::String &e){if(!(life.query&0x20))return true;if(!_loaded){e="Crank model must load in the actual first execution phase";return false;}NativeCrankMotionOwner motion(*this,e);if(!motion.step())return false;source.frame4EC=_model.slots[0].frame;source.previous4F0=_model.slots[0].previous;return true;}
bool NativeCrankProp::crankRemove3C(Common::String &e){
 if(!(life.flags0C&0x2000U)&&(life.handle.high>>16)!=0xffff){if(!_registry.unregister4EC260(life,e))return false;life.handle.high|=0xffff0000U;}
 cabinNativeMarkRemovedFlags5356A0(life);e.clear();return true;
}
bool NativeCrankProp::update(float units,Common::String &e){if(!_valid||!std::isfinite(units)||units<0){e="Crank has no valid native execution clock/constructor";return false;}if(life.stateLow3()==1)return activate(e);if(life.stateLow3()!=2)return true;_units=units;++updates;return synchronizeCrankProp680730(source,*this,e);}
bool NativeCrankProp::retire(Common::String &e){
 if(life.stateLow3()==3){life.flags0C=(life.flags0C&~3U)|4;return true;}
 if(life.stateLow3()==4){life.flags0C=(life.flags0C&~0x3ffU)|0x3f8U;life.present=false;_posed=false;return true;}
 e="Crank retirement requires the source deferred removal state";return false;
}
bool NativeCrankProp::releaseExecutionResources(Common::String &e){
 if(life.stateLow3()!=0||life.executionGroup()!=127){e="Crank resource destruction requires actual execution unlink";return false;}
 if((life.handle.high>>16)<64&&!_registry.unregister4EC260(life,e))return false;
 _asset=SceneActorModel();_clips.clear();_resources.clear();pose.clear();normals.clear();
 _refresh=MotionRefreshState();_model=MotionControllerModel();_assignment=MotionAssignmentState();_controller=MotionControllerState();
 _valid=_loaded=_posed=life.present=false;e.clear();return true;
}
} }
