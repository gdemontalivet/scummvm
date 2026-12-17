/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_PLAYERPUSH_H
#define REEVENGI_HD_PLAYERPUSH_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
enum PlayerPushOperation {kPushController,kPushRootMatrix,kPushMotion,kPushYawRead,kPushYawWrite,
 kPushMotionComplete,kPushFrameRead,kPushFrameCrossed,kPushSoundStart,kPushSoundStop,kPushVibration,kPushAnchor};
struct PlayerPushState {
 uint32 primary=1,action=0,phase=0,parameter=1,direction=0,category=0,identity=0,input=0;
 Math::Vector3d position,bodyOffset,motionScale=Math::Vector3d(1,1,1);
 float positionW=0,motionScaleW=0;bool refused=false;
};
struct PlayerPushCall {
 PlayerPushOperation operation;uint32 a=0,b=0,c=0,d=0;float x=0;
 explicit PlayerPushCall(PlayerPushOperation op):operation(op){}
};
struct PlayerPushReply {uint32 a=0;float x=0,matrix[16]={};};
class PlayerPushHost {public:virtual ~PlayerPushHost(){};
 // Callbacks consume the CURRENT state and own the actual current player,
 // motion reader, actor registry, sound instance and body queries. Refusal
 // is fatal to this update; no success/clear-contact defaults are supplied.
 virtual bool pushCall(PlayerPushState &,const PlayerPushCall &,PlayerPushReply &)=0;
};
// Original6A5340/6A4960, including the restricted release admission.
bool requestOriginalPlayerPush(PlayerPushState &,uint32 direction,uint32 category,uint32 identity,PlayerPushHost &);
bool releaseOriginalPlayerPush(PlayerPushState &,PlayerPushHost &);
// Original action7 callbacks6A3910/3A00/3AE0/3B30/3BE0/3C10.
// Does NOT advance the model clock. Root motion and physical world publication
// must run once in the caller's original model phase. Anchor is6A3CB0, not an
// immediate snap to a guessed distance from a rendering bounding box.
bool advanceOriginalPlayerPush(PlayerPushState &,uint32 stage,uint32 room,PlayerPushHost &);
} }
#endif
