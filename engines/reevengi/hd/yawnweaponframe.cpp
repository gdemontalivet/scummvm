/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawnweaponframe.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool prepareYawnWeaponFrame(uint height,float yaw,const Math::Vector3d &bone2,Math::Matrix4 &worldToWeapon) {
 if(height>2 || !std::isfinite(yaw))return false;
 for(uint i=0;i<3;++i)if(!std::isfinite(bone2.getData()[i]))return false;
 const float pitch=height==0 ? -.5235987901687622f:height==2 ? .5235987901687622f:0;
 const float cy=cosf(yaw),sy=sinf(yaw),cp=cosf(pitch),sp=sinf(pitch);
 Math::Matrix4 frame;frame.setToIdentity();
 frame(0,0)=cy;frame(1,0)=0;frame(2,0)=-sy;
 frame(0,1)=sy*sp;frame(1,1)=cp;frame(2,1)=cy*sp;
 frame(0,2)=sy*cp;frame(1,2)=-sp;frame(2,2)=cy*cp;
 frame.setPosition(bone2-Math::Vector3d(frame(0,2),frame(1,2),frame(2,2))*30.f);
 // The source computes a full inverse, rather than assuming that the rounded
 // trigonometric basis has exactly unit determinant.
 if(!frame.inverse())return false;
 for(uint i=0;i<16;++i)if(!std::isfinite(frame.getData()[i]))return false;
 worldToWeapon=frame;return true;
}
bool YawnModelWeaponPose::root(Math::Matrix4 &matrix) const {
 if(!std::isfinite(_actor.yaw) || !std::isfinite(_actor.scale) || _actor.scale<=0)return false;
 for(uint i=0;i<3;++i)if(!std::isfinite(_actor.position.getData()[i]))return false;
 const float c=cosf(_actor.yaw)*_actor.scale,s=sinf(_actor.yaw)*_actor.scale;
 Math::Matrix4 next;next.setToIdentity();next(0,0)=c;next(0,2)=s;next(1,1)=_actor.scale;next(2,0)=-s;next(2,2)=c;next.setPosition(_actor.position);
 matrix=next;return true;
}
bool YawnModelWeaponPose::weaponBone(byte id,Math::Matrix4 &world,bool &present) {
 int selected=-1;
 for(uint i=0;i<_model.bones.size();++i)if(_model.bones[i].animationId==id){if(selected>=0)return false;selected=i;}
 if(selected<0){present=false;return true;}
 if(uint(selected)>=_actor.bonePose.size())return false;
 Math::Matrix4 base;if(!root(base))return false;
 const auto &local=_actor.bonePose[selected];Math::Matrix4 next=base*local;
 for(uint i=0;i<16;++i)if(!std::isfinite(next.getData()[i]))return false;
 world=next;present=true;return true;
}
} }
