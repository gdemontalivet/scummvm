/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "engines/reevengi/hd/poolcrank.h"
#include "engines/reevengi/hd/crankequipment.h"
#include "engines/reevengi/hd/cabinplayercontrol.h"
#include "engines/reevengi/hd/sourceeuler.h"
#include "engines/reevengi/hd/render.h"
#include "common/file.h"
#include "common/fs.h"
#include "image/png.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
static uint assertions=0,frames=0,cycles=0,captures=0;
#define CHECK(x) do{++assertions;if(!(x)){warning("HD pool crank detail line%d: %s; %s",__LINE__,#x,e.c_str());if(e.empty())e=#x;return false;}}while(0)
static bool world(const SceneActorTransform&a,SourceActorWorldState&s,Common::String&e){for(uint i=0;i<3;++i){s.position[i]=a.position.getData()[i];s.scale[i]=a.scale.getData()[i];}for(uint i=0;i<4;++i)s.quaternion[i]=a.rotation.getData()[i];return sourceLocalMatrix78DFE0(s,e)&&sourceWorldMatrix78E180(s,nullptr,0,e);}
struct Host:PoolCrankMotionBridge,private CabinPlayerControlHost{
 CabinPlayerAssets &assets;CabinPlayerMotionRuntime &motion;PoolCrankPlayer &player;CabinPlayerControlState control;uint assignments=0,parts=0;
 CabinNativeLifeRegistry &registry;CabinNativeSerial &serial;NativeExecution &execution;CabinNativeLife ownerLife;CrankPropPlayerBinding binding;Common::Path game;NativeCrankEquipment equipment;CabinNativeHandle held;bool ready=false;
 Host(CabinPlayerAssets&a,CabinPlayerMotionRuntime&m,PoolCrankPlayer&p,CabinNativeLifeRegistry&r,CabinNativeSerial&seq,NativeExecution&x,const Common::Path&path,Common::String&e):PoolCrankMotionBridge(a,m),assets(a),motion(m),player(p),registry(r),serial(seq),execution(x),game(path),equipment(r,seq,x,binding,path){
  control.partsKnown=control.contextCf2e84Known=control.contextCf2e84Present=true;control.parts110[0]=1;
  sync();binding.life=&ownerLife;binding.motion=&motion;binding.parts110=control.parts110;binding.queryFF4=&control.script.queryFF4;
  // Resource fixture: actual constructor identity/category3 and stable field
  // binding. Normal player/weapon startup and registered IK are not implied.
  cabinNativeConstructIdentity5F66C0(serial,ownerLife);cabinNativeIdentityBits(ownerLife,0xfffffc7fU,0x60);ownerLife.present=true;ownerLife.flags0C=2;
  bool result=false;ready=registry.register4EC3A0(ownerLife,&binding,ownerLife.handle.low,0,result,e)&&result;
 }
 ~Host(){Common::String e;execution.removeGroup754630(19,e);execution.updateGroup754730(19,0,1,0,e);execution.updateGroup754730(19,0,1,0,e);equipment.collectRetired();if((ownerLife.handle.high>>16)<64)registry.unregister4EC260(ownerLife,e);}
 void sync(){control.script=player.script;control.crankOffset1A20=Math::Vector4d(player.offset1A20.x(),player.offset1A20.y(),player.offset1A20.z(),0);}
 bool tick(float units,Common::String&e){sync();return execution.updateGroup754730(19,units,0,0,e);}
 const NativeCrankProp &prop()const{return equipment.prop(0);}
 bool align6818C0(const Math::Vector3d&p,float yaw,Common::String&e)override{motion.actor.position=p;return writeYaw78DF50(yaw,e);}
 bool writePosition40(const Math::Vector3d&p,Common::String&)override{motion.actor.position=p;return true;}
 bool writeYaw78DF50(float yaw,Common::String&e)override{return sourceEuler78D510(0x30004,Math::Vector3d(0,yaw,0),kSourceModernPacked,motion.actor.rotation,e);}
 bool clearQuery4(Common::String&e)override{return cabinPlayerQuery476120(player.script,~4U,e);}
 bool assign680FB0(uint32 m,uint32 s,uint32 f,uint32 b,Common::String&e)override{++assignments;return PoolCrankMotionBridge::assign680FB0(m,s,f,b,e);}
 bool equipment6A4C50(uint32 mode,Common::String&e)override{sync();if(!cabinPlayerEquipment6A4C50(control,mode,*this,e))return false;player.script=control.script;held.low=control.held1D64.low;held.high=control.held1D64.high;return true;}
 bool resolve(CabinPlayerOwnerHandle key,CabinPlayerOwnedActor *&out,Common::String&e)override{
  CabinNativeHandle h;h.low=key.low;h.high=key.high;out=equipment.resolveCrank(key);if(registry.resolve4EC610(h).life&&!out){e="Fixture has no actual current weapon view";return false;}return true;
 }
 bool publishParts(const uint32(&words)[2],Common::String&e)override{++parts;return publishCabinPlayerPartView64(assets,motion,words,e);}
 bool createCrankProp(CabinPlayerControlState&s,bool hex,CabinPlayerOwnerHandle&out,bool&created,Common::String&e)override{return equipment.createCrankProp(s,hex,out,created,e);}
 bool assign(uint32,uint32,uint32,uint32,Common::String&e)override{e="Normal player reset is not a resource fixture";return false;}
 bool restoreSavedWeapon(uint32,uint32,CabinPlayerControlState&,Common::String&e)override{e="Actual saved-weapon factory is absent";return false;}
 bool admitReset(const CabinPlayerControlState&,Common::String&e)override{e="Actual normal registered IK is absent";return false;}
 CabinPlayerLeg1570 *leg1570()override{return nullptr;}CabinPlayerChain1574 *chain1574()override{return nullptr;}
 bool synchronousModelPass(CabinPlayerControlState&,Common::String&)override{return false;}
 bool reposeWithoutClock(CabinPlayerControlState&,Common::String&)override{return false;}
 bool verticalCacheMove681070(CabinPlayerControlState&,float,Common::String&)override{return false;}
};
static bool step(const CabinPlayerAssets&a,CabinPlayerMotionRuntime&s,Common::String&e){const auto n=s.clockSteps;CHECK(beginCabinPlayerMotionFrame(s,1,e));CHECK(maintainCabinPlayerMotionFrame(a,s,e));CHECK(snapshotCabinPlayerMotionPrevious(s,e));CHECK(sampleCabinPlayerMotionModel(a,s,e));CHECK(advanceCabinPlayerMotionClock(a,s,e));CHECK(blendCabinPlayerMotionTransitions(a,s,e));SourceActorWorldState w;CHECK(world(s.actor,w,e));CHECK(publishCabinPlayerMotionSourceWorld(s,w,s.updateEpoch,e));CHECK(publishCabinPlayerMotionControllerFrame(s,e));CHECK(s.clockSteps==n+1);++frames;return true;}
static bool finite(const Common::Array<Math::Vector3d>&v){if(v.empty())return false;for(const auto&p:v)for(uint i=0;i<3;++i)if(!std::isfinite(p.getData()[i]))return false;return true;}
static bool capture(const char*out,uint ch,uint reverse,uint prior,uint sample,const CabinPlayerAssets&a,const CabinPlayerMotionRuntime&s,const NativeCrankProp&prop,Common::String&e){
 CHECK(finite(prop.pose));
 const auto format=Graphics::PixelFormat::createFormatRGBA32();Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,format);image.fillRect(image.getRect(),format.RGBToColor(30,34,38));
 const auto p=s.actor.position;RoomCamera c={};c.position[0]=p.x()+280;c.position[1]=p.y()+200;c.position[2]=p.z()+300;c.target[0]=p.x();c.target[1]=p.y()+90;c.target[2]=p.z();c.fovY=40;
 RoomProjection projection(c, kSceneWidth, kSceneHeight);Common::Array<float> depth;depth.resize(kScenePixels);for(auto&d:depth)d=100000;
 drawPlayer(image,a.body.mesh,projection,Math::Vector3d(),0,depth,&a.body.materials,&a.body.textures,&s.published->worldVertices,nullptr,&s.published->worldNormals);
 Graphics::Surface body;body.copyFrom(image);
 if(prop.visible())drawPlayer(image,prop.asset().mesh,projection,Math::Vector3d(),0,depth,&prop.asset().materials,&prop.asset().textures,&prop.pose,nullptr,&prop.normals);
 uint propPixels=0;for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)propPixels+=READ_UINT32(body.getBasePtr(x,y))!=READ_UINT32(image.getBasePtr(x,y));body.free();CHECK(propPixels>=5);
 debug("HD crank retained draw character%u reverse%u frame%u: %u prop pixels",ch,reverse,sample,propPixels);
 uint pixels=0;for(int y=0;y<image.h;++y)for(int x=0;x<image.w;++x)pixels+=*(uint32*)image.getBasePtr(x,y)!=format.RGBToColor(30,34,38);CHECK(pixels>1000);
 if(!out){image.free();return true;}const auto path=Common::Path(out).join(Common::String::format("crank-c%u-r%u-p%u-%u.png",ch,reverse,prior,sample));Common::DumpFile f;CHECK(f.open(path));CHECK(Image::writePNG(f,image));image.free();++captures;return true;
}
static bool replay(const char*game,const char*out,uint ch,uint reverse,uint prior,CabinNativeLifeRegistry&registry,CabinNativeSerial&serial,NativeExecution&execution,Common::String&e){
 CabinPlayerAssets a;CHECK(loadCabinPlayerAssets(Common::Path(game),ch,2,a,e));SceneActorTransform actor;actor.position=Math::Vector3d(1090,500,-1150);SourceActorWorldState w;CHECK(world(actor,w,e));CabinPlayerMotionRuntime motion;CHECK(initializeCabinPlayerMotionRuntimeWithSourceWorld(a,actor,w,0,motion,e));CHECK(bindCabinPlayerMotionMirrorModel(a,motion,a.rawBind,e));CHECK(assignCabinPlayerMotion(a,motion,prior,0,0x11,0,e));
 PoolCrankPlayer p;p.script.querySpatialBindingKnown=true;p.script.querySpatialBound=true;p.script.queryFF4=6;requestPoolSquareCrank(p,reverse);Host h(a,motion,p,registry,serial,execution,Common::Path(game),e);CHECK(h.ready);const float expected=reverse?float(uint32(int64(motion.model.slots[0].end-1))):0;uint n=0;
 for(;n<400&&p.script.phase1438!=3;++n){const auto before=motion.clockSteps;const auto phase=p.script.phase1438;CHECK(advancePoolCrankAction(p,h,e));CHECK(motion.clockSteps==before);if(n==0){CHECK(motion.controller.frame==expected);CHECK(motion.actor.position.x()==p.anchor1C20.x());CHECK(motion.actor.position.y()==500);}if(phase==2&&p.script.phase1438!=2)++cycles;CHECK(step(a,motion,e));CHECK(h.equipment.size()==1);CHECK(h.tick(1,e));
 CHECK(h.prop().life.stateLow3()==2);CHECK(registry.resolve4EC610(h.held).owner==&h.prop());
 CHECK(h.prop().source.frame4EC==h.prop().primary().frame);CHECK(h.prop().source.previous4F0==h.prop().primary().previous);
 CHECK(finite(motion.published->worldVertices));CHECK((motion.actor.position-p.anchor1C20).length()<100);if(prior==0&&(n==20||n==40))CHECK(capture(out,ch,reverse,prior,n,a,motion,h.prop(),e));}
 CHECK(n<400);CHECK(p.script.phase1438==3&&p.repeats1D60==0);CHECK(h.assignments==3&&h.parts==1);CHECK((p.script.queryFF4&4)==0);const auto before=motion.clockSteps;const auto mesh=motion.published;for(uint i=0;i<10;++i)CHECK(advancePoolCrankAction(p,h,e));CHECK(motion.clockSteps==before&&motion.published==mesh);
 const auto propClocks=h.prop().clockSteps;CHECK(propClocks==n);const auto held=h.held;
 CHECK(execution.count754500(19)==1&&execution.phase(5).size()==1);
 p.script.queryFF4&=~2U;CHECK(h.tick(0,e));CHECK(!h.prop().visible());CHECK(h.prop().life.stateLow3()==2);p.script.queryFF4|=2;CHECK(h.tick(0,e));CHECK(h.prop().visible());
 // Real mode0 removes the registered prop and republishes empty-hand groups;
 // full6A5190/normal IK reset remains a separate mandatory owner.
 CHECK(h.equipment6A4C50(0,e));CHECK(h.prop().life.stateLow3()==3);CHECK(!h.prop().visible());CHECK(!registry.resolve4EC610(held).life);CHECK(h.prop().clockSteps==propClocks+2);
 CHECK(h.tick(1,e)&&h.prop().life.stateLow3()==4);CHECK(h.tick(1,e)&&h.prop().life.stateLow3()==0);CHECK(!h.equipment.node(0).linked());CHECK(execution.phase(5).empty());CHECK(execution.count754500(19)==0);h.equipment.collectRetired();CHECK(h.equipment.size()==0);CHECK(registry.freeCount()==63);
 // A second factory-created prop observes loss of its registered player.
 CHECK(h.equipment6A4C50(3,e));CHECK(h.prop().source.kind1480==1);CHECK((h.held.high>>16)==0xffff);CHECK(!registry.resolve4EC610(h.held).life);
 CHECK(execution.updateGroup754730(19,1,0,1,e));CHECK(h.prop().life.stateLow3()==1);CHECK(h.prop().clockSteps==0);
 CHECK(h.tick(1,e));CHECK(h.prop().life.stateLow3()==2&&h.prop().clockSteps==1);const auto orphan=h.held;
 cabinNativeMarkRemovedFlags5356A0(h.ownerLife);CHECK(!registry.resolve4EC610(h.ownerLife.handle).life);CHECK(h.tick(1,e));CHECK(h.prop().life.stateLow3()==3);CHECK(!registry.resolve4EC610(orphan).life);CHECK(h.tick(1,e)&&h.prop().life.stateLow3()==4);CHECK(h.tick(1,e)&&h.prop().life.stateLow3()==0);h.equipment.collectRetired();CHECK(h.equipment.size()==0);CHECK(registry.freeCount()==63);CHECK(execution.count754500(19)==0);CHECK(execution.phase(5).empty());
 debug("HD pool crank profile character%u reverse%u prior%x cycles3 ticks%u clock%llu initial%.9g end%.9g",ch,reverse,prior,n,(unsigned long long)motion.clockSteps,expected,motion.controller.end);return true;
}
static bool runPoolCrankResourceReplay(const char*game,const char*out,Common::String&e){
 CabinNativeLifeRegistry registry;CabinNativeSerial serial;NativeExecution execution(64,64);
 for(uint ch=0;ch<2;++ch)for(uint r=0;r<2;++r)for(uint prior:{0U,0x200U}){CHECK(replay(game,out,ch,r,prior,registry,serial,execution,e));CHECK(registry.freeCount()==64);}
 CHECK(serial.counter==24);return true;
}
} // anonymous namespace
bool ProbeEngine::verifyPoolCrank(){
 assertions=frames=cycles=captures=0;
 const Common::String game=ConfMan.getPath("path").toString(Common::Path::kNativeSeparator);
 const Common::String output=ConfMan.hasKey("hd_transition_capture")?ConfMan.getPath("hd_transition_capture").toString(Common::Path::kNativeSeparator):Common::String();
 if(!runPoolCrankResourceReplay(game.c_str(),output.empty()?nullptr:output.c_str(),_status))return false;
 if(!verifyPoolGameplay())return false;
 debug("HD pool crank: PASS %u assertions, %u source-phase frames, %u actual cycle completions, %u captures; source native motion/action, retained original crank actor/primary clock, shared source registry, actual equipment factory/group19 load-and-update/phase5/retirement, part/query visibility. Player startup/current weapon/registered IK, other execution phases, room collision and movie owners remain separate",assertions,frames,cycles,captures);
 _status.clear();return true;
}
} }
