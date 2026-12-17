/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/routeactorbox.h"
#include "engines/reevengi/hd/crowroute.h"
#include "engines/reevengi/hd/sourceeuler-body-extension.h"
#include "engines/reevengi/hd/capsulepair.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float mul(float a,float b){volatile float value=a*b;return value;}
static bool finitePoint(const Math::Vector3d &p){return fabsf(p.x())<=100000 && fabsf(p.y())<=100000 && fabsf(p.z())<=100000;}
bool queryRouteActorBox(const RouteActorBox &box,const Math::Vector3d &from,
 const Math::Vector3d &to,bool &hit,Math::Vector3d &point){
 return queryRouteActorBody(box,from,to,1,hit,point);
}
bool queryRouteActorBody(const RouteActorBox &box,const Math::Vector3d &from,
 const Math::Vector3d &to,uint32 mode,bool &hit,Math::Vector3d &point){
 if(!finitePoint(from) || !finitePoint(to))return false;
 auto result=point;
 if(!(box.shapeFlags&2)){
  if(mode&2){
   if(!finitePoint(box.position)||!std::isfinite(box.extentY)||!std::isfinite(box.extentZ))return false;
   SourceContactCapsule body,line;body.start=body.end=box.position;body.end.y()+=box.extentY;body.radius=box.extentZ;
   line.start=from;line.end=to;bool found=false;
   if(!sourceCapsulePairContact(body,line,found))return false;
   if(found){point=box.position;hit=true;return true;}
  }
  result.x()=to.x();point=result;hit=false;return true;
 }
 if(!(mode&1)){hit=false;return true;}
 if(!finitePoint(box.position) || !finitePoint(box.offset) || !(fabsf(box.yaw)<=100000) ||
  !(fabsf(box.extentX)<=100000 && fabsf(box.extentY)<=100000 && fabsf(box.extentZ)<=100000))return false;
 const bool swap=!(box.yaw>2.356194496154785f || box.yaw< -2.356194496154785f ||
  (box.yaw<=.7853981852531433f && box.yaw>=-.7853981852531433f));
 const float x=swap ? box.extentZ:box.extentX,z=swap ? box.extentX:box.extentZ,y=box.extentY;
 SourceBodyTrig facing;Common::String error;
 if(!sourceEulerBodyTrig(Math::Vector3d(0,0,box.yaw),box.trig,facing,error))return false;
 const float sy=facing.z[0],cy=facing.z[1];
 const Math::Vector3d center((mul(box.offset.x(),cy)+mul(box.offset.z(),sy))+box.position.x(),
  box.offset.y()+box.position.y(),(mul(box.offset.z(),cy)-mul(box.offset.x(),sy))+box.position.z());
 // cb6a10: (pitch,yaw,roll)=(0,0,0),(pi,0,0),(0,0,0),
 // (0,pi,0),(0,0,0),(0,pi,0). Roll's c00920 result is0/1.
 const float pi=3.1415927410125732f;
 for(uint face=0;face<6;++face){
  Math::Vector3d local[4];
  if(face<2){local[0]=Math::Vector3d(-x,y,z);local[1]=Math::Vector3d(x,y,z);local[2]=Math::Vector3d(x,y,-z);local[3]=Math::Vector3d(-x,y,-z);}
  else if(face<4){local[0]=Math::Vector3d(-x,-y,z);local[1]=Math::Vector3d(x,-y,z);local[2]=Math::Vector3d(x,y,z);local[3]=Math::Vector3d(-x,y,z);}
  else{local[0]=Math::Vector3d(x,y,z);local[1]=Math::Vector3d(x,-y,z);local[2]=Math::Vector3d(x,-y,-z);local[3]=Math::Vector3d(x,y,-z);}
  const float pitch=face==1 ? pi:0,heading=(face==3 || face==5) ? pi:0;
  SourceBodyTrig orientation;if(!sourceEulerBodyTrig(Math::Vector3d(pitch,heading,0),box.trig,orientation,error))return false;
  const float sp=orientation.xy[0],cp=orientation.xy[1],sh=orientation.xy[2],ch=orientation.xy[3];
  // Preserve original470230 scalar SSE coefficient and accumulation order.
  const float xx=mul(mul(sh,sp),0.f)+mul(1.f,ch),xy=mul(mul(1.f,sp),sh)-mul(0.f,ch),xz=mul(sh,cp);
  const float zx=mul(mul(0.f,sp),ch)-mul(1.f,sh),zy=mul(mul(ch,sp),1.f)+mul(0.f,sh),zz=mul(ch,cp);
  Math::Vector3d world[4];
  for(uint i=0;i<4;++i){const auto &v=local[i];world[i]=Math::Vector3d(
   (mul(v.y(),xy)+mul(v.x(),xx))+(mul(v.z(),xz)+center.x()),
   ((mul(mul(v.y(),1.f),cp)+mul(mul(v.x(),0.f),cp))-mul(sp,v.z()))+center.y(),
   (mul(v.y(),zy)+mul(v.x(),zx))+(mul(v.z(),zz)+center.z()));if(!finitePoint(world[i]))return false;}
  bool found=false;
  if(!intersectCrowRouteTriangle(world[0],world[1],world[2],from,to,found,result))return false;
  if(found){point=result;hit=true;return true;}
  if(!intersectCrowRouteTriangle(world[2],world[3],world[0],from,to,found,result))return false;
  if(found){point=result;hit=true;return true;}
 }
 result.x()=to.x();point=result;hit=false;return true;
}
} }
