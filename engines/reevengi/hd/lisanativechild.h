/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISANATIVECHILD_H
#define REEVENGI_HD_LISANATIVECHILD_H
#include "cabinchildcontrol.h"
#include "cabinnativemotion.h"
#include "lisabodyframe.h"
#include "cabinnativelife.h"
#include "actorcapturelink.h"
#include "actorremoval.h"
namespace Graphics {struct Surface;}
namespace Reevengi { namespace HD {
struct LisaActorCall;
class LisaNativeActor;class RoomProjection;struct ActorFlash;
// Concrete source child-control/model owner in the current Engine room.
// Parent identity resolves through the actual Engine FC0/FC4 registry.
// Admitted player/other hit services remain separate.
class LisaNativeChild final:public CabinChildControlHost {
 friend class ProbeEngine;
 LisaNativeActor &_parent;uint _index;CabinChildControl _control;
 CabinMotionRuntime _motion;SourceActorWorldState _world;LisaBodyCommonFrame _common;
 CabinNativeLife _life;ActorCaptureFields _captureFields;ActorRemovalFields _removal;
 CabinNativeMotionHost _model;bool _alive=false,_attached=false,_published=false,_retired=false;
 uint _selector=0;bool currentJoint(int32,Math::Vector3d&);
 void importModel();void exportModel(const CabinChildControl&);
public:
 LisaNativeChild(LisaNativeActor&,uint);
 ~LisaNativeChild();
 bool retire();
 bool publishCaptureLink();
 const ActorCaptureFields&captureFields()const{return _captureFields;}
 const CabinNativeLife&life()const{return _life;}
 bool command(const LisaActorCall&);
 bool create();bool advance(float units);bool reposition();
 bool scriptMotion571E20(uint motion,uint frame,uint flags,uint blend);
 bool endMovie571EA0();
 void draw(Graphics::Surface&,const RoomProjection&,Common::Array<float>&,const ActorFlash&);
 const CabinMotionRuntime &motion()const{return _motion;}
 const CabinChildControl &control()const{return _control;}
 bool bind(MotionControllerModel&m,const MotionControllerBinding&r)override{return _model.bind(m,r);}
 bool assignSignals(MotionControllerState&s,uint32 m,uint32 start)override{return _model.assignSignals(s,m,start);}
 bool refreshSignal(MotionControllerState&s,uint i)override{return _model.refreshSignal(s,i);}
 bool signalWindow(MotionControllerState&s,byte mask,uint i,bool&out)override{return _model.signalWindow(s,mask,i,out);}
 bool setEuler78D510(CabinChildLocalTransform&,const Math::Vector3d&)override;
 bool prepareCommonFrame5E2A40(CabinChildControl&)override;
 bool parent5E24F0(uint64,CabinChildActorView&)override;
 bool player5E2590(CabinChildActorView&)override;
 bool parentTarget5B39B0(const CabinChildActorView&,CabinChildActorView&)override;
 bool parentJoint50(const CabinChildActorView&,int32,Math::Vector3d&)override;
 bool childJoint50(const CabinChildControl&,int32,Math::Vector3d&)override;
 bool boneContact5E0FB0(const CabinChildControl&,const CabinChildActorView&,uint,float,bool&)override;
 bool playerHit5AF660(const CabinChildActorView&,const CabinChildActorView&,const Math::Vector3d&,uint)override;
 bool otherHit5AF8F0(const CabinChildActorView&,const CabinChildActorView&,const Math::Vector3d&)override;
 bool actorSound4E0E20(const CabinChildControl&,uint,int32)override;
 bool beforeSoundsVirtualDC(CabinChildControl&)override{return true;} //Source C42714+DC=462C70 RET.
 bool finishSounds572BC0(CabinChildControl&)override;
 bool bindResources5B60A0(CabinChildControl&,uint)override;
 bool initializeCommon5E2670(CabinChildControl&)override;
 bool attach47F4E0(CabinChildControl&,const CabinChildActorView&,uint)override;
 bool destroyVirtual3C(CabinChildControl&)override;
 bool scriptedModel5027A0(CabinChildControl&)override;
};
} }
#endif
