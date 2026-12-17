/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCE402_H
#define REEVENGI_HD_RESIDENCE402_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
typedef void *Residence402Actor;
enum Residence402Operation {
 kBathSharedDispatch,kBathPauseWords,kBathCampaignRead,kBathCampaignSet,
 kBathRoomWordRead,kBathRoomWordWrite,kBathIdentity,kBathCameraMode,
 kBathCurrentCut,kBathAevEnabled,kBathRegister,kBathSpawn,kBathBindEnemy,
 kBathPickup,kBathBindItem,kBathQueue,kBathRemove,kBathRandom,
 kBathEnemy,kBathEnemyBits,kBathContextSet,kBathContextClear,kBathContextTest,
 kBathGlobalBit,kBathPresentation,kBathMessage,kBathMessageSettled,kBathChoice,
 kBathSelectCamera,kBathCameraNotify,kBathCameraSettled,kBathPlayer,kBathPlayerResume,
 kBathSound,kBathCameraPosition,kBathCameraPositionWrite,kBathFade,kBathMusic,kBathSoundWord,kBathStartTask
};
struct Residence402Call {
 Residence402Operation operation;Residence402Actor actor=nullptr;
 uint32 sourceEvent=0,a=0,b=0,c=0,d=0,e=0;float x=0;Math::Vector3d p;
 explicit Residence402Call(Residence402Operation op):operation(op){}
};
struct Residence402Reply {Residence402Actor actor=nullptr;uint32 a=0,b=0;Math::Vector3d p;};
class Residence402Host {public:virtual ~Residence402Host(){};virtual bool call(const Residence402Call &,Residence402Reply &)=0;};
// Mandatory source service boundaries, including nullable actor allocation.
// RoomWord is +66C (a=0) or +668 (a=1), not a campaign bit.
// Identity=originalCBDb40 ID530/count1. Spawn=4E9EE0(pattern,arg1,arg2,arg3), all four source arguments.
// Pickup=481CB0(item110,qty1,col340,AEV0,flags18), relative C2B634/C49094.
// CameraMode=4F4D30's C4/current-camera flags400/800; not water visibility.
// CameraPosition is managerA0..A8, write is4F4FA0(float XYZ,W2.9).
// Fade=4F9B50(20,D009B0,D009B0 or zero,0), a=0/1 selects second D009B0/zero.
// Context uses actual event124 source context, bit0 /6AF430/3C0/060.
// GlobalBit(a=word2C/30,b=bit,c=set); presentation4F1AB0/BB0 selector0/1.
// Queue=48D9C0; StartTask=46BFA0, retaining their distinct room owners.
// Camera waits and message waits are real owner completion, never timer surrogates.
enum Residence402Wait {kBathNoWait,kBathTimerWait,kBathCameraWait,kBathMessageWait};
struct Residence402Task {
 uint32 event=0,phase=0;Residence402Wait wait=kBathNoWait;
 float remaining=0,cameraFloor=0;bool initialized=false,removed=false,refused=false;
};
struct Residence402Room {bool initialized=false,refused=false;};
bool initializeResidence402Room(Residence402Room &,Residence402Host *);
bool initializeResidence402Task(uint32,Residence402Task &,Residence402Host *);
// Original normalized30Hz units, wait overshoot discarded exactly as6AF170.
// Task103 is the original462C70 no-op, not an invented remove/completion.
bool advanceResidence402Task(Residence402Task &,float,Residence402Host *);
} }
#endif
