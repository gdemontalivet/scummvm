/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINCHILDCONTROL_H
#define REEVENGI_HD_CABINCHILDCONTROL_H
#include "cabinchildpresentation.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/motioncontroller.h"
namespace Reevengi { namespace HD {
//5E2D30 calls487B40(actor,2) before model resources bind.7F46C0
// defaults494=4, but this create-time override applies to main Lisa and hair.
// F34=4 remains a separate auxiliary-cache lane count per model channel.
enum { kCabinChildModelChannels=2, kCabinChildAuxiliaryCacheLanes=4 };
struct CabinChildActorView {
 bool present=false;
 uint64 identity=0;
 Math::Vector3d position;
 uint32 query=0,flags1444=0,flags1448=0,setting144C=0,busy13D8=0;
 float rejectTimer13E0=0;
};
struct CabinChildControl {
 CabinChildPresentation presentation;
 uint family1460=9; //571650.5B59D0/5B60A0 never copy parentfamily19.
 uint primary=1,action=0,phase=0,parameter=0;
 uint32 query=0,flags1444=0,flags1448=0,setting144C=0,scripted1540=0,parameter1500=0;
 uint32 health13BC=0,maxHealth13C0=0;
 bool initialized=false,destroyed=false,modelBound=false,signalsBound=false;
 uint modelChannelCount=0; //Actual494 from the real create/model owner.
 //MotionControllerModel currently has fixed storage capacity3 for Yawn.
 //Only two slots are active here; the spare is never stepped or bound.
 uint64 parentIdentity=0;
 Math::Vector3d parentAnchor1670;
 float scaleFrom=0,scaleTarget=0,scaleElapsed=0,scaleDuration=0;
 byte scaleFlags=0;
 float blendRate16AC=0,blendWeight16B0=0;
 byte pendingSound[2]={};float soundDelay[2]={};
 MotionControllerState motion;
 MotionControllerModel model;
};
class CabinChildControlHost:public CabinChildEulerHost,public MotionControllerHost {
public:
 //5E2A40 common producer: must run actual source model/signal/service phases
 // and import resulting CURRENT fields. It must refuse an absent owner.
 virtual bool prepareCommonFrame5E2A40(CabinChildControl &state)=0;
 virtual bool parent5E24F0(uint64 identity,CabinChildActorView &parent)=0;
 virtual bool player5E2590(CabinChildActorView &player)=0;
 virtual bool parentTarget5B39B0(const CabinChildActorView &parent,CabinChildActorView &target)=0;
 // Current WORLD matrices/positions after the actual model hierarchy.
 virtual bool parentJoint50(const CabinChildActorView &parent,int32 animationId,Math::Vector3d &position)=0;
 virtual bool childJoint50(const CabinChildControl &state,int32 animationId,Math::Vector3d &position)=0;
 // Required real geometry5E0FB0. It consumes previous/current child bone
 // sweeps and the target's real capsule; absence is NOT a false-hit default.
 virtual bool boneContact5E0FB0(const CabinChildControl &state,const CabinChildActorView &target,uint animationId,float radius,bool &hit)=0;
 virtual bool playerHit5AF660(const CabinChildActorView &parent,const CabinChildActorView &target,const Math::Vector3d &point,uint kind)=0;
 virtual bool otherHit5AF8F0(const CabinChildActorView &parent,const CabinChildActorView &target,const Math::Vector3d &point)=0;
 virtual bool actorSound4E0E20(const CabinChildControl &state,uint cue,int32 joint)=0;
 //Full5E2E00 phase brackets: concrete virtualDC BEFORE FIFO notices,
 //then572BC0 model/motion publication AFTER them. Both are required owners.
 virtual bool beforeSoundsVirtualDC(CabinChildControl &state)=0;
 virtual bool finishSounds572BC0(CabinChildControl &state)=0;
 // Reached source resource/model leaves for actual initialization. The
 // controller below owns all decisions, fields, RNG and state transitions.
 virtual bool bindResources5B60A0(CabinChildControl &state,uint profile)=0;
 virtual bool initializeCommon5E2670(CabinChildControl &state)=0;
 virtual bool attach47F4E0(CabinChildControl &state,const CabinChildActorView &parent,uint animationId)=0;
 virtual bool destroyVirtual3C(CabinChildControl &state)=0;
 // Actual external scripted MODEL owner5027A0, reached only when1540==1.
 virtual bool scriptedModel5027A0(CabinChildControl &state)=0;
};
//572430 with exponent1.5; preserves denominator float rounding and ordered
// double multiply/subtract. Underlying libm pow is a separate math boundary.
bool cabinChildScaleCurve(float x,float &result);
bool retargetCabinChildScale(CabinChildControl &state,CampaignRandom &random);
//5B5F40: accepted means valid source call, sourceResult is originalEAX.
bool hitCabinChildTarget(CabinChildControl &state,const CabinChildActorView &target,
 CabinChildControlHost &host,bool &sourceResult);
bool initializeCabinChild(CabinChildControl &state,CampaignRandom &random,CabinChildControlHost &host);
//Callers stage the real host/model/registry/audio context as well as this state:
//external effects issued before a refused callback cannot be undone here.
bool updateCabinChildFrame(CabinChildControl &state,CampaignRandom &random,float units,CabinChildControlHost &host);
// Separate virtual84=5E2E00 sound phase, AFTER real487ED0 frame FIFO/control
// processing. Retains FIFO ordering; raw seq_se is decremented ONCE here.
bool dispatchCabinChildMarkerSounds(CabinChildControl &state,CabinChildControlHost &host);
} }
#endif
