/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISANATIVE_H
#define REEVENGI_HD_LISANATIVE_H
#include "cabinmotion.h"
#include "cabinmirrorassets.h"
#include "cabinsourcebounds.h"
#include "lisaactor.h"
#include "cabinnativelife.h"
#include "actorcapturelink.h"
#include "actordeltalist.h"
#include "actorremoval.h"
#include "actorframe20.h"
#include "lisaplayerhit.h"
#include "lisanativeplayer.h"
#include "lisabodyqueries.h"
#include "lisacurves.h"
#include "lisabodyframe.h"
#include "lisabodypair.h"
#include "crowroute.h"
namespace Graphics {struct Surface;}
namespace Reevengi { namespace HD {
class LisaNativeChild;class LisaNativeChain;
class LisaNativeLeg1570;struct LisaNativeLegResources;
class ProbeEngine;class RoomProjection;struct ActorFlash;
struct LisaNativeResources {CabinAssets assets;CabinMirrorAssets mirrors;CabinSourceBounds bounds;Common::SharedPtr<const LisaNativeLegResources> legs;};
// Engine-owned model/body and entered5B3390 initialization services.
// createModel alone is not source initialization; initializeSource binds the
// existing main, children, chain and provider owners through the kernel.
// Full20/24/28 runtime/room admission and remaining AI primitives still refuse.
class LisaNativeActor final:public LisaActorHost,public LisaGroundHost,public LisaPlayerHitEvents,public LisaRootFrameHost,public LisaPairHost {
 friend class ProbeEngine;
 friend class NativeActorPostHost;
 friend class LisaNativeChild;
 friend class LisaNativeChain;
 ProbeEngine &_engine;uint _slot;
 LisaActorState _childParentControl;
 LisaBodyCommonFrame _common;
 ActorFrame20Fields _frame20;
 Common::SharedPtr<LisaNativeChild> _children[5];
 Common::Array<Common::SharedPtr<LisaNativeChild> > _removedChildren;
 Common::SharedPtr<const LisaNativeResources> _resources;
 CabinMotionRuntime _motion;LisaGroundState _body;LisaCurveBank _curves;
 CabinNativeLife _life;ActorCaptureFields _captureFields;
 //Actual sender1464 queue:475900 publishes;475D50 dispatches in its post.
 Common::Array<LisaNativePlayerPacket> _playerMessages;
 ActorDeltaList _otherActorDeltas;ActorRemovalFields _removal;CabinNativeHandle _chain1738;
 Common::SharedPtr<LisaNativeLeg1570> _legs;
 Common::SharedPtr<LisaNativeChain> _chain;
 CrowRouteState _route;
 bool prepareFrame20(bool&entered);
 bool currentPlayerTarget(LisaTargetView&);
 bool targetBonePoint(LisaActorHandle,uint16,Math::Vector3d&);
 bool resolveTarget(LisaActorHandle,LisaTargetView&,CabinNativeHandle *identity=nullptr);
 LisaHitAdmissionFields _hitAdmission;
 struct HitEffect {CabinNativeHandle target;Math::Vector3d point;};
 Common::Array<HitEffect> _hitEffects;
 CollisionLineSceneNotification _notification;
 YawnSphereManager _sphere=sourceYawnSphereManager();YawnSphereFrames _sphereFrames;
 Math::Vector3d _euler,_home,_previous10B0,_displacement10D0;uint32 _flags1440=0;
 uint32 _movie1540=0,_parameter1500=0;
 float _units1C=1; //Actual7C4570 constructor;5F6900 overwrites only on query20.
 bool _created=false,_visible=true,_retired=false,_constructingSource=false;
 Common::SharedPtr<const LisaNativeResources> _effectProvider15B0;
 bool valid()const;
 bool sourceLocal(SourceActorWorldState&);
 bool sourceWorld(SourceActorWorldState&);
 bool publishPlacement();
 LisaBodySceneQueries queries();
 YawnBodyDimensions _dimensions=sourceLisaInitializedBodyDimensions();
 bool modelPass(float units); //681BE0 skeletal tail; NOT virtual24 resources.
 bool prepareBodyRootFrame();
 bool cacheOnlyMove681070(const Math::Vector3d &,Common::String &)override;
 bool refreshCenters4741B0(Common::String &)override;
 void rootCenter1140(const Math::Vector3d &p)override{_body.root.storedCenter=p;}
 void importMotion(LisaActorState&)const;
 void importSourceBodyFields();
 bool publishSourceFields(LisaActorState&);
 bool refuse(LisaActorOperation);
 bool releaseHitAdmission();
 bool queryBodyActors(uint32&);
 bool pairBody(const CabinNativeLifeBinding&,LisaPairActor&);
public:
 LisaNativeActor(ProbeEngine&,uint,const Common::SharedPtr<const LisaNativeResources>&);
 ~LisaNativeActor();
 bool retire();
 bool publishCaptureLink();
 const ActorCaptureFields&captureFields()const{return _captureFields;}
 const CabinNativeLife&life()const{return _life;}
 bool queuePlayerHit(const Math::Vector3d&,uint);
 bool bound()const override;
 bool queueDirectDamage(const PlayerDirectDamagePacket&,CampaignRandom&)override;
 bool reaction(const PlayerContactReaction&,CampaignRandom&)override;
 bool relativeHeading680FF0(const PlayerDirectDamageState&,const Math::Vector3d&,float&)override;
 bool hitVisual5B4EA0(const PlayerDirectDamageState&,const Math::Vector3d&)override;
 uint hitEffects()const{return _hitEffects.size();}
 bool createModel(const Math::Vector3d&,float yaw,uint motion,uint flags);
 bool initializeSource(uint configuration,uint setting,uint variant,uint persistentId);
 // Virtual90 only. Direct AI writes share the actual wrapper/body fields;
 // model maintenance, channel clocks and outer20/24/28 remain separate.
 bool advanceSourceLogic(float units);
 //572BC0:681BE0 maintenance/MSL,94 previous parts AND sampling/clock,
 //48 leg controllers/local matrix/transitions/home,4C WORLD,487D50,anchor.
 //The caller must consume OLD MSL sounds in84 before entering this tail.
 //Uses retained actor1C; does not run the distinct24 resource callbacks.
 bool advanceSourceMotion572BC0();
 //Real4E33E0 geometry service; caller supplies actual manager5BB00 camera.
 bool queryRoomSoundScale(const Math::Vector3d&,const Math::Vector3d&,float&);
 bool advanceSourceBody(); //681220/98: dimensions,9C,8C,then reachedA0.
 const LisaActorState&sourceControl()const{return _childParentControl;}
 bool createChildModel(uint index,uint setting,uint variant,uint commonFlags);
 bool createChildModels(uint setting,uint variant,uint commonFlags);
 bool advanceChildren(uint32 elapsed);
 void setChildParentFlags(uint flags){_childParentControl.commonFlags=flags;}
 const LisaNativeChild *child(uint i)const{return i<5?_children[i].get():nullptr;}
 bool assign(uint motion,uint frame,uint flags,float blend);
 bool scriptMotion571E20(LisaActorState &,uint motion,uint frame,uint flags,uint blend);
 bool endMovie571EA0(LisaActorState &);
 uint32 movie1540()const{return _movie1540;}
 bool place(const Math::Vector3d&,const Math::Vector3d&);
 bool advance(uint32 elapsed,bool *failed=nullptr);
 bool resolveBody();
 bool worldJoint(int32 id,bool previous,Math::Matrix4&);
 void draw(Graphics::Surface&,const RoomProjection&,Common::Array<float>&,const ActorFlash&);
 const CabinMotionRuntime &motion()const{return _motion;}
 const LisaGroundState &body()const{return _body;}
 float units1C()const{return _units1C;}
 const Math::Vector3d&previousRoot10B0()const{return _previous10B0;}
 const Math::Vector3d&pendingDisplacement10D0()const{return _displacement10D0;}
 const CrowRouteState &route()const{return _route;}
 LisaNativeChain*chain(){return _chain.get();}
 const LisaNativeChain*chain()const{return _chain.get();}
 const LisaNativeLeg1570*legs()const{return _legs.get();}
 Math::Vector3d position()const{return _motion.actor.position;}
 bool call(const LisaActorCall&,LisaActorState&,LisaActorReply&)override;
 bool bone(uint16,bool&,Math::Vector3d&)override;
 bool bone(uint32,uint16,bool&,Math::Vector3d&)override;
 bool moveOwn(LisaGroundState&s,const Math::Vector3d&d)override{return move(s,d);}
 bool segment(const CollisionExtendedQuery&,const Math::Vector3d&,const Math::Vector3d&,bool&,Math::Vector3d&,Math::Vector3d&)override;
 bool sphere(const CollisionExtendedQuery&,const Math::Vector3d&,const Math::Vector3d&,float,Math::Vector3d&)override;
 bool floor(const CollisionExtendedQuery&,const Math::Vector3d&,const Math::Vector3d&,LisaGroundHit&)override;
 bool attached(uint32,uint32,LisaBodyAttached&)override;
 bool move(LisaGroundState&,const Math::Vector3d&)override;
 bool defer(uint32,const Math::Vector3d&)override;
};
} }
#endif
