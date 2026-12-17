/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "movableboxscene.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
float mul(float a,float b){volatile float v=a*b;return v;}
float add(float a,float b){volatile float v=a+b;return v;}
float correction(float old,float value){
 if(value<0){if(old>value)return value;}
 else if(value>0){if(value>old)return value;}
 return old;
}
}
bool queryOriginalMovableBoxSegment(MovableBoxSceneState&s,const Math::Vector3d&localFrom,const Math::Vector3d&localTo,MovableBoxSceneHost&h,uint32&returned){
 if(!s.bound||!s.actorPresent)return false;
 const auto a=s.box.center+localFrom,b=s.box.center+localTo;float yaw=0,sy=0,cy=0;
 if(!h.boxYaw(yaw)||!h.boxSinCos(yaw,sy,cy))return false;
 const float y=add(s.position.y(),30);
 const Math::Vector3d from(add(add(mul(a.x(),cy),mul(a.z(),sy)),s.position.x()),y,add(add(mul(a.z(),cy),mul(-sy,a.x())),s.position.z()));
 const Math::Vector3d to(add(add(mul(b.z(),sy),mul(cy,b.x())),s.position.x()),y,add(add(mul(-sy,b.x()),mul(cy,b.z())),s.position.z()));
 bool hit=false;Math::Vector3d point,normal;
 if(!h.boxSceneSegment(s.profile,from,to,hit,point,normal))return false;
 if(hit){
  const float x=add(point.x()-to.x(),mul(normal.x(),.10000000149011612f));
  const float z=add(point.z()-to.z(),mul(normal.z(),.10000000149011612f));
  s.resolvedDelta.x()=correction(s.resolvedDelta.x(),x);s.resolvedDelta.z()=correction(s.resolvedDelta.z(),z);
 }
 returned=hit?1:0;return true;
}
bool resolveOriginalMovableBoxScene(MovableBoxSceneState&s,MovableBoxSceneHost&h,uint32&returned){
 if(!s.bound)return false;
 if(!s.actorPresent||!(s.queryFlags&4)){returned=0;return true;}
 if(!(s.shapeFlags&2))return false;
 s.resolvedDelta=Math::Vector3d();s.resolvedW=0;
 uint32 result=0;
 for(uint side=0;side<4;++side)for(uint sample=0;sample<3;++sample){
  const float scale=sample==0?.8999999761581421f:sample==1?0:-.8999999761581421f;
  Math::Vector3d from,to;
  if(side<2){from.z()=to.z()=mul(s.box.halfZ,scale);to.x()=side? -s.box.halfX:s.box.halfX;}
  else{from.x()=to.x()=mul(s.box.halfX,scale);to.z()=side==2?s.box.halfZ:-s.box.halfZ;}
  uint32 ray=0;if(!queryOriginalMovableBoxSegment(s,from,to,h,ray))return false;result|=ray;
 }
 if(!h.moveBoxSceneActor(s,s.resolvedDelta))return false;
 returned=result;return true;
}
} }
