/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LIBRARYYAWNSCENE_H
#define REEVENGI_HD_LIBRARYYAWNSCENE_H
#include "common/ptr.h"
#include "engines/reevengi/hd/libraryyawn.h"
#include "engines/reevengi/hd/playerclimb.h"
#include "engines/reevengi/hd/routeactorregistry.h"
#include "engines/reevengi/hd/routeactorbox.h"
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/motionassignment.h"
namespace Reevengi { namespace HD {
// Actual category6/slot0 owners. Bodies are source non-box bodies, never
// bounds inferred from the rendered meshes. Shared lifetimes keep registry
// body pointers stable while source item slots are replaced or invalidated.
struct LibraryYawnProp {
 uint32 identity=0,queryFlags=0x2a2;
 uint selector=0,item=0,model=0,slot=~0U;
 uint collected=~0U,event=~0U;
 bool registered=false,removed=false;
 Math::Vector3d position,euler;
 RouteActorBox body;
 Common::Array<Math::Vector3d> pose,normals;
 MotionControllerState controller;
 MotionControllerModel modelOwner;
 MotionAssignmentState assignments[3];
};
struct LibraryYawnEffect {
 LibraryYawnHandle handle;
 uint provision=0;
 uint32 ownerIdentity=0,ownerSlot=0;
 bool active=false,retained=false;
};
struct LibraryYawnQueuedTask {LibraryYawnTask state;uint32 birth=0;};
struct LibraryYawnNative {
 LibraryYawnRoomState room;
 LibraryYawnTask tasks[7]; //100..106;101 has no library handler.
 bool taskActive[7]{},callback105=false,callback106=false,stageBound=false;
 uint32 taskBirth[7]{},cutMap[19]{},room668=0,room68c=0,globalE478c=0;
 uint32 nextPropSerial=0,effectSerial=0;
 uint32 taskTicks=0,climbTicks=0,descents=0,ascents=0,movieCompletions=0;
 uint32 ceilingSounds=0,propCreates=0,propRemovals=0,rewardCreates=0;
 bool hud=true,presentation=true,climbing=false;
 bool roomModalNotification=false; // Actual4E4390(4,value), distinct from camera7.
 uint32 manualInspections=0,manualModalCompletions=0;
 float fadeLevel=1,fadeFrom=1,fadeTarget=1,fadeDuration=0,fadeElapsed=0;
 Math::Vector3d room3c0,room3d0;
 PlayerClimbState climb;
 RouteActorRegistry routes;
 SceneActorModel models[4]; //ido084,ido157,i092p,i034p (actual archive assets).
 Common::Array<Common::SharedPtr<LibraryYawnProp> > props;
 LibraryYawnActor items[8]{};
 Common::Array<byte> effectResources[4];
 Common::Array<LibraryYawnEffect> effects;
 Common::Array<Common::SharedPtr<LibraryYawnQueuedTask> > extraTasks;
 //4B5CD0/489690 publishes this concrete room-script owner to task+124.
 // Its trailing source188/18C pair is shared by every104 phase.
 LibraryYawnHandle retainedEffect;
 LibraryYawnNative(){for(uint i=0;i<19;++i)cutMap[i]=i;}
};
} }
#endif
