/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/residence400.h"
namespace Reevengi { namespace HD { namespace {
struct D {Residence400Host&h;uint32 event;D(Residence400Host&x,uint32 e=0):h(x),event(e){}
 bool send(Residence400Call r,Residence400Reply&o){r.event=event;return h.call(r,o);}
 bool send(Residence400Call r){Residence400Reply o;return send(r,o);}
 bool op(Residence400Operation v,uint32 a=0,uint32 b=0,uint32 c=0,uint32 d=0,Residence400Actor actor=nullptr){Residence400Call r(v);r.a=a;r.b=b;r.c=c;r.d=d;r.actor=actor;return send(r);}
 bool read(Residence400Operation v,uint32&out,uint32 a=0,uint32 b=0){Residence400Call r(v);r.a=a;r.b=b;Residence400Reply o;if(!send(r,o))return false;out=o.a;return true;}
 bool actor(Residence400Operation v,Residence400Actor&out,uint32 a=0,uint32 b=0){Residence400Call r(v);r.a=a;r.b=b;Residence400Reply o;if(!send(r,o))return false;out=o.actor;return true;}
};
bool init(D&d){
 for(uint32 i=0;i<3;++i){Residence400Call r(kR400SupplyCreate);r.a=i==1?0x37:0x33;r.b=36;r.c=1;r.d=225+i;r.e=2+i;r.f=0;r.p=Math::Vector3d(21.80000114440918f,45,0);Residence400Reply o;if(!d.send(r,o))return false;if(o.actor&&!d.op(kR400BindItem,i==2?3:1,0,0,0,o.actor))return false;}
 uint32 state=0;Math::Vector3d p(303.20001220703125f,0,-90);
 if(!d.read(kR400CampaignRead,state,1,119))return false;
 if(state)p=Math::Vector3d(80,0,200.8000030517578f);
 else{if(!d.read(kR400CampaignRead,state,1,120))return false;if(state)p=Math::Vector3d(185.1999969482422f,0,105.0999984741211f);
  else{if(!d.read(kR400CampaignRead,state,1,121))return false;if(state)p=Math::Vector3d(78,0,75.20000457763672f);}}
 Residence400Call r(kR400Factory);r.a=0x37;r.b=0x13;r.p=p;Residence400Reply o;if(!d.send(r,o))return false;
 if(o.actor){if(!d.op(kR400ActorCreate,0,0,0,0,o.actor))return false;r=Residence400Call(kR400ActorRotate);r.actor=o.actor;r.p=Math::Vector3d();if(!d.send(r)||!d.op(kR400ActorQueryOr,0x200,0,0,0,o.actor)||!d.op(kR400BindItem,0,0,0,0,o.actor)||!d.op(kR400ActorPost,0,0,0,0,o.actor))return false;}
 if(!d.op(kR400RoomWordWrite,0x66c,0)||!d.read(kR400CampaignRead,state,2,163))return false;
 if(!state){if(!d.read(kR400CampaignRead,state,1,126))return false;if(!state){if(!d.op(kR400EnemyIds,412,1))return false;
  for(uint32 i=0;i<2;++i){Residence400Actor a=nullptr;if(!d.actor(kR400EnemySpawn,a,0,i))return false;if(a&&!d.op(kR400BindEnemy,i,0,0,0,a))return false;}
  if(!d.op(kR400RoomWordWrite,0x66c,1))return false;}}
 for(uint32 i=0;i<3;++i)if(!d.op(kR400RegisterCallback,1+i,102+i,0,0))return false;
 if(!d.op(kR400QueueTask,15,101)||!d.read(kR400CampaignRead,state,1,322))return false;
 if(!state)return d.op(kR400CampaignSet,1,322)&&d.op(kR400QueueTask,15,100);
 return d.op(kR400CameraSet,6,0);
}
bool body(D&d,Residence400Task&s){uint32 n=0;
 switch(s.event){
 case 100:if(!d.read(kR400CurrentCut,n))return false;if(n==0){if(!d.op(kR400CameraSet,6,0)||!d.op(kR400RemoveEvent))return false;s.removed=true;}return true;
 case 101:{Residence400Actor a=nullptr;if(!d.actor(kR400Item,a,0))return false;if(a&&!d.op(kR400AevPointUpdate,0,0,0,0,a))return false;
  for(uint32 i=0;i<3;++i){if(!d.read(kR400ContextBit,n,129+i))return false;if(!n&&!d.op(kR400CampaignClear,1,119+i))return false;}return true;}
 case 102:case 103:
  if(!d.read(kR400RoomWordRead,n,0x66c))return false;
  if(n)for(uint32 i=0;i<2;++i){Residence400Actor a=nullptr;if(!d.actor(kR400Enemy,a,i))return false;if(a&&!d.op(kR400EnemyFlagOr,s.event==102?0x20:0x40,0,0,0,a))return false;}
  if(!d.op(kR400CampaignSet,1,s.event==102?119:120)||!d.op(kR400AevEnabled,s.event==102?0:1,1)||!d.op(kR400RemoveEvent))return false;s.removed=true;return true;
 case 104:if(!d.op(kR400CampaignSet,1,121)||!d.op(kR400AevEnabled,7,1)||!d.op(kR400RemoveEvent))return false;s.removed=true;return true;
 default:return false;
 }
}
}
bool initializeResidence400(Residence400Room&s,Residence400Host*h){if(s.initialized||s.refused||!h)return false;D d(*h);if(!init(d)){s.refused=true;return false;}s.initialized=true;return true;}
bool initializeResidence400Task(uint32 e,Residence400Task&s,Residence400Host*h){if(!h||e<100||e>104)return false;s=Residence400Task();s.event=e;D d(*h,e);if(!d.op(kR400SharedDispatch,e)){s.refused=true;return false;}s.initialized=true;return true;}
bool advanceResidence400Task(Residence400Task&s,Residence400Host*h){if(!h||s.refused||!s.initialized)return false;if(s.removed)return true;D d(*h,s.event);uint32 pause=0;if(!d.read(kR400PauseWords,pause)||(!(pause&0x20)&&!body(d,s))){s.refused=true;return false;}return true;}
} }
