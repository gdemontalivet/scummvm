/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "nativeenemybody.h"
namespace Reevengi { namespace HD {
NativeEnemyBody::NativeEnemyBody(ProbeEngine&e):_engine(e){}
NativeEnemyBody::~NativeEnemyBody(){retire();}
bool NativeEnemyBody::bind(EnemyActor&a){
 if(_registered||!a.physicalBody.bound||(a.nativeBodyIdentity.high>>16)!=0xffffU)return false;
 cabinNativeConstructIdentity5F66C0(_engine._nativeActorSerial,_life);
 //5DFFB0 category4/level2;4E5BA0 allocates the source enemy in group10hex.
 cabinNativeIdentityBits(_life,0xfffffc9fU,0x80);_life.handle.high=0xffff0002U;
 _life.flags0C=1|(16U<<3);_life.present=true;_life.query=a.physicalBody.queryFF4;
 bool registered=false;
 if(!_engine._nativeActorLives.register4EC3A0(_life,this,_life.handle.low,2,registered,_engine._status)||!registered){_life.present=false;return false;}
 _registered=true;a.nativeBodyIdentity=_life.handle;return true;
}
bool NativeEnemyBody::retire(){
 if(_registered){
  if(!_engine._nativeActorLives.unregister4EC260(_life,_engine._status))return false;
  _life.handle.high|=0xffff0000U;_registered=false;
 }
 cabinNativeMarkRemovedFlags5356A0(_life);_life.present=false;return true;
}
bool NativeEnemyBody::view(NativeEnemyBodyView&out){
 const auto registered=_engine._nativeActorLives.resolve4EC610(_life.handle);
 if(!_registered||registered.life!=&_life||registered.owner!=this)return false;
 //Compare exact transient source identity. EnemyActor copies used for AI and
 //weapon candidates do not allocate actors or replace the current scene owner.
 const EnemyActor*current=nullptr;
 for(const auto&a:_engine._enemies.actors)if(a.nativeBodyIdentity.token()==_life.handle.token()){
  if(current){_engine._status="Enemy body identity has two current scene owners";return false;}current=&a;
 }
 if(!current||!current->physicalBody.bound){_engine._status="Registered enemy body lost its current scene actor";return false;}
 NativeEnemyBodyView v;v.identity=_life.handle;v.health=current->health;v.queryFF4=current->physicalBody.queryFF4;
 v.shape=current->physicalBody.shape;v.shape.position=current->position;v.shape.yaw=current->yaw;
 _life.query=v.queryFF4;out=v;return true;
}
bool ProbeEngine::clearNativeEnemyBodies(){
 for(auto&owner:_nativeEnemyBodies)if(owner&&!owner->retire())return false;
 _nativeEnemyBodies.clear();return true;
}
bool ProbeEngine::bindNativeEnemyBodies(){
 //Only actors whose actual constructor/controller published source body fields
 //may enter this registry. Other actor families need their own physical owner.
 for(auto&a:_enemies.actors){
  const Common::String &modelName=a.model<_enemies.models.size()?_enemies.models[a.model].name:Common::String();
  if(a.model>=_enemies.models.size()||!(ordinaryZombieModel(modelName)||(crimsonZombieModel(modelName)&&modelName!="em1b"))||!a.physicalBody.bound){_status="Current enemy lacks an implemented native source body";return false;}
  if((a.nativeBodyIdentity.high>>16)!=0xffffU){
   const auto live=_nativeActorLives.resolve4EC610(a.nativeBodyIdentity);bool found=false;
   for(const auto&owner:_nativeEnemyBodies)if(owner&&live.owner==owner.get()&&live.life==&owner->life()){found=true;break;}
   if(!found){_status="Current enemy retained a retired source body identity";return false;}
  }else{
   Common::SharedPtr<NativeEnemyBody> owner(new NativeEnemyBody(*this));
   if(!owner->bind(a))return false;_nativeEnemyBodies.push_back(owner);
  }
 }
 return validateNativeEnemyBodies();
}
bool ProbeEngine::nativeEnemyBody(const CabinNativeLifeBinding&binding,NativeEnemyBodyView&out){
 for(const auto&owner:_nativeEnemyBodies)if(owner&&binding.owner==owner.get()&&binding.life==&owner->life())return owner->view(out);
 _status="Category4 collision reached an unbound native body owner";return false;
}
bool ProbeEngine::validateNativeEnemyBodies(){
 for(const auto&a:_enemies.actors){
  const auto binding=_nativeActorLives.resolve4EC610(a.nativeBodyIdentity);NativeEnemyBodyView view;
  if(!binding.life||!nativeEnemyBody(binding,view)){_status="Current scene enemy has no registered source collision body";return false;}
 }
 return true;
}
bool ProbeEngine::queryNativeEnemySegment(const Math::Vector3d&from,const Math::Vector3d&to,uint32 mode,bool&hit,Math::Vector3d&point){
 if(!validateNativeEnemyBodies())return false;
 Common::Array<CabinNativeLifeBinding> actors;
 if(!_nativeActorLives.enumerate4EB650(4,4,0xffffffffU,0,true,actors,_status))return false;
 //4712E0's limit is literal100000 squared units, with a strict comparison.
 float nearest=100000;bool found=false;Math::Vector3d selected=to;
 for(const auto&binding:actors){NativeEnemyBodyView v;if(!nativeEnemyBody(binding,v))return false;
  if(!(v.queryFF4&1))continue;bool accepted=false;Math::Vector3d contact;
  if(!queryRouteActorBody(v.shape,from,to,mode,accepted,contact))return false;
  if(accepted){volatile float x=from.x()-contact.x(),y=from.y()-contact.y(),z=from.z()-contact.z();
   volatile float xx=x*x,yy=y*y,zz=z*z;volatile float xy=yy+xx;volatile float distance=xy+zz;
   if(distance<nearest){nearest=distance;selected=contact;found=true;}
  }
 }
 hit=found;point=selected;return true;
}
} }
