/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisabody.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
float mul(float a,float b){volatile float v=a*b;return v;}
float add(float a,float b){volatile float v=a+b;return v;}
bool finite(const Math::Vector3d&p){return std::isfinite(p.x())&&std::isfinite(p.y())&&std::isfinite(p.z());}
bool fail(Common::String&e,const char*m){e=m;return false;}
bool valid(const LisaGroundState&s){return s.bound&&finite(s.position)&&finite(s.angles)&&std::isfinite(s.floorReach);}
struct BodyMatrix {float xx,xy,xz,yx,yy,yz,zx,zy,zz;};
bool matrix(const LisaGroundState&s,BodyMatrix&m,SourceBodyTrig&t,Common::String&e){
 if(!sourceEulerBodyTrig(s.angles,s.trig,t,e))return false;
 const float sx=t.xy[0],cx=t.xy[1],sy=t.xy[2],cy=t.xy[3],sz=t.z[0],cz=t.z[1];
 m.xx=add(mul(mul(sy,sx),sz),mul(cz,cy));m.xy=mul(sz,cx);m.xz=add(mul(mul(sz,sx),cy),-mul(cz,sy));
 m.yx=add(mul(mul(cz,sx),sy),-mul(sz,cy));m.yy=mul(cz,cx);m.yz=add(mul(mul(cy,sx),cz),mul(sz,sy));
 m.zx=mul(sy,cx);m.zy=-sx;m.zz=mul(cy,cx);return true;
}
class Sweep:public BeeBodyOwner {
 LisaGroundHost &_h;
public:
 explicit Sweep(LisaGroundHost &h):_h(h){}
 bool actors(uint,uint,uint32,Common::Array<BeeBodyActor>&)override{return false;}
 bool actorPair(BeeBodyState &,const BeeBodyActor &,uint32 &)override{return false;}
 bool center(const BeeBodyState &,Math::Vector3d &)override{return false;}
 bool segment(const CollisionExtendedQuery&p,const Math::Vector3d&a,const Math::Vector3d&b,bool&hit,Math::Vector3d&point,Math::Vector3d&normal)override{return _h.segment(p,a,b,hit,point,normal);}
 bool sphere(const CollisionExtendedQuery&p,const Math::Vector3d&a,const Math::Vector3d&b,float r,Math::Vector3d&out)override{return _h.sphere(p,a,b,r,out);}
 bool height(const BeeBodyState &,float,const Math::Vector3d &,bool &,float &,Math::Vector3d &)override{return false;}
 bool attached(const BeeBodyState &,bool &,uint32 &)override{return false;}
 bool separateOther(BeeBodyState &,uint32,const Math::Vector3d &)override{return false;}
 bool move(BeeBodyState &,const Math::Vector3d &)override{return false;}
};
bool groundNode(LisaGroundState &s,const LisaBodyNode &n,LisaGroundHost &h,float &square,Common::String&e){
 bool mapped=false;Math::Vector3d bone,center;
 if(n.bone && !h.bone(n.bone,mapped,bone))return fail(e,"Lisa ground node has no actual current bone owner");
 if(!sourceLisaGroundCenter(s,n,mapped,bone,center,e))return false;
 s.direction=Math::Vector3d();auto resolved=center;
 BeeBodyState sweep;sweep.actorPosition=s.position;sweep.previousActorPosition=s.position;sweep.storedCenter=n.storedCenter;sweep.radius=n.radius;sweep.lower=n.lower;sweep.height=n.height;sweep.flags=n.flags;sweep.profile=s.profile;Sweep bridge(h);
 if(!sweepBeeBody(sweep,bridge,n.storedCenter,resolved))return fail(e,"Lisa4726B0 line/sphere/line owner refused");
 Math::Vector3d delta=resolved-center;const auto requested=delta+s.position;
 if(!(n.flags&4)){
  Math::Vector3d from=requested,to=requested;from.y()=add(from.y(),50);to.y()=add(to.y(),-s.floorReach);
  auto profile=s.profile;profile.filter.triangleMask|=0x8000;profile.filter.bucketMask=1;profile.c8=true;
  LisaGroundHit hit;if(!h.floor(profile,from,to,hit))return fail(e,"Lisa direct floor query owner refused");
  s.floorClass=hit.classification;
  if(hit.classification){if(!finite(hit.point)||!finite(hit.normal))return fail(e,"Lisa floor publication is not finite");
   const float y=hit.point.y()-s.position.y();if(!(n.flags&0x40)||fabsf(y)<100)delta.y()=y;
   s.normal=hit.normal;s.category=hit.category;
  }
 }
 s.resolvedDelta=Math::Vector3d(delta.x(),0,delta.z());square=add(mul(delta.z(),delta.z()),mul(delta.x(),delta.x()));
 if(square>1.1920928955078125e-7f){float x=delta.x(),z=delta.z();const float length=sqrtf(square);if(length>=1.1920928955078125e-7f){const float reciprocal=1.f/length;x=mul(x,reciprocal);z=mul(z,reciprocal);}s.direction=Math::Vector3d(x,0,z);}
 if(!h.move(s,delta))return fail(e,"Lisa681070 current-model/actor movement owner refused");
 LisaBodyAttached other;if(!h.attached(s.attachedLow,s.attachedHigh,other))return fail(e,"Lisa attached identity lookup is unbound");
 if(other.present && other.identity!=s.actor){
  if(!(other.flags&4)){
   const float oldY=other.position.y();auto from=other.position,to=other.position;from.y()=add(oldY,50);to.y()=add(oldY,-s.floorReach);
   auto profile=s.profile;profile.filter.triangleMask|=0x8000;profile.filter.bucketMask=1;profile.c8=true;LisaGroundHit hit;
   if(!h.floor(profile,from,to,hit))return fail(e,"Lisa attached floor query owner refused");
   const float height=hit.classification?hit.point.y():-10000.f;if(fabsf(height-oldY)<100)delta.y()=height-oldY;
  }
  if(!h.defer(other.identity,delta))return fail(e,"Lisa other-actor queued movement owner refused");
 }
 return true;
}
} //namespace
CollisionExtendedQuery sourceLisaInitializedBodyProfile(){CollisionExtendedQuery p;p.filter.options=15;p.filter.groupMask=p.filter.bucketMask=1;p.filter.triangleMask=0x200;p.c8=p.c9=true;return p;}
bool initializeLisaGroundState(LisaGroundState &out,uint32 actor,uint32 query,const Math::Vector3d &p,const Math::Vector3d &angles,SourcePackedTrigBackend backend,LisaGroundHost &host,Common::String &e){
 LisaGroundState s;s.bound=true;s.actor=actor;s.queryFlags=query;s.position=p;s.angles=angles;s.trig=backend;s.profile=sourceLisaInitializedBodyProfile();s.root.offset=Math::Vector3d(0,-100,30);
 bool present=false;Math::Vector3d bone;if(!host.bone(1,present,bone))return fail(e,"Lisa initialized body has no current model map owner");
 if(!sourceLisaGroundCenter(s,s.root,present,bone,s.root.storedCenter,e))return false;out=s;return true;
}
bool moveLisaBodyCachedWorld(LisaBodyMoveState &state,const Math::Vector3d &delta,bool cacheOnly){
 if(!finite(delta))return false;const float square=add(add(mul(delta.x(),delta.x()),mul(delta.y(),delta.y())),mul(delta.z(),delta.z()));
 if(!(square>1.1920928955078125e-7f))return true;if(!finite(state.position))return false;auto s=state;
 for(auto &b:s.currentBonePoints){Math::Vector3d p(add(b.x(),delta.x()),add(b.y(),delta.y()),add(b.z(),delta.z()));if(!finite(p))return false;b=Math::Vector4d(p.x(),p.y(),p.z(),1);}
 if(!cacheOnly)s.position=Math::Vector3d(add(delta.x(),s.position.x()),add(delta.y(),s.position.y()),add(delta.z(),s.position.z()));
 if(!finite(s.position))return false;s.home10C0=s.position;s.flags1440|=0x40;state=s;return true;
}
bool refreshLisaBodyDimensions(YawnBodyDimensions &state,float radius,float lower,int32 count){
 if(!std::isfinite(radius)||!std::isfinite(lower)||count==(-2147483647-1))return false;auto s=state;
 if(count<0){s.radius=s.offset=10;s.targetRadius=radius;s.targetOffset=lower;s.updates=-count;}
 else{if(!count){s.radius=radius;s.offset=lower;}s.targetRadius=radius;s.targetOffset=lower;s.updates=count;}state=s;return true;
}
bool sourceLisaGroundCenter(const LisaGroundState&s,const LisaBodyNode&n,bool mapped,const Math::Vector3d&bone,Math::Vector3d&out,Common::String&e){
 if(!valid(s)||!finite(n.offset)||!std::isfinite(n.radius)||(mapped&&!finite(bone)))return fail(e,"Invalid Lisa body-center fields");
 if(n.flags&0x20)return fail(e,"Lisa flag20 center requires distinct root-matrix Euler extraction");BodyMatrix m;SourceBodyTrig t;if(!matrix(s,m,t,e))return false;
 const bool use=mapped&&n.bone;const auto origin=use?bone:s.position;const float x=n.offset.x(),y=use?n.offset.y():add(n.offset.y(),n.radius),z=n.offset.z();
 Math::Vector3d p(add(add(add(mul(x,m.xx),mul(y,m.yx)),mul(z,m.zx)),origin.x()),add(add(add(mul(x,m.xy),mul(y,m.yy)),mul(z,m.zy)),origin.y()),add(add(add(mul(y,m.yz),mul(x,m.xz)),mul(z,m.zz)),origin.z()));
 if(use&&!(n.flags&0x10))p.y()=add(s.position.y(),n.radius);if(!finite(p))return fail(e,"Lisa body center overflow");out=p;e.clear();return true;
}
bool cacheLisaBodyCenters4741B0(LisaGroundState&state,LisaGroundHost&host,const SourceEulerMatrix*rootWorld,Common::String&e){
 if(!valid(state)||!state.actorPresent)return fail(e,"Body-center refresh lacks its actual actor owner");auto next=state;
 const auto update=[&](LisaBodyNode&node){
  auto actor=state;auto shape=node;
  if(node.flags&0x20){if(!rootWorld)return fail(e,"Body flag20 virtual50(0) WORLD owner is unbound");if(!sourceMatrixEuler6C41F0(*rootWorld,actor.angles,e))return false;shape.flags&=~uint16(0x20);}
  bool mapped=false;Math::Vector3d point;if(node.bone&&!host.bone(byte(node.bone),mapped,point))return fail(e,"Body-center physical bone owner refused");
  return sourceLisaGroundCenter(actor,shape,mapped,point,node.storedCenter,e);
 };
 if(!update(next.root))return false;for(auto&node:next.auxiliary)if(!update(node))return false;
 state=next;e.clear();return true;
}
bool sourceLisaCircleCenter(const LisaGroundState&s,const LisaBodyNode&n,bool mapped,const Math::Vector3d&bone,Math::Vector3d&out,Common::String&e){
 if(!valid(s)||!finite(n.offset)||(mapped&&!finite(bone)))return fail(e,"Invalid Lisa circular body-center fields");BodyMatrix m;SourceBodyTrig t;if(!matrix(s,m,t,e))return false;
 const auto origin=mapped&&n.bone?bone:s.position;const float x=n.offset.x(),y=n.offset.y(),z=n.offset.z(),sx=t.xy[0];
 //46F370 precombines cz*cx,sz*cx,sy*cx,cy*cx before multiplying
 //the local offsets. The decompiler's reassociated products lose one ulp.
 Math::Vector3d p(add(add(add(mul(y,m.yx),mul(x,m.xx)),mul(z,m.zx)),origin.x()),add(add(mul(y,m.yy),mul(x,m.xy))-mul(z,sx),origin.y()),add(add(add(mul(y,m.yz),mul(x,m.xz)),mul(z,m.zz)),origin.z()));
 if(!finite(p))return fail(e,"Lisa circular body center overflow");out=p;e.clear();return true;
}
bool resolveLisaGroundContact(LisaGroundState &state,LisaGroundHost &h,uint32 &returned,Common::String&e){
 if(!valid(state))return fail(e,"Lisa ground state is not bound/finite");if(!state.actorPresent||!(state.queryFlags&4)){returned=0;e.clear();return true;}
 if(state.root.flags&2)return fail(e,"Box-body471C20 branch is outside authored Lisa root profile");auto s=state;uint32 result=0;float square;
 for(const auto &n:s.auxiliary){if(!groundNode(s,n,h,square,e))return false;if(square!=0)result=1;}
 if(!groundNode(s,s.root,h,square,e))return false;if(square!=0)result=1;SourceBodyTrig facing;if(!sourceEulerBodyTrig(Math::Vector3d(0,0,s.angles.y()),s.trig,facing,e))return false;
 s.facingNormal=add(mul(facing.z[1],s.normal.z()),mul(facing.z[0],s.normal.x()));state=s;returned=result;e.clear();return true;
}
bool resolveLisaBodySkipOwner(LisaGroundState &s,LisaGroundHost &h,Common::String&e){if(s.flags1684&0x100){s.flags1684&=~0x100U;e.clear();return true;}uint32 ignored;if(!resolveLisaGroundContact(s,h,ignored,e))return false;s.flags1684&=~0x100U;return true;}
} }
