/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOVABLEPUSHSOURCE_H
#define REEVENGI_HD_MOVABLEPUSHSOURCE_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
// Original movable-body controller services, not a replacement for the player/actor query
// registry. The host must supply the actual contact/version and query owners.
struct MovablePushBox {
 Math::Vector3d center;
 float halfX=0,halfZ=0,halfY=0;
};
MovablePushBox originalR20cStatueBox(); // 66D520 ->46FC30, argument orderX/Z/Y.
// Original66FD90/66FF50 constructors. Invalid types preserve the output.
bool originalResidenceBookcaseBox(uint32 factoryType,MovablePushBox &box);
struct MovablePushPlayer {
 bool present=true;
 uint32 controller=1,action=1,busyState=0,input=0;
 float busyClock=0,yaw=0;
 Math::Vector3d position;
 uint32 contactDirection=0,contactCategory=0;
 int16 contactVersion=0;
};
struct MovablePushActor {
 Math::Vector3d position;
 float positionW=0,units=0,dwell=0;
 uint32 flags=0,controller=1,direction=0,category=0,identity=0;
};
enum MovableControllerDispatch {kMovableNoDispatch,kMovableAdmission,kMovablePushing};
struct MovableControllerPreparation {
 Math::Vector3d queryPreviousPosition;float queryPreviousW=0;
 MovableControllerDispatch dispatch=kMovableNoDispatch;
};
// Original68DEC0: actual PRECEDING68DE90 snapshot1480..88 is mandatory.
//681410 calls this controller BEFORE68DE90 overwrites1480 for the next pass.
//Detect externally moved/deferred roots, publish10B0 and choose the callback.
//Does not replace the independent physics owner or run a second clock.
MovableControllerPreparation prepareOriginalMovableController(MovablePushActor &actor,
 const Math::Vector3d &priorFrameSnapshot1480);
uint32 storedMovableContact(const MovablePushActor &actor,const MovablePushPlayer &player);
uint32 originalMovableYawQuadrant(float yaw); //471690: exact inclusive boundaries.
bool originalMovableLateralFacing(uint32 direction,bool playerPresent,const Math::Vector3d &transformedBoxCenter,
 const MovablePushBox &box,float actorYaw,const Math::Vector3d &playerPosition,float playerYaw); //68DFA0.
float originalMovableYawDelta(float from,float target,float step); //656FD0, not an immediate pose write.
struct MovablePushAdmissionHost {
 virtual ~MovablePushAdmissionHost(){}
 virtual bool query471c20(const MovablePushActor &actor)=0;
 virtual bool query471b10(const MovablePushActor &actor)=0;
 virtual bool lateralFacing68dfa0(uint32 direction)=0;
 virtual bool actorContacts68ccc0(uint32 direction)=0;
 //6A5130: write player1C48 and OR153C bit2; deferred, do not rotate now.
 virtual void requestPlayerYaw(float delta)=0;
 //6A5340 ->681190(1,7,0,0), including the real player controller owner.
 virtual void enterPlayerPush(uint32 direction,uint32 category,uint32 identity)=0;
};
bool originalMovableStepProbe(MovablePushActor &actor,uint32 direction,const MovablePushPlayer &player,
 uint32 stage,uint32 room,MovablePushAdmissionHost &host); //68E240, temporaryworldwrite/restoration.
void originalMovablePushAdmission(MovablePushActor &actor,const MovablePushPlayer &player,
 uint32 stage,uint32 room,MovablePushAdmissionHost &host); //68D500, actual branch/query order.
struct MovablePushSegments {
 Math::Vector3d bodyFrom,bodyTo,sceneFrom[2],sceneTo[2],center;
 float halfX=0,halfZ=0;
};
bool originalMovableContactSegments(const MovablePushActor &actor,const MovablePushBox &box,
 float sinYaw,float cosYaw,uint32 yawQuadrant,uint32 direction,MovablePushSegments &segments);
// Source68CCC0 host obligations: category4 iteration in original order;
// flags1+4,HP>0,same499740floor,lateral overlap;4712E0 is a nested whole-actor
// segment query, not a test restricted to the current outer actor. After a
// body hit, test scene ray0 then1 using originalgroup1/attr800/bucket1. Return
// false on either hit; no eligible outer actor means true with no scene ray.
// Full68CCC0 traversal and68D6E0 hand-separation/postmovement remain separate.
} }
#endif
