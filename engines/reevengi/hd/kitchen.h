/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_KITCHEN_H
#define REEVENGI_HD_KITCHEN_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/sourcecurve.h"
#include "engines/reevengi/hd/ambientinsect.h"
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi { namespace HD {
struct KitchenInsect {AmbientControl control;Common::Array<Math::Vector3d> pose,normals;};
struct KitchenScene {
 bool loaded=false,lowering=false,question=false,returningElevator=false,travelFromKitchen=false,failed=false;
 EnemyActor pendingActor;bool actorPending=false,ambientPost[2]={};
 uint phase=0;float wait=0,playerFrame=0,ambientWait[2]={};
 float elevatorY=500;
 SceneActorModel elevator,insect;
 Common::Array<Math::Vector3d> elevatorPose,elevatorNormals;
 Common::Array<KitchenInsect> insects;
 SourceScalarCurve curve;
 bool busy()const{return lowering || phase!=0;}
};
bool kitchenAmbushContact(const RoomEvent&,const Math::Vector3d&);
bool kitchenEncounterDone(const ProgressState &p);
bool loadKitchenScene(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &progress,
 bool fromElevator,KitchenScene &scene,Common::String &error);
bool beginKitchenLowering(KitchenScene &scene,Common::String &error);
bool advanceKitchenLowering(KitchenScene &scene,float units,Common::String &error);
} }
#endif
