/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "residencebookcase.h"
#include "nativeenemybody.h"
#include "movablepushpostsource.h"
#include "lisabodyqueries.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::residenceBookcaseEnemyContacts(ResidenceBookcase&book,uint32 direction,bool&clear){
 if(!book.ready()||!_roomCollision||!_roomCollision->lineRegistries.bound||!validateNativeEnemyBodies())return false;
 class Host:public MovableActorContactHost {
  ProbeEngine&e;ResidenceBookcase&book;CollisionExtendedQuery profile;
  Common::Array<CabinNativeLifeBinding> actors;uint at=0;
 public:
  bool ok=true,closed=false;
  Host(ProbeEngine&engine,ResidenceBookcase&b):e(engine),book(b){}
  void beginFilter()override{profile=sourceLisaInitializedBodyProfile();profile.filter.triangleMask=0x800;}
  float actorYaw()override{return book.euler().y();}
  void originalSinCos(float yaw,float&sy,float&cy)override{
   sy=0;cy=1;SourceBodyTrig t;if(!sourceEulerBodyTrig(Math::Vector3d(0,0,yaw),kSourceModernPacked,t,e._status)){ok=false;return;}sy=t.z[0];cy=t.z[1];
  }
  void beginCategory4()override{at=0;if(!e._nativeActorLives.enumerate4EB650(4,4,0xffffffffU,0,true,actors,e._status))ok=false;}
  bool currentCandidate(MovableContactCandidate&out)override{
   if(!ok||at>=actors.size())return false;NativeEnemyBodyView v;
   if(!e.nativeEnemyBody(actors[at],v)){ok=false;return false;}
   out.actor=actors[at].owner;out.health=v.health;out.position=v.shape.position;out.halfZ=v.shape.extentZ;return true;
  }
  uint32 candidateQueryFlags(void*owner)override{
   if(at>=actors.size()||actors[at].owner!=owner){ok=false;return 0;}
   NativeEnemyBodyView v;if(!e.nativeEnemyBody(actors[at],v)){ok=false;return 0;}return v.queryFF4;
  }
  uint32 floor499740(const Math::Vector3d&p)override{int32 band=0;if(!sourceLisaHeightBand(p,band))ok=false;return uint32(band);}
  void nextCategory4()override{++at;}
  bool bodySegment4712e0(const Math::Vector3d&a,const Math::Vector3d&b,uint32 mode)override{
   bool hit=false;Math::Vector3d point;if(!e.queryNativeEnemySegment(a,b,mode,hit,point))ok=false;return hit;
  }
  bool sceneSegment4d4e60(const Math::Vector3d&a,const Math::Vector3d&b)override{
   //4D4E60 is a boolean792220 wrapper: it does not call791E20 or publish
   //material/normal metadata as4D4C20 does. Keep that distinction here.
   const auto d=b-a;volatile float yy=d.y()*d.y(),xx=d.x()*d.x(),zz=d.z()*d.z();
   if((yy+xx)+zz<1.1920928955078125e-7f)return false;
   const auto config=sourceCollisionLineConfig();CollisionPreparedLine line;
   if(!prepareCollisionLine(a,b,false,false,config,line)){ok=false;return false;}
   auto query=profile;query.shape=&line;CollisionLineSceneResult result;uint32 returned=0;
   if(!queryCollisionLineScene(e._roomCollision->lineScene,query,config.padding,nullptr,result,returned)){ok=false;return false;}return returned!=0;
  }
  void endFilter46a520()override{closed=true;}
 }host(*this,book);
 const bool result=originalMovableActorContacts(book.controller(),book.box(),direction,host);
 if(!host.ok||!host.closed)return false;clear=result;return true;
}
} }
