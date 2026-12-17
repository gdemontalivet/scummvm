/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "actorframe20.h"
namespace Reevengi { namespace HD {
namespace {float add(float a,float b){volatile float r=a+b;return r;}float sub(float a,float b){volatile float r=a-b;return r;}float mul(float a,float b){volatile float r=a*b;return r;}}
bool prepareActorFrame20(const GameControlWords&g,ActorRemovalFields&removal,uint32&query,
 ActorFrame20Fields&f,ActorFrame20PrepareHost&host,bool&entered,Common::String&e){
 entered=false;if(g.suppressesActorPost()){e.clear();return true;}
 bool any=false;for(const auto&h:removal.effects1610)any|=h.low!=0xffffffffU||h.high!=0xffffffffU;
 if(any){bool manager=false;if(!host.effectManager(manager,e))return false;
  if(manager)for(auto&h:removal.effects1610)if(h.low!=0xffffffffU||h.high!=0xffffffffU){bool exists=false;if(!host.effectExists(h,exists,e))return false;if(!exists)h=SourceEffectHandle();}
 }
 if(g.word28&0x10)query&=0x7fffffffU;
 Math::Vector3d point;if(!host.joint50Zero(point,e))return false;
 f.anchor1670=point;f.anchorW167C=0;entered=true;e.clear();return true;
}
void resetActorRoute5726E0(CrowRouteState&route){if(!(route.flags&1))route.cached=false;route.flags=0;}
bool actorOverlayFamily5E1C30(uint32 family){return (family>=9&&family<=28)||(family>=31&&family<=42)||family==49;}
bool advanceActorFrame20(const GameControlWords&g,ActorRemovalFields&removal,uint32&query,
 ActorFrame20Fields&f,CrowRouteState&route,ActorFrame20Host&host,Common::String&e){
 bool entered=false;if(!prepareActorFrame20(g,removal,query,f,host,entered,e))return false;if(!entered)return true;
 resetActorRoute5726E0(route);if(!host.logic681410(e))return false;
 if(!(g.word28&0x10)){e.clear();return true;}
 bool player=false;int32 health=0;if(!host.primaryActor(player,health,e))return false;
 uint32 target=0,primary=0;host.overlayInputs(target,primary);
 if(target||(player&&health<=0)||primary==4||(g.word2C&(1U<<17)))query|=0x80000000U;
 if(!actorOverlayFamily5E1C30(host.family1460())){e.clear();return true;}
 const byte overlay=(query>>31)&1;
 if((f.overlay1660^overlay)&1){f.direction1661=overlay;f.active1662=1;}f.overlay1660=overlay;
 if(f.active1662){
  if(f.direction1661){f.fade1664=add(host.units1C(),f.fade1664);if(f.fade1664>=15){f.fade1664=15;f.active1662=0;}}
  else{f.fade1664=sub(f.fade1664,host.units1C());if(f.fade1664<=0){f.fade1664=0;f.active1662=0;}}
 }
 f.normalized1668=mul(f.fade1664,.06666667014360428f);e.clear();return true;
}
} }
