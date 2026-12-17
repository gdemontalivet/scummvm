/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ROOFEDPASSAGE_H
#define REEVENGI_HD_ROOFEDPASSAGE_H
#include "engines/reevengi/hd/roofedpassageassets.h"
#include "engines/reevengi/hd/socketr11a.h"
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi { namespace HD {
struct RoofedPassageAmbient {
 uint32 type=0;Math::Vector3d position;float w=0;
 // Original actor requests retain their lifetime even while their separate
 // visual controller is unavailable. No gameplay outcome depends on them.
 bool visualControllerBound=false;
};
struct RoofedPassageScene {
 bool loaded=false,failed=false,initializing=false;
 SocketR11aRoomState room;
 SocketR11aTask tasks[11];bool active[11]={};
 uint32 callbacks[4]={};
 RoofedPassageDisplayAssets display;
 Math::Vector3d displayPosition,displayEuler,dogSoundPosition;
 Common::Array<Math::Vector3d> displayPose,displayNormals;
 uint32 displayQuery=2,usedItem=0,global30=0,global34=0,global2c=32;
 uint32 sourcePrevious=0,requestedCamera=0;
 bool cameraWaiting=false,playerPresentation=true,otherPresentation=true;
 bool pickupUiActive=false,pickupUiOpened=false,pickupUiSettled=false;
 uint32 pickupAreaMode=0;
 float fadeRemaining=0;
 uint32 playerQuery=0,enemyQuery=0;
 uint32 playerHandle=0,enemyHandle=0,dogSource=0;
 bool enemyBound=false;
 bool scenePrepared=false,sceneCompleted=false;
 uint32 sceneReturnCamera=0,sceneCompletions=0;
 EnemyModel dogModel;EnemySpawn dogSpawn;
 Common::Array<RoofedPassageAmbient> ambient;
 uint32 nativeTicks=0,controllerResets=0,placedSounds=0,unlockSounds=0,removedSounds=0,dogSounds=0;
};
} }
#endif
