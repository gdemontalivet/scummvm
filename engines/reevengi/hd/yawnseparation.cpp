/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawnseparation.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float product(float a,float b){volatile float v=a*b;return v;}
static bool pointOK(const Math::Vector3d &p){return fabsf(p.x())<1e9f && fabsf(p.y())<1e9f && fabsf(p.z())<1e9f;}
static float linear(float x,float y,float z,float w,const Math::Vector3d &p){return ((product(x,p.x())+product(y,p.y()))+product(z,p.z()))+w;}
bool resolveYawnPlayerCircles(const Common::Array<YawnContactCircle> &circles,YawnSeparationHost &host){
 if(circles.size()>98)return false;
 for(const auto &c:circles)if(!pointOK(c.position) || !(c.radius>0 && c.radius<1e9f))return false;
 if(!host.playerPresent())return true;
 for(const auto &circle:circles){
  const auto root=host.playerPoint(),pending=host.playerPendingDisplacement();const float radius=host.playerRadius();
  if(!pointOK(root) || !pointOK(pending) || !(radius>=0 && radius<100000))return false;
  float x=(pending.x()+root.x())-circle.position.x(),z=(pending.z()+root.z())-circle.position.z();
  const float distance=sqrtf(product(z,z)+product(x,x)),total=radius+circle.radius;
  if(total<=distance)continue;
  if(distance>=1.1920928955078125e-7f){const float inverse=1.f/distance;x=product(x,inverse);z=product(z,inverse);}
  const float push=MIN(total-distance,radius);
  const Math::Vector3d displacement(product(push,x),0,product(push,z));
  if(host.bodyOwnedByPlayer()){if(!host.shiftPlayerImmediately(displacement))return false;}
  else if(!host.shiftPlayer(displacement))return false;
 }
 return true;
}
bool advanceYawnPlayerSeparation(YawnControlState &s,float units,YawnSeparationHost &host){
 if(!host.playerPresent() || (s.damage.flags&0x140))return true;
 const uint action=host.playerAction();if(action==9 || action==10 || (s.damage.flags&0x200))return true;
 if(!(units>=0 && units<=3 && fabsf(s.scriptBarrier)<1e9f))return false;
 const auto player=host.playerPoint();if(!pointOK(player))return false;
 const float epsilon=8.742277657347586e-08f,sine=.0007962742820382118f,cosine=.9999997019767761f;
 if(s.damage.setting==1){
  if(s.routeIndex){
   const auto head=host.bonePoint(0);if(!pointOK(head))return false;
   const float hz=MAX(head.z(),-600.f),tx=head.x()-product(hz,epsilon),tz=product(head.x(),epsilon)-product(hz,-1.f);
   const float inverse=1.f/linear(0,-0.f,-0.f,1,player);
   const float localX=product(linear(-1,-0.f,epsilon,tx,player),inverse);
   const float localZ=product(linear(-epsilon,-0.f,-1,tz,player),inverse);
   if(localZ<50){
    const Math::Vector3d shift((head.x()-(localX+4.371138857095502e-06f))-player.x(),0,((product(localX,epsilon)-50)+hz)-player.z());
    if(!pointOK(shift) || !host.shiftPlayer(shift))return false;
   }
  }
  if(s.routeIndex<3)s.scriptBarrier=0;
  else{
   s.scriptBarrier=product(units,10)+MAX(s.scriptBarrier,50.f);if(s.scriptBarrier>320)s.scriptBarrier=320;
   const float cx=product(s.scriptBarrier,cosine)-587,cz=product(s.scriptBarrier,sine)-771;
   const float tx=product(cz,cosine)-product(cx,sine),tz=product(cx,-cosine)-product(cz,sine);
   const float inverse=1.f/linear(-0.f,-0.f,-0.f,1,player);
   const float localX=product(linear(sine,-0.f,-cosine,tx,player),inverse);
   const float localZ=product(linear(cosine,-0.f,sine,tz,player),inverse);
   if(localZ<0){
    const Math::Vector3d shift((product(localX,sine)+cx)-player.x(),0,(cz-product(localX,cosine))-player.z());
    if(!pointOK(shift) || !host.shiftPlayer(shift))return false;
   }
  }
 }
 Common::Array<YawnContactCircle> circles;
 const float foot=host.playerFootOffset(),floor=foot+player.y();if(!(fabsf(foot)<1e9f && fabsf(floor)<1e9f))return false;
 for(uint id=(s.damage.flags&8) ? 23:16;id<49;++id){
  Math::Vector3d point,parent;bool present=false;if(!host.bodyPair(id,point,parent,present))return false;if(!present)break;
  if(!pointOK(point) || !pointOK(parent))return false;
  const Math::Vector3d midpoint(product(point.x()+parent.x(),.5f),product(parent.y()+point.y(),.5f),product(parent.z()+point.z(),.5f));
  const float middleWeight=MIN(1-product(fabsf(midpoint.y()-player.y()),.006666666828095913f),1.f);
  if(middleWeight>0){YawnContactCircle c;c.position=Math::Vector3d(midpoint.x(),floor,midpoint.z());c.radius=product(middleWeight,s.damage.setting==1 ? 150.f:50.f);circles.push_back(c);}
  const float jointWeight=s.damage.setting==1 ? 1.f:MIN(1-product(fabsf(point.y()-player.y()),.006666666828095913f),1.f);
  if(s.damage.setting==1 || jointWeight>0){YawnContactCircle c;c.position=Math::Vector3d(point.x(),floor,point.z());c.radius=product(jointWeight,50);circles.push_back(c);}
 }
 // Source's98-entry scratch array falls back to slot0 for an underflowed
 // tail index. Only the positive prefix before its sentinel is observable by
 // the circle resolver; stale scratch values beyond that prefix are omitted.
 const uint count=circles.size();if(count){
  circles[count>=6 ? count-6:0].radius=product(circles[count>=6 ? count-6:0].radius,.5f);
  circles[count>=5 ? count-5:0].radius=product(circles[count>=5 ? count-5:0].radius,.30000001192092896f);
 }
 circles.resize(count>=4 ? count-4:0);
 return host.separate(circles);
}
} }
