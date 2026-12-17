/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_POOLNATIVE_H
#define REEVENGI_HD_POOLNATIVE_H
#include "engines/reevengi/hd/poolcrank.h"
#include "engines/reevengi/hd/playerclimb.h"
#include "engines/reevengi/hd/poolr301.h"
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/crankequipment.h"
#include "engines/reevengi/hd/render.h"
namespace Reevengi { namespace HD {
class ProbeEngine;
struct ProgressState;
// Courtyard gameplay adapter. The existing scripted-player handoff owns the
// one current model clock. The original action17 and crank prop are reused;
// this is not a claim that every original r301 task/renderer has been ported.
class PoolNativeOwner final:private PoolCrankHost,private CabinPlayerControlHost,private PlayerClimbHost,private PoolR301Host {
 friend class ProbeEngine;
 ProbeEngine &_e;
 PoolCrankPlayer _action;
 CabinPlayerControlState _control;
 CrankPropPlayerBinding _binding;
 NativeCrankEquipment _equipment;
 SceneMesh _water,_baseCollision,_barrier,_shaftBarrier,_enemyCollision;
 SceneTexture _normal;
 uint _phase=0,_returnCut=0;
 uint32 _savedQuery=0;
 float _clock=0,_waterClock=0;
 bool _loaded=false,_viewDrained=false,_failed=false;
 SceneActorModel _platformModel;
 Math::Vector3d _platformPosition=Math::Vector3d(556,513.6300048828125f,-598);
 PoolR301Task _platformTask;
 bool _waterfall=false,_waterfallFlowing=false,_platformAbsent=false;
 uint _arrivalEvent=0;
 bool _platformLoaded=false,_platformActive=false,_platformRumble=false;
 int _scenarioDoor=-1;
 uint _platformTicks=0,_platformPosts=0;
 bool loadPlatform(const ProgressState &);
 bool startPlatform(uint event=104);
 bool updatePlatform(uint32 elapsed);
 bool call(const PoolR301Call &,PoolR301Reply &)override;
 PlayerClimbState _climb;
 bool _climbing=false;
 uint _ladderEvent=0,_ladderSounds=0,_ladderTicks=0;
 int ladderAt(const Math::Vector3d &,float)const;
 bool startLadder(uint event);
 bool updateLadder(uint32 elapsed);
 bool climbCall(PlayerClimbState &,const PlayerClimbRequest &)override;
 bool climbMarker(uint,bool &)override;
 bool climbModelStatus(uint16 &)override;
 bool publishClimb();
 bool start();
 bool finish();
 bool movie();
 bool collision();
 bool align6818C0(const Math::Vector3d &,float,Common::String &)override;
 bool writePosition40(const Math::Vector3d &,Common::String &)override;
 bool writeYaw78DF50(float,Common::String &)override;
 bool clearQuery4(Common::String &)override;
 bool cachedEnd4F4(float &,Common::String &)override;
 bool assign680FB0(uint32,uint32,uint32,uint32,Common::String &)override;
 bool equipment6A4C50(uint32,Common::String &)override;
 bool completion487290(uint &,Common::String &)override;
 bool resolve(CabinPlayerOwnerHandle,CabinPlayerOwnedActor *&,Common::String &)override;
 bool publishParts(const uint32 (&)[2],Common::String &)override;
 bool createCrankProp(CabinPlayerControlState &,bool,CabinPlayerOwnerHandle &,bool &,Common::String &)override;
 bool assign(uint32,uint32,uint32,uint32,Common::String &)override;
 bool restoreSavedWeapon(uint32,uint32,CabinPlayerControlState &,Common::String &)override;
 bool admitReset(const CabinPlayerControlState &,Common::String &)override;
 CabinPlayerLeg1570 *leg1570()override{return nullptr;}
 CabinPlayerChain1574 *chain1574()override{return nullptr;}
 bool synchronousModelPass(CabinPlayerControlState &,Common::String &)override;
 bool reposeWithoutClock(CabinPlayerControlState &,Common::String &)override;
 bool verticalCacheMove681070(CabinPlayerControlState &,float,Common::String &)override;
public:
 explicit PoolNativeOwner(ProbeEngine &);
 ~PoolNativeOwner();
 bool load(const ProgressState &,uint sourceContext=0);
 bool loadWaterfall(const ProgressState &,uint sourceContext);
 bool use(uint item);
 bool interact();
 bool update(uint32 elapsed);
 bool busy()const{return _phase!=0||_climbing||_platformActive||_arrivalEvent;}
 int currentLadder()const;
 int currentPlatform()const;
 const SceneMesh &enemyCollision()const{return _enemyCollision;}
 uint sourceCut(uint cut)const;
 void drawWater(Graphics::Surface &,const RoomProjection &,Common::Array<float> &);
 void draw(Graphics::Surface &,const RoomProjection &,Common::Array<float> &,const ActorFlash &);
};
} }
#endif
