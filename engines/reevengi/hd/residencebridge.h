/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCEBRIDGE_H
#define REEVENGI_HD_RESIDENCEBRIDGE_H
#include "engines/reevengi/hd/nativeplayerpush.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
class ProbeEngine;
class ResidenceBookcase;
class Residence40dOwner final:public PlayerPushAnchorHost {
 ProbeEngine &_e;
 NativePlayerPush _push;
 PlayerPushAnchorTarget _targets[3];
 int _droppingCrate=-1;
 float _dropFrame=0;
 bool _pendingClimbUp=false,_failed=false,_playerPrepared=false,_auxBound=false;
 bool eligible(uint32 elapsed)const;
 bool applyBridgePositions(const CampaignFlags &flags,bool animateNewest=false);
 bool checkCrateDrop();
public:
 explicit Residence40dOwner(ProbeEngine &e):_e(e),_push(e,*this){}
 ~Residence40dOwner()override;
 bool load(const ProgressState &p,uint prevStage,uint prevRoom,bool restoring);
 bool beforePlayer(uint32 elapsed);
 bool afterPlayer(uint32 elapsed);
 bool update(uint32 elapsed);
 bool interact();
 bool dialog(bool accept);
 bool busy()const{return _push.active()||_droppingCrate>=0||_pendingClimbUp;}
 bool choicePending()const{return _pendingClimbUp;}
 bool failed()const{return _failed;}
 bool resolvePushTarget(uint32,uint32,PlayerPushAnchorTarget*&)override;
 bool pushTargetYaw(const PlayerPushAnchorTarget&,float&)override;
 bool pushTargetSinCos(float,float&,float&)override;
 bool beginPushAnchorFilter()override{return false;}
 bool pushAnchorSphere(const Math::Vector3d&,bool&)override{return false;}
 bool pushAnchorBlocked(PlayerPushState&)override{return false;}
 bool endPushAnchorFilter()override{return false;}
};
} }
#endif
