/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_BATHROOM_H
#define REEVENGI_HD_BATHROOM_H
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/cupboard.h"
#include "engines/reevengi/hd/roomcollision.h"
namespace Reevengi { namespace HD {
struct RoomGeometryScene;
struct BathroomAmbushRoom {
 bool loaded=false,entry=false;
 uint phase=0,cues=0,proxy=~0U;
 float wait=0;
 CupboardState control;
 Common::SharedPtr<SbcCollision> auxiliary[2]; // r1092_no / r1092_em, owned across registry queries.
 SceneMesh playerCollision;
 SceneMesh enemyCollision[2];
};
bool loadBathroomAmbushRoom(Common::SeekableReadStream &file,const ArcIndex &archive,
 const SceneMesh &base,RoomGeometryScene &geometry,RoomCollisionScene &registry,
 BathroomAmbushRoom &room,Common::String &error);
bool setBathroomAmbushCollision(const BathroomAmbushRoom &room,RoomCollisionScene &registry,bool entering);
uint bathroomScreen(uint cut,bool drained);
bool configureBathroomEvents(Common::Array<RoomEvent> &events,bool drained,Common::String &error);
bool configureBathroomDoors(Common::Array<RoomDoor> &doors,const Math::Vector3d &arrival,Common::String &error);
} }
#endif
