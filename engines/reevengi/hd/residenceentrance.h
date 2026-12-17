/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCEENTRANCE_H
#define REEVENGI_HD_RESIDENCEENTRANCE_H
#include "engines/reevengi/hd/residence400.h"
#include "engines/reevengi/hd/nativeplayerpush.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "common/ptr.h"
#include "graphics/surface.h"
namespace Reevengi { namespace HD {
class ProbeEngine;
class ResidenceBookcase;
class RoomProjection;
struct ActorFlash;
class Residence400Owner final:public Residence400Host,public PlayerPushAnchorHost {
 struct FloorTentacle {
  bool present=false,visible=false,dealtDamage=false;
  uint32 setting=4,flags1444=0,phase=0;
  uint motion=40;
  float frame=0,cooldown=0,yaw=0;
  Math::Vector3d position;
  Common::Array<Math::Vector3d> pose,normals;
 };
 ProbeEngine &_e;
 NativePlayerPush _push;
 ProgressState *_loading=nullptr;
 ProgressState _pendingProgress;
 Residence400Room _room;
 Residence400Task _tasks[5];
 bool _queued[5]={};
 uint32 _word66c=0,_pointCallbacks[4]={};
 bool _contextBits[3]={};
 void *_boundItems[4]={};
 FloorTentacle _tentacles[2];
 EnemyModel _tentacleModel;
 bool _tentacleModelLoaded=false;
 PlayerPushAnchorTarget _targets[3];
 bool _failed=false,_playerPrepared=false,_cameraMapped6To0=false;
 bool eligible(uint32 elapsed)const;
 bool startTask(uint32 event);
 bool updateTentacles(float units);
 bool crateBlocksCrack(uint index)const;
public:
 explicit Residence400Owner(ProbeEngine &e):_e(e),_push(e,*this){}
 ~Residence400Owner()override;
 bool load(const ProgressState &p);
 bool call(const Residence400Call &,Residence400Reply &)override;
 bool beforePlayer(uint32 elapsed);
 bool afterPlayer(uint32 elapsed);
 bool update(uint32 elapsed);
 void draw(Graphics::Surface &surface,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 uint mapCamera(uint cut)const{return (_cameraMapped6To0&&cut==6)?0:cut;}
 bool busy()const{return _push.active();}
 bool failed()const{return _failed;}
 uint activeTentacleCount()const;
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
