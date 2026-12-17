/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinmslaudio.h"
namespace Reevengi { namespace HD {
bool dispatchCabinLisaMslAudio(CabinMotionRuntime &s,const LisaMslAudioProfile &p,
 LisaMslAudioBackend &backend,Common::String &e){
 e.clear();if(!s.bound || s.child!=-1 || s.modelChannelCount!=2 || s.auxiliaryLanesPerChannel!=4){e="Lisa main audio requires its actual two-slot main model runtime";return false;}
 bool pending=false;for(uint i=0;i<3;++i)pending|=(s.signals.markers[i]>>8)!=0;
 const bool emit=p.managerPresent && p.bankPresent && p.activeFamily!=255;
 Math::Matrix4 joint;bool rootFallback=false,jointBound=false;
 if(pending && emit){
  if(!s.published){e="Lisa audio has no actual published pose";return false;}
  //7F6020 maps authored animationID0 through the real MOD byte map; absent
  //ID uses the source root+B0 fallback. Never treat0 as a physical index.
  if(!cabinMotionWorldJoint(s,false,0,s.published->epoch,joint,rootFallback,e))return false;
  jointBound=true;
 }
 return dispatchLisaMslAudio(s.signals,s.controller,p,jointBound,jointBound?joint.getPosition():Math::Vector3d(),backend,e);
}
} }
