/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisabodyframe.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
float add(float a,float b){volatile float v=a+b;return v;}
float mul(float a,float b){volatile float v=a*b;return v;}
float sub(float a,float b){volatile float v=a-b;return v;}
bool finite(const Math::Vector3d&p){return std::isfinite(p.x())&&std::isfinite(p.y())&&std::isfinite(p.z());}
} //namespace
bool accumulateLisaDisplacement6811C0(Math::Vector3d&state,const Math::Vector3d&delta,Common::String&e){
 if(!finite(state)||!finite(delta)){e="Deferred actor displacement is nonfinite";return false;}
 const Math::Vector3d next(add(state.x(),delta.x()),add(state.y(),delta.y()),add(state.z(),delta.z()));
 if(!finite(next)){e="Deferred actor displacement overflow";return false;}state=next;e.clear();return true;
}
bool prepareLisaRootFields681410(LisaRootFrameFields&state,LisaRootFrameHost&host,Common::String&e){
 if(!finite(state.position)||!finite(state.home10C0)||!finite(state.displacement10D0)){e="Actor root-frame fields are nonfinite";return false;}auto next=state;
 const Math::Vector3d delta(state.position.x()-state.home10C0.x(),state.position.y()-state.home10C0.y(),state.position.z()-state.home10C0.z());
 const float square=add(add(mul(delta.y(),delta.y()),mul(delta.x(),delta.x())),mul(delta.z(),delta.z()));
 const Math::Vector3d shifted(add(state.displacement10D0.x(),state.position.x()),add(state.displacement10D0.y(),state.position.y()),add(state.position.z(),state.displacement10D0.z()));
 if(!finite(delta)||!std::isfinite(square)||!finite(shifted)){e="Actor root-frame delta overflow";return false;}
 if((state.flags1440&0x40)&&square>1.1920928955078125e-7f){
  if(!host.cacheOnlyMove681070(delta,e))return false;next.home10C0=state.position;host.rootCenter1140(state.position);
 }else if(!host.refreshCenters4741B0(e))return false;
 next.flags1440&=~0x40U;next.previous10B0=state.position;next.position=shifted;next.displacement10D0=Math::Vector3d();
 state=next;e.clear();return true;
}
bool sourceLisaMoved681390(const Math::Vector3d&p,const Math::Vector3d&previous,uint32&flags,bool&changed,Common::String&e){
 if(flags&0x10){flags&=~0x10U;changed=true;e.clear();return true;}
 if(!finite(p)||!finite(previous)){e="Actor movement predicate has nonfinite roots";return false;}
 const auto delta=p-previous;const float square=add(add(mul(delta.y(),delta.y()),mul(delta.x(),delta.x())),mul(delta.z(),delta.z()));
 if(!std::isfinite(square)){e="Actor movement predicate overflow";return false;}
 changed=square>1.1920928955078125e-7f;e.clear();return true;
}
bool finishLisaMotionAnchor572BC0(const YawnActorBaseState&base,uint32&parameter,uint32&flags,LisaMotionAnchorHost&host,Common::String&e){
 if(!(parameter&1)){e.clear();return true;}
 const uint selected=(parameter>>4)&1;const uint32 id=base.boneIds[selected];
 if(id!=0xffffffffU){
  Math::Vector3d point;bool mapped=false;
  if(!host.actorBaseBone(byte(id),point,mapped)){e="Motion anchor current-bone owner refused";return false;}
  if(mapped){
   const float x=sub(base.points[selected].x(),point.x()),z=sub(base.points[selected].z(),point.z());
   const float square=add(mul(z,z),mul(x,x));
   if(!std::isfinite(x)||!std::isfinite(z)||!std::isfinite(square)){e="Motion anchor XZ delta is nonfinite";return false;}
   if(square>1.1920928955078125e-7f && square<2500.f){
    if(!host.moveAnchor681070(Math::Vector3d(x,0,z),e))return false;
    flags|=0x10;
   }
  }
 }
 if(parameter&2)parameter=0;
 e.clear();return true;
}
YawnBodyDimensions sourceLisaInitializedBodyDimensions(){YawnBodyDimensions s;s.radius=s.offset=s.targetRadius=s.targetOffset=35;s.updates=5;return s;}
bool advanceSourceBodyTimer(float &timer,float units){if(!std::isfinite(timer)||!std::isfinite(units))return false;if(timer>0&&timer<18000.f){const float next=timer-units;if(!std::isfinite(next))return false;timer=next<0?0:next;}return true;}
bool advanceLisaBodyCommonFrame(LisaBodyCommonFrame&state,LisaBodyCommonHost&host,Common::String&e){
 if(!finite(state.position)||!std::isfinite(state.timer13E0)||!std::isfinite(state.units)){e="Lisa common frame has nonfinite actor/timer fields";return false;}auto next=state;
 if(!advanceYawnActorBase(next.base,host)){e="Lisa common frame cached bone owner refused";return false;}
 bool present=false;Math::Vector3d p;if(!host.playerPosition(present,p)){e="Lisa common frame player lookup is unbound";return false;}
 if(present){if(!finite(p)){e="Lisa common frame player position is not finite";return false;}const float dx=state.position.x()-p.x(),dz=state.position.z()-p.z();next.distanceSquared1584=mul(dz,dz)+mul(dx,dx);next.distance1588=sqrtf(next.distanceSquared1584);if(!std::isfinite(next.distance1588)){e="Lisa player distance overflow";return false;}}
 if(!advanceSourceBodyTimer(next.timer13E0,next.units)){e="Lisa681B60 timer owner refused";return false;}state=next;e.clear();return true;
}
} }
