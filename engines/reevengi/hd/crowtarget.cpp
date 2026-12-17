/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/crowtarget.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool validPoint(const Math::Vector3d &v){return fabsf(v.x())<100000 && fabsf(v.y())<100000 && fabsf(v.z())<100000;}
static float product(float a,float b){volatile float result=a*b;return result;}
// ccdfc0,ccdf80,cce040,cce000,cce080,cce0c0, in581060 test order.
static const float areas[6][4][2]={
 {{15,260},{-114,33},{-320,-40},{-320,260}},
 {{180,230},{180,815},{-300,815},{-300,230}},
 {{72,-800},{72,-500},{550,-500},{550,-800}},
 {{-420,-800},{-315,-315},{130,-400},{130,-800}},
 {{-138,-286},{-138,-80},{55,-80},{55,-286}},
 {{-750,35},{-750,225},{-500,225},{-500,35}}
};
static bool inside(uint area,const Math::Vector3d &point){
 const auto &p=areas[area];const float z=point.z()-p[0][1],x=point.x()-p[0][0];
 if(product(p[1][0]-p[0][0],z)>product(p[1][1]-p[0][1],x) || product(p[3][1]-p[0][1],x)>product(p[3][0]-p[0][0],z))return false;
 const float dx=point.x()-p[2][0],dz=point.z()-p[2][1];
 return product(p[1][1]-p[2][1],dx)<=product(p[1][0]-p[2][0],dz) && product(p[3][0]-p[2][0],dz)<=product(p[3][1]-p[2][1],dx);
}
bool composeCrowTarget(const Math::Vector3d &route,const Math::Vector3d &feet,const Math::Vector3d &joint,const Math::Vector3d &offset,Math::Vector3d &target){
 if(!validPoint(route) || !validPoint(feet) || !validPoint(joint) || !validPoint(offset))return false;
 Math::Vector3d next;
 for(uint i=0;i<3;++i){volatile float relative=joint.getData()[i]-feet.getData()[i];volatile float routed=relative+route.getData()[i];next.getData()[i]=routed+offset.getData()[i];}
 if(!validPoint(next))return false;target=next;return true;
}
bool crowHeightNeedsFloor(uint room,const Math::Vector3d &point){
 return room==0x112 && validPoint(point) && !inside(0,point) && !inside(1,point) && !inside(2,point) && inside(3,point);
}
bool resolveCrowHeight(CrowHeightState &state,uint room,const Math::Vector3d &point,bool opened,float offset,float proposed,float floor,float &height){
 if(room>0xffff || !validPoint(point) || !(fabsf(offset)<100000 && fabsf(proposed)<100000) || (crowHeightNeedsFloor(room,point) && !(floor>=-10000 && floor<100000)))return false;
 auto next=state;float result=proposed;
 if(room==0x112){
  float base=100;
  if(inside(0,point))base=0;
  else if(inside(1,point))base=100;
  else if(inside(2,point))base=500;
  else if(inside(3,point)){base=proposed-(offset+50);const float support=floor+100;if(base<=support)base=support;}
  else if(inside(4,point))base=60;
  result=base+offset;
 }else if(room==0x117){
  if(opened)next.galleryLow=true;
  if(next.galleryLow && inside(5,point))result=offset+75;
 }
 if(!(fabsf(result)<100000))return false;state=next;height=result;return true;
}
bool resolveCrowFlightTarget(CrowHeightState &state,uint room,const Math::Vector3d &point,bool opened,const Math::Vector3d &route,const Math::Vector3d &feet,const Math::Vector3d &joint,const Math::Vector3d &offset,float floor,Math::Vector3d &target){
 auto next=state;Math::Vector3d result;
 if(!composeCrowTarget(route,feet,joint,offset,result) || !resolveCrowHeight(next,room,point,opened,offset.y(),result.y(),floor,result.y()))return false;
 state=next;target=result;return true;
}
} }
