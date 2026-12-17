/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_GREENHOUSE_H
#define REEVENGI_HD_GREENHOUSE_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/effectsprite.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/gameplay.h"
namespace Reevengi { namespace HD {
struct CampaignRandom;struct PlayerDamageState;
bool applyGreenhouseTendrilHit(ProgressState &progress,PlayerDamageState &damage,CampaignRandom &random,float yaw);
struct GreenhouseSection {
 uint state=0,phase=1,motion=0;float frame=0;byte signals=0;
};
Math::Vector3d greenhouseOrigin(uint section);
float greenhouseYaw(uint section);
bool greenhousePlayerClose(uint section,const Math::Vector3d &player,bool busy);
bool advanceGreenhouseSection(GreenhouseSection &section,uint index,const Common::Array<MotionClip> &clips,
 float units,const Math::Vector3d &player,bool busy,CampaignRandom &random);
typedef RoomEffectAtlas GreenhouseWaterAtlas;
typedef RoomEffectSprite GreenhouseWaterLayer;
struct GreenhouseWater {Common::Array<GreenhouseWaterAtlas> atlases;Common::Array<GreenhouseWaterLayer> layers[4];};
bool loadGreenhouseWater(Common::SeekableReadStream &file,const ArcIndex &archive,GreenhouseWater &water,Common::String &error);
void drawGreenhouseWater(const GreenhouseWater &water,uint mode,float frame,Graphics::Surface &image,
 const RoomProjection &projection,const Common::Array<float> &depth);
// Original r10c: bank1/101 chemical,102 poisoned herbs,103 dead plant.
bool configureGreenhouseEvents(Common::Array<RoomEvent> &events,const ProgressState &progress,Common::String &error);
bool addGreenhouseChemical(ProgressState &progress,uint slot);
bool runGreenhouseValve(ProgressState &progress,bool red);
struct GreenhousePart { Common::Array<Math::Vector3d> pose,normals;Math::Vector3d tips[6]; };
struct GreenhouseScene {
 bool loaded=false;uint dialog=0,selection=0,action=0,returnCut=0;float frame=0,idle=0;
 GreenhouseSection sections[9];float leverYaw=0,leverStart=0,deathFrame=-1,herbShade=1;
 bool waterStarted=false,deathStarted=false,plantWasDead=false,herbsWereDead=false;float voiceClock=0;uint waterMode=0;float waterFrame=-1;
 GreenhouseWater water;
 struct Signal {uint frame=0;byte flags=0;};Common::Array<Common::Array<Signal> > signals;
 SceneActorModel plant,lever,chemical,wall;
 Common::Array<MotionClip> motions;
 Common::Array<GreenhousePart> parts;
 SceneMesh baseCollision,barrier;
};
bool loadGreenhouse(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &progress,GreenhouseScene &scene,Common::String &error);
bool poseGreenhouse(GreenhouseScene &scene,const ProgressState &progress,Common::String &error);
bool buildGreenhouseCollision(const GreenhouseScene &scene,const ProgressState &progress,SceneMesh &collision);
} }
#endif
