/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisamslaudio.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String &e,const char *s){e=s;return false;}
bool finite(const Math::Vector3d &v){return std::isfinite(v.x())&&std::isfinite(v.y())&&std::isfinite(v.z());}
float mul(float a,float b){volatile float v=a*b;return v;}
float add(float a,float b){volatile float v=a+b;return v;}
float cameraSquare(const Math::Vector3d &camera,const Math::Vector3d &point){
 const float x=camera.x()-point.x(),y=camera.y()-point.y(),z=camera.z()-point.z();return add(add(mul(y,y),mul(x,x)),mul(z,z));
}
} //namespace
bool evaluateLisaMslRoomScale(const Math::Vector3d &camera,const LisaMslAudioRoomHit &first,const LisaMslAudioRoomHit &reverse,float &out){
 if(!first.hit){out=1;return true;}
 if(!reverse.hit){out=.8f;return true;}
 if(!finite(camera)||!finite(first.position)||!finite(reverse.position))return false;
 if(cameraSquare(camera,first.position)<=150.f||cameraSquare(camera,reverse.position)<=150.f){out=1;return true;}
 out=fabsf(camera.y()-first.position.y())>350.f||fabsf(camera.y()-reverse.position.y())>350.f?.5f:.8f;return true;
}
bool dispatchLisaMslAudio(MotionSignalState &s,MotionControllerState &c,
 const LisaMslAudioProfile &p,bool jointBound,const Math::Vector3d &joint,
 LisaMslAudioBackend &backend,Common::String &e){
 e.clear();bool pending=false;
 for(uint i=0;i<3;++i){if(s.markers[i]!=c.markers[i])return fail(e,"Lisa MSL/controller FIFO owners disagree");pending|=(s.markers[i]>>8)!=0;}
 if(p.actorFamily!=19 || p.multipleProfiles || (p.activeFamily!=19 && p.activeFamily!=255))return fail(e,"Lisa main audio requires the actual nonvariant em0a family19 profile");
 const bool emit=p.managerPresent && p.activeFamily!=255 && p.bankPresent;
 if(pending && emit && (!jointBound || !finite(joint) || !finite(p.globalOffset) || !backend.bound()))return fail(e,"Lisa audio has no complete posed-joint/spatial backend owner");
 const bool filter=(p.commonFlags&(1U<<27))==0;
 if(pending && emit && filter && !std::isfinite(p.roomReverbGain))return fail(e,"Lisa audio room reverb gain owner is not finite");
 Math::Vector3d position;
 if(pending && emit){
  // Keep the original SSE operand order (X offset+joint,Y/Z joint+offset).
  position=Math::Vector3d(p.globalOffset.x()+joint.x(),joint.y()+p.globalOffset.y(),joint.z()+p.globalOffset.z());
  if(!finite(position))return fail(e,"Lisa audio joint/offset sum is not finite");
 }
 for(uint i=0;i<3;++i){
  const byte sound=byte(s.markers[i]>>8);if(!sound)continue;
  if(emit){const uint cue=uint(sound)-1;backend.queueCue(cue,position);
   if(filter){const float scale=backend.roomScale(position);backend.queueScale(cue,scale);backend.queueReverbGain(cue,p.roomReverbGain);}
  }
  //The original clears after sound/occlusion/reverb,even without manager.
  s.markers[i]&=255;c.markers[i]=s.markers[i];
 }
 return true;
}
} }
