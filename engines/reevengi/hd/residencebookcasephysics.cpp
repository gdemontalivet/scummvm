/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "residencebookcase.h"
#include "lisabodyqueries.h"
namespace Reevengi { namespace HD {
bool ResidenceBookcase::cacheOnlyMove681070(const Math::Vector3d&delta,Common::String&e){return move681070(delta,true,e);}
bool ResidenceBookcase::refreshCenters4741B0(Common::String&e){
 if(!ready()){e="Bookcase body cache has no current model/lifetime";return false;}
 const auto body=pairBody(_previous10B0).body;
 return sourceLisaGroundCenter(body,body.root,false,Math::Vector3d(),_center1140,e);
}
bool ResidenceBookcase::defer6811C0(const Math::Vector3d&delta,Common::String&e){
 if(!ready()){e="Bookcase deferred movement has no current lifetime";return false;}
 return accumulateLisaDisplacement6811C0(_displacement10D0,delta,e);
}
bool ResidenceBookcase::beginBodyFrame(Common::String&e){
 if(!ready()||_bodyFrameOpen){e="Bookcase root frame requires a current lifetime and closed preceding frame";return false;}
 //681410 query20 gates the root/controller/model block. In particular its
 //virtual90=68DEC0 runs BEFORE the outer68DE90 snapshot at68DE98.
 //A disabled query does not consume pending10D0 or dispatch a controller.
 if(_life.query&0x20){
  LisaRootFrameFields root;root.position=_controller.position;root.home10C0=_home;root.previous10B0=_previous10B0;root.displacement10D0=_displacement10D0;root.flags1440=_flags1440;
  if(!prepareLisaRootFields681410(root,*this,e))return false;
  _controller.position=root.position;_home=root.home10C0;_previous10B0=root.previous10B0;_displacement10D0=root.displacement10D0;_flags1440=root.flags1440;
 }
 _bodyFrameEntered=(_life.query&0x20)!=0;_controllerPrepared=_frameModelPublished=_bodyPredicateRead=false;_bodyFrameOpen=true;e.clear();return true;
}
bool ResidenceBookcase::prepareController(MovableControllerPreparation&out,Common::String&e){
 if(!_bodyFrameOpen||!_bodyFrameEntered||_controllerPrepared){e="Bookcase controller requires its current entered root frame exactly once";return false;}
 const auto p=prepareOriginalMovableController(_controller,_snapshot1480);
 _previous10B0=p.queryPreviousPosition;_controllerPrepared=true;out=p;e.clear();return true;
}
bool ResidenceBookcase::publishBodyFrameModel(Common::String&e){
 if(!_bodyFrameOpen||!_bodyFrameEntered||!_controllerPrepared||_frameModelPublished){e="Bookcase model publication requires the completed current controller boundary exactly once";return false;}
 //681410 virtual84=681BE0 publishes the model before returning to68DE90.
 //No authored bookcase motion channel exists, so there is no clock to tick.
 if(!publishWorld(e))return false;_frameModelPublished=true;e.clear();return true;
}
bool ResidenceBookcase::bodyFrameSceneRequired(bool&out,Common::String&e){
 if(!_bodyFrameOpen||!_bodyFrameEntered||!_frameModelPublished||_bodyPredicateRead){e="Bookcase98 predicate requires its current84 model and preceding actual body-pair pass";return false;}
 bool moved=false;if(!sourceLisaMoved681390(_controller.position,_previous10B0,_flags1440,moved,e))return false;
 _bodyPredicateRead=true;out=moved;e.clear();return true;
}
bool ResidenceBookcase::finishBodyFrame(Common::String&e){
 if(!_bodyFrameOpen||(_bodyFrameEntered&&(!_controllerPrepared||!_frameModelPublished||!_bodyPredicateRead))){e="Bookcase frame cannot save1480 before its controller/model/body boundaries";return false;}
 _snapshot1480=_controller.position;_bodyFrameOpen=_bodyFrameEntered=_controllerPrepared=_frameModelPublished=_bodyPredicateRead=false;e.clear();return true;
}
bool ResidenceBookcase::resolveScene(RoomCollisionScene&room,uint32&returned,Common::String&e){
 if(!ready()||!room.lineRegistries.bound){e="Bookcase scene query lacks its actual room/model owner";return false;}
 class Host:public MovableBoxSceneHost {
  ResidenceBookcase&_book;RoomCollisionScene&_room;Common::String&_error;
 public:
  Host(ResidenceBookcase&b,RoomCollisionScene&r,Common::String&e):_book(b),_room(r),_error(e){}
  bool boxYaw(float&yaw)override{yaw=_book.euler().y();return _book.ready();}
  bool boxSinCos(float yaw,float&sy,float&cy)override{SourceBodyTrig t;if(!sourceEulerBodyTrig(Math::Vector3d(0,0,yaw),kSourceModernPacked,t,_error))return false;sy=t.z[0];cy=t.z[1];return true;}
  bool boxSceneSegment(const CollisionExtendedQuery&p,const Math::Vector3d&a,const Math::Vector3d&b,bool&hit,Math::Vector3d&point,Math::Vector3d&normal)override{
   CollisionLineSceneNotification n;n.bound=true;n.ownerPresent=false;
   CollisionSceneSegmentResult result;result.normal=normal;
   if(!queryCollisionSceneSegment(_room.lineScene,p,n,sourceCollisionLineConfig(),a,b,nullptr,nullptr,result)){_error="Original bookcase4D4C20 room traversal refused";return false;}
   hit=result.classification!=0;point=result.point;normal=result.normal;return true;
  }
  bool moveBoxSceneActor(MovableBoxSceneState&s,const Math::Vector3d&d)override{
   if(!_book.move681070(d,false,_error))return false;s.position=_book.controller().position;return true;
  }
 }host(*this,room,e);
 auto body=sceneBody();return resolveOriginalMovableBoxScene(body,host,returned);
}
bool ResidenceBookcase::resolveBookPair(ResidenceBookcase&other,uint32&returned,Common::String&e){
 if(!ready()||!other.ready()){e="Bookcase pair lacks a current body/model/lifetime";return false;}
 class Host:public LisaPairHost {
  ResidenceBookcase&_own,&_other;Common::String&_error;
  ResidenceBookcase*find(uint32 key){return key==_own.life().handle.low?&_own:key==_other.life().handle.low?&_other:nullptr;}
 public:
  Host(ResidenceBookcase&a,ResidenceBookcase&b,Common::String&e):_own(a),_other(b),_error(e){}
  bool bone(uint32,uint16,bool&,Math::Vector3d&)override{return false;} //Both real root nodes use bone0.
  bool attached(uint32 low,uint32 high,LisaBodyAttached&o)override{
   if(low==0xffffffffU&&(high>>16)==0xffffU){o=LisaBodyAttached();return true;}
   _error="Bookcase pair reached an unbound attachment";return false;
  }
  bool moveOwn(LisaGroundState&body,const Math::Vector3d&d)override{if(body.actor!=_own.life().handle.low||!_own.move681070(d,false,_error))return false;body.position=_own.controller().position;return true;}
  bool defer(uint32 key,const Math::Vector3d&d)override{auto*b=find(key);return b&&b->defer6811C0(d,_error);}
  bool boxYaw(uint32 key,float&yaw)override{auto*b=find(key);if(!b)return false;yaw=b->euler().y();return true;}
  bool boxEuler(uint32 key,Math::Vector3d&v)override{auto*b=find(key);if(!b)return false;v=b->euler();return true;}
 }host(*this,other,e);
 auto body=pairBody(_previous10B0);return resolveOriginalBodyPair(body,other.pairBody(other._previous10B0),host,returned,e);
}
} }
