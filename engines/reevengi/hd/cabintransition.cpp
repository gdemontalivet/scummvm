/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabintransition.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
float mul(float a,float b){volatile float v=a*b;return v;}
float add(float a,float b){volatile float v=a+b;return v;}
float sub(float a,float b){volatile float v=a-b;return v;}
bool finite(float v){return std::isfinite(v) && fabsf(v)<1e12f;}
}
bool applyCabinMotionTransitions(MotionRefreshState &state,const MotionControllerModel &model,const Common::Array<byte> &flags,Common::String &error){
 if(state.channelCount!=2 || flags.size()!=state.bones.size() || state.transitions.size()!=state.bones.size()){error="Cabin transition source model/cache/flag owners are incomplete";return false;}
 bool active=false;for(uint c=0;c<2;++c)active|=(model.slots[c].status&0x100)!=0;
 auto s=state;if(!active){s.retainedFlags=0;state=s;error.clear();return true;}
 for(uint i=0;i<s.bones.size();++i){
  const auto &cache=s.transitions[i];if(cache.owner==-1 || (flags[i]&0x41))continue;
  if(cache.owner<0 || cache.owner>=2){error="Cabin transition cache has invalid concrete owner";return false;}
  const float weight=model.slots[cache.owner].blend;if(!finite(weight)){error="Cabin transition clock weight is not finite";return false;}if(weight==0)continue;
  auto &bone=s.bones[i];for(uint k=0;k<4;++k)if(!finite(cache.rotation.getData()[k])||!finite(bone.rotation.getData()[k])){error="Cabin transition quaternion owner is not finite";return false;}
  const float dot=add(add(mul(cache.rotation.x(),bone.rotation.x()),mul(cache.rotation.y(),bone.rotation.y())),add(mul(cache.rotation.w(),bone.rotation.w()),mul(cache.rotation.z(),bone.rotation.z())));
  const bool negative=dot<0;Math::Vector4d q;for(uint k=0;k<4;++k){float to=cache.rotation.getData()[k];if(negative)to=-to;q.getData()[k]=add(mul(sub(to,bone.rotation.getData()[k]),weight),bone.rotation.getData()[k]);}
  const float square=negative?add(add(mul(q.w(),q.w()),mul(q.z(),q.z())),add(mul(q.y(),q.y()),mul(q.x(),q.x()))):add(add(mul(q.x(),q.x()),mul(q.y(),q.y())),add(mul(q.z(),q.z()),mul(q.w(),q.w())));
  if(!(square>0) || !finite(square)){error="Cabin transition quaternion normalization is singular";return false;}volatile float reciprocal=1.f/sqrtf(square);
  for(uint k=0;k<4;++k)bone.rotation.getData()[k]=mul(reciprocal,q.getData()[k]);
  for(uint k=0;k<3;++k){const float p=bone.position.getData()[k],t=cache.position.getData()[k],scale=bone.scale.getData()[k],toScale=cache.scale.getData()[k];if(!finite(p)||!finite(t)||!finite(scale)||!finite(toScale)){error="Cabin transition position/scale owner is not finite";return false;}bone.position.getData()[k]=add(mul(sub(t,p),weight),p);bone.scale.getData()[k]=add(mul(sub(toScale,scale),weight),scale);}
 }
 state=s;error.clear();return true;
}
} }
