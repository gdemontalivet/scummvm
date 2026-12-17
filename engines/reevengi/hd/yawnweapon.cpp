/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawnweapon.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool finitePoint(const Math::Vector3d &point) {
 for(uint axis=0;axis<3;++axis)if(!std::isfinite(point.getData()[axis]))return false;
 return true;
}
static bool finiteMatrix(const Math::Matrix4 &matrix) {
 for(uint element=0;element<16;++element)if(!std::isfinite(matrix.getData()[element]))return false;
 return true;
}
static float product(float a,float b) {volatile float value=a*b;return value;}
// Keep original SSE (y*b+x*a)+(z*c+translation) grouping, reciprocal W and
// scalar rounding. Broad offsets use translation0/W1, not a point transform.
static bool transformPoint(const Math::Matrix4 &matrix,const Math::Vector3d &point,
 bool broad,Math::Vector3d &out) {
 const float x=point.x(),y=point.y(),z=point.z();
 const float denominator=(product(y,matrix(3,1))+product(x,matrix(3,0)))+(product(z,matrix(3,2))+(broad ? 1.f:matrix(3,3)));
 if(!std::isfinite(denominator))return false;
 const float reciprocal=denominator==0 ? 0:1.f/denominator;
 if(!std::isfinite(reciprocal))return false;
 float value[3];
 for(uint axis=0;axis<3;++axis) {
  const float sum=(product(y,matrix(axis,1))+product(x,matrix(axis,0)))+
                  (product(z,matrix(axis,2))+(broad ? 0.f:matrix(axis,3)));
  value[axis]=product(sum,reciprocal);
  if(!std::isfinite(sum) || !std::isfinite(value[axis]))return false;
 }
 out=Math::Vector3d(value[0],value[1],value[2]);return true;
}
static uint profileBone(uint index) {return index ? index+19:1;}
static Math::Vector3d profileOffset(uint index) {return Math::Vector3d(0,index ? -20.f:-25.f,0);}
static float profileHeight(uint index) {return index ? 20.f:50.f;}
bool buildYawnWeaponTarget(const Math::Vector3d &position,const Math::Matrix4 &root,
 YawnWeaponPoseHost &host,KnifeTarget &target) {
 if(!finitePoint(position) || !finiteMatrix(root))return false;
 KnifeTarget next;next.actor=target.actor;next.position=position;
 for(uint index=0;index<28;++index) {
  Math::Vector3d offset;if(!transformPoint(root,profileOffset(index),true,offset))return false;
  Math::Matrix4 world;bool present=false;
  if(!host.weaponBone(byte(profileBone(index)),world,present))return false;
  Math::Vector3d anchor=position;
  if(present) {
   // Broad candidates read only the mapped bone's current XYZ, not its
   // rotation/scale. Do not reject unrelated nonfinite matrix components.
   anchor=world.getPosition();
   if(!finitePoint(anchor))return false;
  }
  KnifeCapsule capsule;capsule.bottom=offset+anchor;capsule.radius=index ? 40.f:50.f;
  capsule.height=profileHeight(index);if(!finitePoint(capsule.bottom))return false;
  next.capsules.push_back(capsule);
 }
 target=next;return true;
}
bool sampleYawnWeaponMidpoints(const Math::Matrix4 &attackerRoot,YawnWeaponPoseHost &host,
 Common::Array<YawnWeaponMidpoint> &points) {
 if(!finiteMatrix(attackerRoot))return false;
 Common::Array<YawnWeaponMidpoint> next;
 for(uint index=0;index<28;++index) {
  Math::Matrix4 world;bool present=false;const uint bone=profileBone(index);
  if(!host.weaponBone(byte(bone),world,present))return false;
  if(present && !finiteMatrix(world))return false;
  Math::Vector3d local=profileOffset(index);local.y()=product(profileHeight(index),.5f)+local.y();
  YawnWeaponMidpoint point;point.bone=present ? bone:0;
  if(!transformPoint(present ? world:attackerRoot,local,false,point.point))return false;
  next.push_back(point);
 }
 points=next;return true;
}
float yawnWeaponBoneRange(uint weaponClass) {
 switch(weaponClass) {
 case 1:case 6:case 7:case 9:case 10:case 11:return 300.f;
 case 5:return 500.f;
 default:return 3000.f;
 }
}
bool rankYawnWeaponBones(const Common::Array<YawnWeaponMidpoint> &points,
 const Math::Matrix4 &worldToWeapon,float range,uint &bone) {
 if(!finiteMatrix(worldToWeapon) || !std::isfinite(range) || range<0 || points.size()>1000000)return false;
 float best=100000000.f,horizontal=3.1415927410125732f,vertical=horizontal;
 uint selected=0;
 for(const auto &point:points) {
  if(point.bone>255 || !finitePoint(point.point))return false;
  Math::Vector3d local;if(!transformPoint(worldToWeapon,point.point,false,local))return false;
  if(local.z()<0)continue;
  const float square=(product(local.y(),local.y())+product(local.x(),local.x()))+product(local.z(),local.z());
  if(!std::isfinite(square))return false;
  float score=sqrtf(square);if(score>range)continue;
  // Original x87 FPATAN rounds to float before each comparison.
  const float angleX=fabsf(float(atan2(double(local.x()),double(local.z()))));
  if(local.x()>50 || local.x()< -50) {
   score+=1000;
   if(angleX>.5235987901687622f) {score+=1000;if(angleX>horizontal)continue;}
  }
  const float angleY=fabsf(float(atan2(double(local.y()),double(score))));
  if(local.y()>100 || local.y()< -100) {
   score+=1500;
   if(angleY>.5235987901687622f) {score+=1500;if(angleY>vertical)continue;}
  }
  if(score<=best) {selected=point.bone;best=score;horizontal=angleX;vertical=angleY;}
 }
 bone=selected;return true;
}
bool latchYawnWeaponHit(YawnControlState &state,const YawnWeaponHitPacket &packet) {
 if(packet.bone>255 || packet.weapon>255 || !std::isfinite(packet.hitClock))return false;
 state.pendingHit.flags|=packet.flags;state.pendingHit.bone=packet.bone;state.pendingHit.weapon=packet.weapon;
 state.damage.damageScale=packet.hitClock;return true;
}
} }
