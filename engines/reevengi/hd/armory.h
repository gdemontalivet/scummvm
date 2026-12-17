/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_ARMORY_H
#define REEVENGI_HD_ARMORY_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/push.h"
namespace Reevengi { namespace HD {
uint armoryPushResult(uint mask,uint knight);
Math::Vector3d armoryKnightPosition(uint knight,bool in);
ShelfBody armoryKnightBody(uint knight);
uint armoryKnightContact(uint knight,const Math::Vector3d &position,const Math::Vector3d &feet,float yaw);
bool configureArmoryEvents(Common::Array<RoomEvent> &events,uint mask,bool solved,bool collected,bool gas,Common::String &error);
struct ArmoryScene {
 bool loaded=false,solved=false,gas=false,cue=false;
 uint mask=0,action=0,dialog=0,returnCut=0;int selected=-1;
 float time=0,gasTime=0,nextGasHit=70;
 Math::Vector3d positions[4],targets[4];float frames[4]={};
 ShelfPushState pushing;
 SceneActorModel knights[4],grate;
 Common::Array<MotionClip> motions[4];
 Common::Array<Math::Vector3d> pose[4],normals[4],gratePose,grateNormals;
 SceneMesh baseCollision;
 Math::Vector3d gratePosition=Math::Vector3d(-378.51101685f,127.41999817f,-46);
};
bool loadArmory(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &p,ArmoryScene &scene,Common::String &error);
bool poseArmory(ArmoryScene &scene,Common::String &error);
bool buildArmoryCollision(const ArmoryScene &scene,SceneMesh &collision);
// Jewelry Box103's four examination faces, source55b640 with zero roll.
// -2 is the sun/moon plate; -1 is an oblique side without an action.
int jewelryBoxFace(float pitch,float yaw);
bool openJewelryBox(ProgressState &progress,uint slot,uint buttons);
} }
#endif
