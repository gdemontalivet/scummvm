/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "residence406.h"
namespace Reevengi { namespace HD {
namespace {
struct D {
 Residence406Host &host;uint32 event;
 D(Residence406Host &h,uint32 e=0):host(h),event(e){}
 bool send(Residence406Call r,Residence406Reply &o){r.event=event;return host.call(r,o);}
 bool send(Residence406Call r){Residence406Reply o;return send(r,o);}
 bool op(Residence406Operation op,uint32 a=0,uint32 b=0,uint32 c=0,Residence406Actor actor=nullptr){Residence406Call r(op);r.a=a;r.b=b;r.c=c;r.actor=actor;return send(r);}
 bool read(Residence406Operation op,uint32 &value,uint32 a=0,uint32 b=0){Residence406Call r(op);r.a=a;r.b=b;Residence406Reply o;if(!send(r,o))return false;value=o.a;return true;}
 bool actor(Residence406Operation op,Residence406Actor &actor,uint32 a=0){Residence406Call r(op);r.a=a;Residence406Reply o;if(!send(r,o))return false;actor=o.actor;return true;}
 bool shelf(uint32 slot,const Math::Vector3d &p,bool locked,bool clear){
  Residence406Call r(kBookCreate);r.a=0x3a+slot;r.b=0x13;r.p=p;Residence406Reply o;
  if(!send(r,o))return false;const auto actor=o.actor;if(!actor)return true;
  return op(kBookActorCreate,0,0,0,actor)&&op(kBookEuler,0,0,0,actor)&&op(kBookQueryOr,0x200,0,0,actor)&&
   op(kBookBind,slot,0,0,actor)&&op(kBookFinalize,0,0,0,actor)&&
   (!clear||op(kBookQueryAnd,0xfffffffb,0,0,actor))&&(!locked||op(kBookLock,1,0,0,actor));
 }
 bool door(bool enable){Residence406Actor owner=nullptr;return actor(kBookDoorOwner,owner)&&(!owner||op(kBookDoorEnabled,1,enable,0,owner));}
 bool restore(){uint32 word=0;if(!read(kBookWordRead,word,0x668))return false;
  if((word&2)&&!op(kBookGlobalBit,0x2c,17,0))return false;
  if((word&4)&&(!op(kBookPresentation,0,1)||!op(kBookGlobalBit,0x30,1,0)))return false;
  return !(word&8)||op(kBookPresentation,1,1);
 }
};
bool task(D &d,Residence406Task &s){
 if(s.event==101){
  uint32 moved=0;if(!d.read(kBookFlagRead,moved,1,156))return false;if(moved)return true;
  if(!d.read(kBookFlagRead,moved,1,136))return false;if(moved)return true;
  Residence406Actor item=nullptr;return d.actor(kBookBoundItem,item,1)&&(!item||d.op(kBookContactUpdate,0,0,0,item));
 }
 if(s.event==105||s.event==106)return d.op(kBookAevEnabled,1,0)&&d.op(kBookAevEnabled,4,1)&&d.op(kBookMapUpdate)&&d.op(kBookFlagSet,1,s.event==105?156:136);
 if(s.event!=104)return false;
 if(!s.phase){
  if(!d.restore()||!d.op(kBookGlobalBit,0x30,0,1)||!d.op(kBookGlobalBit,0x30,3,1)||!d.op(kBookWordWrite,0x668,0)||!d.op(kBookMessage,0,0))return false;
  s.phase=1;s.messageWait=true;return true;
 }
 if(s.phase!=1)return true;
 uint32 answer=0;if(!d.read(kBookChoice,answer))return false;
 if(!answer&&(!d.door(true)||!d.op(kBookScenario,1)))return false;
 if(!d.op(kBookAevEnabled,4,1)||!d.restore()||!d.op(kBookGlobalBit,0x30,0,0)||!d.op(kBookGlobalBit,0x30,3,0)||!d.op(kBookWordWrite,0x668,0)||!d.op(kBookRemove))return false;
 s.removed=true;return true;
}
}
bool initializeResidence406Room(Residence406Room &s,Residence406Host *host){
 if(!host||s.initialized||s.refused)return false;D d(*host);uint32 first=0,second=0;
 bool ok=d.read(kBookFlagRead,first,1,156);if(ok&&!first)ok=d.read(kBookFlagRead,second,1,136);
 if(ok){
  const bool moved=first||second;
  const Math::Vector3d a=moved?Math::Vector3d(95.44400024414062f,0,-335.3340148925781f):Math::Vector3d(89.83300018310547f,0,-244.531005859375f);
  const Math::Vector3d b=first?Math::Vector3d(322.8990173339844f,0,-243.97000122070312f):second?Math::Vector3d(109.2979965209961f,0,-243.97000122070312f):Math::Vector3d(240.8090057373047f,0,-243.97000122070312f);
  ok=d.shelf(0,a,moved,false)&&d.shelf(1,b,moved,moved)&&d.door(false);
  if(ok&&!moved)ok=d.op(kBookAevEnabled,4,0)&&d.op(kBookCollisionBridge,1,0x20)&&d.op(kBookRegisterBridge,1,105)&&d.op(kBookRegisterBridge,3,106);
 }
 if(ok)ok=d.op(kBookRegister,2,104)&&d.op(kBookIdentity,575,1)&&d.op(kBookCollisionBind,2,2)&&d.op(kBookQueue,15,101);
 if(ok){Residence406Call r(kBookPickup);r.a=0xd3;r.b=1;r.c=484;r.d=9;
  r.p=Math::Vector3d(21.80000114440918f,88.5f,15.699999809265137f);Residence406Reply o;
  ok=d.send(r,o)&&(!o.actor||d.op(kBookBind,4,0,0,o.actor));
 }
 s.initialized=ok;s.refused=!ok;return ok;
}
bool initializeResidence406Task(uint32 event,Residence406Task &s,Residence406Host *host){
 if(!host||(event!=101&&event!=104&&event!=105&&event!=106))return false;
 D d(*host,event);if(!d.op(kBookDispatch,event))return false;
 s=Residence406Task();s.event=event;s.initialized=true;return true;
}
bool advanceResidence406Task(Residence406Task &s,Residence406Host *host){
 if(!host||!s.initialized||s.refused){s.refused=true;return false;}if(s.removed)return true;
 D d(*host,s.event);Residence406Reply pause;bool ok=d.send(Residence406Call(kBookPause),pause);
 if(ok&&((pause.a|pause.b)&0x20))return true;
 if(ok&&s.messageWait){uint32 ready=0;ok=d.read(kBookMessageSettled,ready);if(ok&&!ready)return true;s.messageWait=false;}
 if(ok)ok=task(d,s);if(!ok)s.refused=true;return ok;
}
} }
