/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_GALLERY_H
#define REEVENGI_HD_GALLERY_H
#include "engines/reevengi/hd/roomgeometry.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
// Original event-local context bits1..6. Unsolved entry resets all six;
// only the final wall-opening flag1/147 belongs to the saved campaign.
uint galleryColor(uint switches,uint picture);
uint galleryPictureModel(uint picture,uint color);
bool toggleGallerySwitch(uint &switches,uint picture,bool back);
bool gallerySolution(uint switches);
uint galleryScreen(uint camera,bool open);
Math::Vector3d galleryPicturePosition(uint picture);
Math::Vector3d galleryLightColor(uint switches,uint picture);
bool configureGalleryEvents(Common::Array<RoomEvent> &events,bool open,Common::String &error);
struct GalleryScene {
 bool loaded=false,opened=false,moving=false,soundStarted=false,barrierRemoved=false;
 uint switches=0x7e,dialog=0,returnCut=0;bool back=false;
 float time=0,velocity=-.075f,wallY=100;
 SceneActorModel pictures[3][4],wall;
 SceneMesh baseCollision,barrier;
};
bool loadGallery(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,
 const ProgressState &progress,GalleryScene &scene,Common::String &error);
bool buildGalleryCollision(const GalleryScene &scene,SceneMesh &collision);
void configureGalleryLights(const GalleryScene &scene,RoomGeometryScene &geometry);
} }
#endif
