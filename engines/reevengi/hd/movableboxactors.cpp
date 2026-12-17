/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "movableboxactors.h"
#include "engines/reevengi/hd/lisabody.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
float mul(float a,float b){volatile float v=a*b;return v;}
float add(float a,float b){volatile float v=a+b;return v;}
bool pointInQuad(const Math::Vector3d (&q)[4],const Math::Vector3d&p){
 const float x=p.x()-q[0].x(),z=p.z()-q[0].z();
 if(mul(q[1].x()-q[0].x(),z)>mul(q[1].z()-q[0].z(),x))return false;
 if(mul(q[3].z()-q[0].z(),x)>mul(q[3].x()-q[0].x(),z))return false;
 const float cx=p.x()-q[2].x(),cz=p.z()-q[2].z();
 if(mul(q[1].z()-q[2].z(),cx)>mul(q[1].x()-q[2].x(),cz))return false;
 return mul(q[3].x()-q[2].x(),cz)<=mul(q[3].z()-q[2].z(),cx);
}
bool quadsOverlap(const Math::Vector3d(&aq)[4],const Math::Vector3d(&bq)[4]){
 for(const auto&p:bq)if(pointInQuad(aq,p))return true;
 for(const auto&p:aq)if(pointInQuad(bq,p))return true;
 const float twiceX=add(aq[0].x(),aq[0].x()),twiceZ=add(aq[0].z(),aq[0].z());
 const Math::Vector3d last(mul(add(twiceX,twiceX),.25f),0,mul(add(twiceZ,twiceZ),.25f));
 return pointInQuad(bq,last);
}
bool contour(const MovableBoxActorGeometry&a,Math::Vector3d(&out)[4]){
 LisaGroundState actor;actor.bound=true;actor.position=a.position;actor.angles=a.angles;actor.trig=a.trig;
 LisaBodyNode node;
 for(uint i=0;i<4;++i){
  node.offset=a.box.center+Math::Vector3d(i<2?a.box.halfX:-a.box.halfX,0,(i==0||i==3)?a.box.halfZ:-a.box.halfZ);
  Common::String error;if(!sourceLisaCircleCenter(actor,node,false,Math::Vector3d(),out[i],error))return false;
 }
 return true;
}
bool floorBand(float y,int32 &out){
 const float value=add(mul(y,.019999999552965164f),.125f);
 if(!std::isfinite(value)||value<-2147483648.f||value>=2147483648.f)return false;out=int32(value);return true;
}
}
bool intersectOriginalMovableBoxes(const MovableBoxActorGeometry&a,const MovableBoxActorGeometry&b,bool&hit){
 Math::Vector3d aq[4],bq[4];if(!contour(a,aq)||!contour(b,bq))return false;
 int32 otherFloor=0,ownFloor=0;if(!floorBand(b.position.y(),otherFloor)||!floorBand(a.position.y(),ownFloor))return false;
 if(otherFloor!=ownFloor){hit=false;return true;}
 hit=quadsOverlap(aq,bq);return true;
}
bool queryOriginalPlayerBoxContact(const Math::Vector3d&previous,const Math::Vector3d&current,float radius,const MovableBoxActorGeometry&box,float axisYaw,PlayerBoxContact&out){
 if(!std::isfinite(radius)||!std::isfinite(axisYaw))return false;
 for(uint i=0;i<3;++i)if(!std::isfinite(previous.getData()[i])||!std::isfinite(current.getData()[i]))return false;
 Math::Vector3d bq[4];if(!contour(box,bq))return false;
 int32 ownFloor=0,boxFloor=0;if(!floorBand(current.y(),ownFloor)||!floorBand(box.position.y(),boxFloor))return false;
 PlayerBoxContact result;
 if(ownFloor!=boxFloor){out=result;return true;}
 const auto square=[&](const Math::Vector3d&p,Math::Vector3d(&q)[4]){
  const float positiveX=add(p.x(),radius),negativeX=add(-radius,p.x()),positiveZ=add(p.z(),radius),negativeZ=add(-radius,p.z());
  q[0]=Math::Vector3d(positiveX,p.y(),positiveZ);q[1]=Math::Vector3d(positiveX,p.y(),negativeZ);q[2]=Math::Vector3d(negativeX,p.y(),negativeZ);q[3]=Math::Vector3d(negativeX,p.y(),positiveZ);
 };
 Math::Vector3d cq[4];square(current,cq);
 if(!quadsOverlap(bq,cq)){
  auto local=box;local.position=Math::Vector3d();Math::Vector3d localQuad[4];if(!contour(local,localQuad))return false;
  const float x=localQuad[3].x()-current.x(),z=localQuad[3].z()-current.z();
  if(add(mul(z,z),mul(x,x))<=484){out=result;return true;}
  Math::Vector3d middle;for(uint i=0;i<3;++i)middle.getData()[i]=mul(add(current.getData()[i],previous.getData()[i]),.5f);
  square(middle,cq);if(!quadsOverlap(bq,cq)){out=result;return true;}
 }
 SourceBodyTrig t;Common::String error;if(!sourceEulerBodyTrig(box.angles,box.trig,t,error))return false;
 const float sx=t.xy[0],cx=t.xy[1],sy=t.xy[2],cy=t.xy[3],sz=t.z[0],cz=t.z[1];
 const float xx=add(mul(mul(sy,sx),sz),mul(cz,cy)),yx=add(mul(mul(cz,sx),sy),-mul(sz,cy)),zx=mul(sy,cx);
 const float xz=add(mul(mul(sz,sx),cy),-mul(cz,sy)),yz=add(mul(mul(cy,sx),cz),mul(sz,sy)),zz=mul(cy,cx);
 const auto&offset=box.box.center;
 //46E85F..89B adds each root coordinate to the Y contribution before
 // combining it with X+Z. Preserve the SSE grouping at contact boundaries.
 const float centerX=add(add(mul(offset.x(),xx),mul(offset.z(),zx)),add(mul(offset.y(),yx),box.position.x()));
 const float centerZ=add(add(mul(offset.x(),xz),mul(offset.z(),zz)),add(mul(yz,offset.y()),box.position.z()));
 const bool odd=originalMovableYawQuadrant(axisYaw)&1;
 const float halfX=odd?box.box.halfZ:box.box.halfX,halfZ=odd?box.box.halfX:box.box.halfZ;
 const float left=(centerX-halfX)-radius,right=add(add(centerX,halfX),radius),top=add(add(centerZ,halfZ),radius),bottom=(centerZ-halfZ)-radius;
 const float dr=fabsf(right-current.x()),dl=fabsf(left-current.x()),dt=fabsf(top-current.z()),db=fabsf(bottom-current.z());
 float x=current.x(),z=current.z();
 if(dt<=dr||dl<=dr||db<=dr){
  if(dl<=dt||db<=dt){if(dl<db){x=left;result.direction=3;}else{z=bottom;result.direction=4;}}
  else{z=top;result.direction=2;}
 }else{x=right;result.direction=1;}
 result.delta=Math::Vector3d(x-current.x(),0,z-current.z());out=result;return true;
}
bool separateOriginalMovableBoxes(const MovableBoxActorGeometry&a,float ayaw,const Math::Vector3d&previous,bool immovable,const MovableBoxActorGeometry&b,float byaw,MovableBoxSeparation&out){
 if(!std::isfinite(ayaw)||!std::isfinite(byaw))return false;
 for(float v:{previous.x(),previous.z(),a.position.x(),a.position.z(),b.position.x(),b.position.z()})if(!std::isfinite(v))return false;
 const auto offset=[](const MovableBoxActorGeometry&g,Math::Vector3d&p){LisaGroundState s;s.bound=true;s.angles=g.angles;s.trig=g.trig;LisaBodyNode n;n.offset=g.box.center;Common::String e;return sourceLisaCircleCenter(s,n,false,Math::Vector3d(),p,e);};
 Math::Vector3d ac,bc;if(!offset(a,ac)||!offset(b,bc))return false;
 const bool aswap=originalMovableYawQuadrant(ayaw)&1,bswap=originalMovableYawQuadrant(byaw)&1;
 const float ax=aswap?a.box.halfZ:a.box.halfX,az=aswap?a.box.halfX:a.box.halfZ,bx=bswap?b.box.halfZ:b.box.halfX,bz=bswap?b.box.halfX:b.box.halfZ;
 for(float v:{ax,az,bx,bz})if(!std::isfinite(v))return false;
 float x=a.position.x(),z=a.position.z(),otherX=b.position.x(),otherZ=b.position.z();
 const bool movedX=x!=previous.x(),movedZ=z!=previous.z();
 if(!immovable){
  if(movedX){
   const float center=add(otherX,bc.x());
   if(add(ac.x(),x)<=center)x=(((center-bx)-ax)-.1f)-ac.x();
   else x=add(add(center,bx),add(ax,.1f))-ac.x();
  }else if(movedZ){
   const float center=add(otherZ,bc.z());
   if(add(z,ac.z())<=center)z=(((center-bz)-az)-.1f)-ac.z();
   else z=add(add(center,bz),add(az,.1f))-ac.z();
  }
 }else{
  if(movedX){
   const float center=add(ac.x(),x);
   if(add(otherX,bc.x())<=center)otherX=(((center-ax)-bx)-.1f)-bc.x();
   else otherX=add(add(center,ax),add(bx,.1f))-bc.x();
  }else if(movedZ){
   const float correctionCenter=add(bc.z(),z);
   if(add(ac.z(),z)<=add(bc.z(),otherZ))otherZ=(((correctionCenter-az)-bz)-.1f)-bc.z();
   else otherZ=add(add(correctionCenter,az),add(bz,.1f))-bc.z();
  }
 }
 MovableBoxSeparation result;result.other=immovable;
 result.delta=immovable?Math::Vector3d(otherX-b.position.x(),0,otherZ-b.position.z()):Math::Vector3d(x-a.position.x(),0,z-a.position.z());
 result.returned=(fabsf(x-a.position.x())<.1f&&fabsf(z-a.position.z())<.1f)?0:1;
 out=result;return true;
}
bool queryOriginalMovableBoxActors(MovableBoxActorsHost&h,uint32&returned){
 MovableBoxActorReference *owner=nullptr;
 if(!h.currentBoxOwner(owner))return false;
 if(!owner){returned=0;return true;}
 uint32 flags=0;if(!h.boxActorQueryFlags(*owner,flags))return false;
 if(!(flags&8)){returned=0;return true;}
 if(!h.beginOtherBoxes(*owner))return false;
 uint32 result=0;MovableBoxActorReference *other=nullptr;
 while(true){
  if(!h.currentOtherBox(other))return false;if(!other)break;
  if(!h.currentBoxOwner(owner))return false;
  if(owner){
   if(!h.boxActorQueryFlags(*other,flags))return false;
   if((flags&1)&&other->actor!=owner->actor){
    if(!h.boxActorQueryFlags(*owner,flags))return false;
    if(flags&8){
     if(!h.boxActorQueryFlags(*other,flags))return false;
     if((flags&8)&&owner->geometry.box.halfZ!=0&&other->geometry.box.halfZ!=0){
      if((owner->shapeFlags&2)&&(other->shapeFlags&2)){
       bool hit=false;if(!h.otherBoxesIntersect(*owner,*other,hit))return false;result=hit?1:0;
      }
      if(result){returned=result;return true;}
     }
    }
   }
  }
  if(!h.nextOtherBox())return false;
 }
 returned=result;return true;
}
} }
