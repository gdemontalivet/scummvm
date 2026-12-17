/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CROW_H
#define REEVENGI_HD_CROW_H
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/crowflight.h"
#include "engines/reevengi/hd/crowtarget.h"
#include "engines/reevengi/hd/crowroute.h"
namespace Reevengi { namespace HD {
struct CrowIdle {
 uint token=0,choice=0,motion=0;
 float frame=0;
 bool choose=true;
};
// Source581900 and5809b0: r112 selects the peaceful, perched body part2;
// its sequential one-based actor token offsets a wrapping random choice.
bool initializeCrowIdle(uint token,CampaignRandom &random,CrowIdle &state,CrowFlight *flight=nullptr);
bool advanceCrowIdle(CrowIdle &state,const Common::Array<MotionClip> &motions,
 const Common::Array<Common::Array<EnemyModel::Signal>> &signals,float units,
 CampaignRandom &random,bool &call);
bool stairHallCrowsAvailable(uint stage,uint room,const ProgressState &progress);
struct CrowPlacementProfile {
 uint pattern=0,first=0,count=0,identityBase=0;
 bool raised=false,relocated=false;
 float height=0;
};
bool crowPlacementProfile(uint stage,uint room,const ProgressState &progress,CrowPlacementProfile &profile);
Math::Vector3d crowPerchPosition(const CrowPlacementProfile &profile,uint slot,const EnemySpawn &spawn);
struct CrowBird { EnemyActor actor;CrowIdle idle;CrowFlight flight;CrowLift lift;CrowFlightControl flightControl;CrowHeightState height;CrowRouteState routing;uint part=2;float playback=1,blendFrames=0; };
bool advanceCrowLiftPresentation(CrowBird &bird,const EnemyModel &model,float units,CampaignRandom &random,bool &flap,bool &startedFlight);
bool advanceCrowGalleryPresentation(CrowBird &bird,const EnemyModel &model,const Math::Vector3d &resolvedTarget,float pitch,const Math::Vector3d &collision,float units);
bool advanceCrowTargetPresentation(CrowBird &bird,const EnemyModel &model,uint room,bool galleryOpened,const Math::Vector3d &routePoint,const Math::Vector3d &playerFeet,const Math::Vector3d &playerJoint,float floorHeight,float pitch,const Math::Vector3d &collision,float units);
bool advanceCrowRoutedPresentation(CrowBird &bird,const EnemyModel &model,const RouteGraph &graph,CrowRouteQueries &queries,const CrowRouteFilter &filter,uint room,bool galleryOpened,const Math::Vector3d &playerFeet,const Math::Vector3d &playerJoint,float floorHeight,float pitch,const Math::Vector3d &collision,float units);
struct CrowScene {
 bool loaded=false;
 EnemyModel model;
 Common::Array<CrowBird> birds;
 float callCooldown=0;
};
} }
#endif
