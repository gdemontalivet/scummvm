/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CRANKPROP_H
#define REEVENGI_HD_CRANKPROP_H
#include "engines/reevengi/hd/cabinnativelife.h"
#include "engines/reevengi/hd/cabinplayercontrol.h"
#include "engines/reevengi/hd/motionassignment.h"
namespace Reevengi { namespace HD {
struct CrankPropState {
 CabinNativeHandle owner1470;
 uint32 part1478=0,clip147C=0,kind1480=0;
 float frame4EC=0,previous4F0=0;
};
struct CrankPropOwnerFields {uint32 parts110[2]={};uint32 queryFF4=0;float frame4EC=0;};
class CrankPropHost {
public:
 virtual ~CrankPropHost(){}
 virtual bool resolveCrankOwner(CabinNativeHandle,CrankPropOwnerFields &,bool &,Common::String &)=0;
 virtual bool crankQuery2(bool,Common::String &)=0;
 virtual bool crankActorUpdate573040(Common::String &)=0;
 virtual bool crankRemove3C(Common::String &)=0;
};
// The pool always uses bone=-1. No invented hand attachment or parent transform.
void bindPoolCrankProp680A10(CrankPropState &,const CabinNativeLife &,uint32 part,uint32 clip);
bool updateCrankOwner680A70(CrankPropState &,CrankPropHost &,Common::String &);
bool synchronizeCrankProp680730(CrankPropState &,CrankPropHost &,Common::String &);
// Actual native field aliases retained for the lifetime of a registered player.
// A registered engine player may expose this stable typed facet while keeping
// its existing registry owner. No second player identity is allocated.
struct CrankPropPlayerBinding {
 const void *registryOwner=nullptr;
 const void *owner()const{return registryOwner ? registryOwner:this;}
 CabinNativeLife *life=nullptr;
 CabinPlayerMotionRuntime *motion=nullptr;
 const uint32 *parts110=nullptr; // Exactly two authoritative source words.
 const uint32 *queryFF4=nullptr;
};
// A real retained prop, original resource/primary channel/identity and deferred
// removal. It shares the caller's GLOBAL serial and identity manager. Registry
// and serial ownership may not be synthesized per crank use or reset per room.
// The normal dispatcher calls activate once, update in group19, then retire;
// it retains the actor while its source state progresses3 ->4 ->0.
class NativeCrankProp:public CabinPlayerOwnedActor,private CrankPropHost {
 friend class NativeCrankMotionOwner;
 CabinNativeLifeRegistry &_registry;
 CrankPropPlayerBinding &_player;
 Common::Path _game;
 SceneActorModel _asset;
 Common::Array<MotionClip> _clips;
 Common::Array<MotionChannelResource> _resources;
 MotionAssignmentState _assignment;
 MotionRefreshState _refresh;
 MotionControllerModel _model;
 MotionControllerState _controller;
 bool _loaded=false,_posed=false;
 bool _valid=false;
 float _units=0;
 bool resolveCrankOwner(CabinNativeHandle,CrankPropOwnerFields &,bool &,Common::String &)override;
 bool crankQuery2(bool,Common::String &)override;
 bool crankActorUpdate573040(Common::String &)override;
 bool crankRemove3C(Common::String &)override;
 bool load(Common::String &);
public:
 CabinNativeLife life;
 CrankPropState source;
 SceneActorTransform actor;
 Common::Array<Math::Vector3d> pose,normals;
 uint64 updates=0,clockSteps=0;
 NativeCrankProp(CabinNativeLifeRegistry &,CabinNativeSerial &,CrankPropPlayerBinding &,const Common::Path &,const Math::Vector3d &offset,bool hex,Common::String &);
 NativeCrankProp(const NativeCrankProp&)=delete;
 NativeCrankProp&operator=(const NativeCrankProp&)=delete;
 ~NativeCrankProp()override;
 bool activate(Common::String &);
 bool update(float units,Common::String &);
 bool retire(Common::String &);
 // Deleting virtual00 after the actual execution owner has unlinked state4.
 bool releaseExecutionResources(Common::String &);
 bool visible()const{return _loaded&&_posed&&(life.query&2)&&(life.stateLow3()==1||life.stateLow3()==2);}
 const SceneActorModel &asset()const{return _asset;}
 const MotionChannelSlot &primary()const{return _model.slots[0];}
 uint32 flags11D0()const override{return 0;}
 bool writeFlags11D0(uint32,Common::String &e)override{e="A held crank is not a weapon-flag owner";return false;}
 uint32 primaryPart11D4()const override{return 23;}
 uint32 secondaryPart11D8()const override{return 37;}
 bool removeVirtual3C(Common::String &e)override{return crankRemove3C(e);}
 bool refreshVirtual48(Common::String &e)override{e="Crank model phases belong to its group19 update";return false;}
 bool refreshVirtual4C(Common::String &e)override{e="Crank model phases belong to its group19 update";return false;}
 bool refreshVirtual8C(Common::String &e)override{e="Crank is not the equipped weapon refresh owner";return false;}
};
} }
#endif
