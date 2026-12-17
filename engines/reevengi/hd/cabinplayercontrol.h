/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENRE_STAGED_CABINPLAYERCONTROL_H
#define OPENRE_STAGED_CABINPLAYERCONTROL_H
#include "engines/reevengi/hd/cabinplayermotion.h"
#include "engines/reevengi/hd/lisabody.h"
namespace Reevengi { namespace HD {
struct CabinPlayerOwnerHandle {uint32 low=0xffffffffU,high=0xffff0000U;};
struct CabinPlayerCondition {int32 health=0,maxHealth=0;uint32 poisonFlags1584=0;};
// Authoritative aliases imported from the CURRENT native player. This is not
// another player, HP owner, inventory, timer trajectory or byte-array actor.
struct CabinPlayerControlState {
 CabinPlayerScriptFields script;
 uint32 timer13E0=0,model1530=0,savedWeapon1D40=0,savedArgument1D44=0;
 uint32 currentWeaponClass15D0=0,equipmentMode1C9C=0;
 uint32 parts110[2]={}; //Bounded actual mode0/1 selectors0..63.
 bool partsKnown=false,contextCf2e84Known=false,contextCf2e84Present=false;
 CabinPlayerOwnerHandle weapon15D4,secondary15E0,held1D64,cached195C;
 Math::Vector4d displacement10D0,contactNormal16A0;
 Math::Vector3d home10C0;
 Math::Vector4d crankOffset1A00,crankOffset1A20;
 uint32 flags1440=0,flags158C=0;float speed15B0=0,height1FBC=0;
 byte floorReady1884=0,contactDirty16E8=0;
 bool bodyProfileKnown=false;float radius1894=0,lower189C=0;
 YawnBodyDimensions body10E0;
 bool leg1570Known=false,leg1570Present=false,chain1574Known=false,chain1574Present=false;
};
class CabinPlayerOwnedActor {
public:
 virtual ~CabinPlayerOwnedActor(){}
 virtual uint32 flags11D0()const=0;
 virtual bool writeFlags11D0(uint32,Common::String&)=0;
 virtual uint32 primaryPart11D4()const=0;
 virtual uint32 secondaryPart11D8()const=0;
 virtual bool removeVirtual3C(Common::String&)=0;
 virtual bool refreshVirtual48(Common::String&)=0;
 virtual bool refreshVirtual4C(Common::String&)=0;
 virtual bool refreshVirtual8C(Common::String&)=0;
};
class CabinPlayerLeg1570 {
public:
 virtual ~CabinPlayerLeg1570(){}
 // Actual6800E0(controller, enabledByQuery,1), including BOTH subsolver
 // enable publishers. Query40 disables a mask; it does not skip virtual20.
 virtual bool configure6800E0(bool enabledByQuery,Common::String&)=0;
 virtual float &units1C()=0;
 virtual bool advanceVirtual20(CabinPlayerMotionRuntime&,Common::String&)=0;
 // Actual6802E0 geometry/matrix owner. No constant zero-height substitute.
 virtual bool height6802E0(float&,Common::String&)=0;
};
class CabinPlayerChain1574 {
public:
 virtual ~CabinPlayerChain1574(){}
 virtual byte &restartFlag320()=0;
 virtual float &units1C()=0;
 virtual bool advanceVirtual20(Common::String&)=0;
};
class CabinPlayerControlHost {
public:
 virtual ~CabinPlayerControlHost(){}
 //4EC610 actual handle registry: bound invalid/stale handle may resolveNULL;
 // missing registry is failure. Returned object is authoritative, not a copy.
 virtual bool resolve(CabinPlayerOwnerHandle,CabinPlayerOwnedActor*&,Common::String&)=0;
 //Publish actual source part words to the rendering/model owner. No opacity
 //guess or success acknowledgement with an unchanged filtered mesh.
 virtual bool publishParts(const uint32 (&words)[2],Common::String&)=0;
 virtual bool assign(uint32 motion,uint32 start,uint32 flags,uint32 blend,Common::String&)=0;
 //Exact6AC140 owner, ONLY when1530bit10 was actually set. May rebind source
 //current weapon/runtime through its real factory; no item/HP authority here.
 virtual bool restoreSavedWeapon(uint32 cls,uint32 argument,CabinPlayerControlState&,Common::String&)=0;
 virtual bool admitReset(const CabinPlayerControlState&,Common::String&)=0;
 virtual CabinPlayerLeg1570 *leg1570()=0;
 virtual CabinPlayerChain1574 *chain1574()=0;
 //Concrete native bridge below executes real first-pass maintain/sample/clock,
 //48/4C and487D50; separate repose repeats48/4C with NO clock/maintenance.
 virtual bool synchronousModelPass(CabinPlayerControlState&,Common::String&)=0;
 virtual bool reposeWithoutClock(CabinPlayerControlState&,Common::String&)=0;
 virtual bool verticalCacheMove681070(CabinPlayerControlState&,float height,Common::String&)=0;
 // Real6A4C50 modes2/3 factory/bind/register owner, after source weapon hide,
 // part publication and removal of the previous prop. A null source allocation
 // may return an invalid handle; an absent owner must refuse.
 virtual bool createCrankProp(CabinPlayerControlState&,bool,CabinPlayerOwnerHandle&,bool &created,Common::String&e){created=false;e="Actual player crank prop factory is unbound";return false;}
 // Source6A5190 invokes actual1990 virtual48(0), before full player reset.
 virtual bool disableCrankSolver1990(Common::String&e){e="Actual player1990 crank solver is unbound";return false;}
};
bool cabinPlayerGoodCondition4FB220(const CabinPlayerCondition&);
//Concrete normal-player MOD draw-group publication. Actual original MOD geometry is rebound against the SAME
//published bone pose and material table; no clock or transparency change.
//Requires no authored groups above63 in this explicitly bounded source model.
bool publishCabinPlayerPartView64(CabinPlayerAssets&,CabinPlayerMotionRuntime&,const uint32 (&words)[2],Common::String&);
bool rebindCabinPlayerGeometryFromPublishedPose(const CabinPlayerAssets&,CabinPlayerMotionRuntime&,Common::String&);
// Native normal-control -> source action handoff. Import the CURRENT physical
// pose into a fresh runtime before its explicit new680FB0 assignment. This is
// not a motion assignment/seek or a model-clock pass: fractional native frames
// and the current locomotion blend are retained through their actual pose.
// The old native motion never advances in this owner. Its immediately assigned
// new channel captures these locals through the ordinary7FE5D0 transition path.
bool adoptCabinPlayerPhysicalPose(const CabinPlayerAssets&,CabinPlayerMotionRuntime&,
 const Common::Array<Math::Matrix4>&modelJoints,const Common::Array<Math::Vector3d>&vertices,
 Common::String&);
// Migrate the SAME native player's actual current physical world after the
// local-pose import, before its new assignment. B0 may differ from actor40;
// body corrections translate physical nodes without rewriting that root.
bool adoptCabinPlayerCurrentPhysicalWorld(const CabinPlayerAssets&,
 CabinPlayerMotionRuntime&,const CabinParentPoseFrame&,Common::String&);
//681070 current physical-node translation after a completed player model
//phase. Keeps actorB0/root cache, previous pose, locals and all clocks intact.
//The caller separately owns actor40/home/dirty publication.
bool translateCabinPlayerCurrentPhysicalPose(CabinPlayerMotionRuntime&,
 const Math::Vector3d&,Common::String&);
bool cabinPlayerPartPrimary4FB3B0(uint32 (&words)[2],uint32 selector);
bool cabinPlayerPartSecondary4FB340(uint32 (&words)[2],uint32 selector);
void cabinPlayerMotionSource4FBBD0(CabinPlayerScriptFields&,uint32 mode);
bool cabinPlayerQuery476160(CabinPlayerScriptFields&,uint32 mask,Common::String&);
bool cabinPlayerQuery476120(CabinPlayerScriptFields&,uint32 mask,Common::String&);
void cabinPlayerContact479CC0(CabinPlayerControlState&);
bool cabinPlayerEquipment6A4C50(CabinPlayerControlState&,uint32 mode,CabinPlayerControlHost&,Common::String&);
bool cabinPlayerResume6A5090(CabinPlayerControlState&,const CabinPlayerCondition&,uint32 blend,CabinPlayerControlHost&,Common::String&);
bool cabinPlayerReset6A4A00(CabinPlayerControlState&,const CabinPlayerCondition&,CabinPlayerControlHost&,Common::String&);
bool cabinPlayerFinishCrank6A5190(CabinPlayerControlState&,const CabinPlayerCondition&,CabinPlayerControlHost&,Common::String&);
//Original6A4C40 is exactly a tailjump to6A4A00.
inline bool cabinPlayerReset6A4C40(CabinPlayerControlState&s,const CabinPlayerCondition&c,CabinPlayerControlHost&h,Common::String&e){return cabinPlayerReset6A4A00(s,c,h,e);}
//Source7FDC00-only phase for the REAL registered hierarchy bridge. It
//executes canonical transitions, never builds an ordinary skeleton in advance,
//and invalidates pending geometry so a graph owner cannot reuse a stale pose.
bool prepareCabinPlayerRegisteredTransitions(const CabinPlayerAssets&,CabinPlayerMotionRuntime&,bool noClockRepose,Common::String&);
//Native pose publication extension. It preserves clock/sample/controller
//epochs and counters; repeats actual7FDC00/hierarchy/world only. Not8000E0.
bool prepareCabinPlayerNoClockLocals(const CabinPlayerAssets&,CabinPlayerMotionRuntime&,Common::String&);
bool publishCabinPlayerNoClockWorld(CabinPlayerMotionRuntime&,const SourceActorWorldState&,Common::String&);
bool reposeCabinPlayerMotionWithoutClock(const CabinPlayerAssets&,CabinPlayerMotionRuntime&,
 const SourceActorWorldState&,Common::String&);
//Reuse source-derived runtime directly. Registry/renderer/weapon factory,
//source affine/bounds and real optional IK/chain remain mandatory typed owners.
//No virtual operation has a successful default implementation.
class CabinPlayerNativeControlBridge:public CabinPlayerControlHost {
protected:
 CabinPlayerAssets &_assets;CabinPlayerMotionRuntime &_motion;float _units;
 //78DFE0 occurs BEFORE captured transitions;7F41D0 AFTER transitions.
 virtual bool sourceLocal(CabinPlayerControlState&,SourceActorWorldState&,Common::String&)=0;
 virtual bool sourceWorld(CabinPlayerControlState&,SourceActorWorldState&,Common::String&)=0;
 //Mandatory actual7C92E0 registered graph/IK hierarchy and world publication.
 //cabinleggraph/playerhierarchy supply the ordered component and publication.
 //The host must still bind actual model,1570,ground and registration lifetimes;
 //pre48 weights or an isolated component proof cannot admit a normal reset.
 //Unbound owners MUST refuse. No extra model-clock advancement is permitted.
 virtual bool admitRegisteredHierarchy(const CabinPlayerControlState&,Common::String&)=0;
 virtual bool publishRegisteredHierarchy(CabinPlayerControlState&,const SourceActorWorldState&,bool noClockRepose,Common::String&)=0;
 bool beforeVirtual48(CabinPlayerControlState&,Common::String&);
public:
 uint64 synchronousPasses=0,reposes=0;
 CabinPlayerNativeControlBridge(CabinPlayerAssets&a,CabinPlayerMotionRuntime&m,float units):_assets(a),_motion(m),_units(units){}
 bool assign(uint32,uint32,uint32,uint32,Common::String&)override;
 bool admitReset(const CabinPlayerControlState&,Common::String&)override;
 bool synchronousModelPass(CabinPlayerControlState&,Common::String&)override;
 bool reposeWithoutClock(CabinPlayerControlState&,Common::String&)override;
 bool verticalCacheMove681070(CabinPlayerControlState&,float,Common::String&)override;
};
} }
#endif
