/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_ROOMGEOMETRY_H
#define REEVENGI_HD_ROOMGEOMETRY_H
#include "engines/reevengi/hd/scene.h"
#include "common/ptr.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/lightuniform.h"
namespace Reevengi { namespace HD {
struct ProgressState;
struct RoomDoor;
struct RoomCamera;
struct RoomDoorGeometryProfile {uint model=0;Math::Vector3d position;float yaw=0;};
void roomDoorGeometryProfiles(uint stage,uint room,const ProgressState *progress,Common::Array<RoomDoorGeometryProfile> &profiles);
void recordCorridorDoorEntry(uint previousStage,uint previousRoom,ProgressState &progress);
bool configureCorridorDoors(uint stage,uint room,const ProgressState &progress,Common::Array<RoomDoor> &doors,Common::String &error);
void restoreCorridorDoorSide(ProgressState &progress);
uint corridorDoorView(uint cut,bool replacement);
void configureDoorCameraDepth(uint stage,uint room,const ProgressState &progress,Common::Array<RoomCamera> &cameras);
struct RoomGeometryView {
	Common::SharedPtr<SceneActorModel> model;
	uint motion=0;
	uint32 lightGroup=0;
};
struct RoomGeometryObject {
	uint unit=0;
	Common::Array<RoomGeometryView> views;
	Common::Array<MotionClip> motions;
	Common::Array<SceneMaterial> materials;
	Common::Array<SceneTexture> textures;
	// Retained local door asset; the posed views remain world-space. Only
	// moving scripted leaves leave the backdrop cache and draw per frame.
	Common::SharedPtr<SceneActorModel> doorSource;
	Common::Array<MotionClip> doorMotions;
	RoomDoorGeometryProfile door;
	uint doorMotion=0;
	float doorFrame=0;
	bool dynamicDoor=false;
};
struct RoomGeometryLight {
	uint32 unit=0,kind=0,group=0,parentUnit=0,parentBone=~0U;
	float shadowWeight[2]={};
	byte shadowAssigned=0;
	bool enabled=true;
	Math::Vector3d color,reverse,direction,position;
	float start=100,end=3000;
	float cone=30,spread=10; // Original spot-light constructor defaults.
};
struct RoomShadowProperty {
	Common::String name;
	SceneLightProperty value;
};
struct RoomGeometryShadow {
	uint unit=0;
	uint32 kind=0;
	Common::Array<RoomShadowProperty> properties;
	Common::Array<Common::String> unsupported;
};
// Authored controller state only. GPU target allocation, casting, filtering
// and compositing require the original render-pass lifecycle separately.
bool decodeRoomShadows(const SceneTimeline &timeline,uint cuts,
	Common::Array<Common::Array<RoomGeometryShadow>> &shadows,Common::String &error);
struct RoomGeometryScene {
	Common::Array<RoomGeometryObject> objects;
	Common::Array<Common::Array<RoomGeometryLight> > lights;
	Common::Array<Common::Array<RoomGeometryShadow> > shadows;
	float frame=0;
	bool loaded=false,bakedObjects=false;
};
// Prepared once per draw; parent transforms and light groups are resolved
// before the rasterizer samples the original diffuse SH at surface points.
struct RoomDiffuseLighting {
	ShaderSHCoefficients ambient;
	Common::Array<RoomGeometryLight> points;
	Common::Array<RoomGeometryLight> specular; // Original direct-light directions retained for opt-in gloss.
};
bool prepareRoomDiffuseLighting(const RoomGeometryScene &scene,uint cut,uint32 group,RoomDiffuseLighting &lighting,Common::String &error,bool retainSpecular=false);
Math::Vector3d sampleRoomDiffuseLighting(const RoomDiffuseLighting &lighting,const Math::Vector3d &position,const Math::Vector3d &normal);
// Shared authored lighting for baked-background rooms and realtime scenery.
bool decodeRoomLights(const SceneTimeline &timeline,uint cuts,
	Common::Array<Common::Array<RoomGeometryLight>> &lights,Common::String &error);
bool loadRoomGeometry(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,uint cuts,RoomGeometryScene &scene,Common::String &error,const ProgressState *progress=nullptr);
bool appendRoomDoorGeometry(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,uint cuts,const ProgressState *progress,RoomGeometryScene &scene,Common::String &error);
bool poseRoomDoorGeometry(RoomGeometryScene &scene,uint model,uint motion,float frame,bool dynamic,Common::String &error);
uint32 roomGeometryBackdropKey(const RoomGeometryScene &scene);
bool compositeRoomGeometryBackdrop(const RoomGeometryScene &scene,uint cut,const RoomCamera &camera,Graphics::Surface &image,Common::Array<float> &depth,Common::String &error,const ActorFlash *flash=nullptr);
// Worker bands retain full projection, draw order, colour and depth. One worker
// remains the portable reference; the macOS native renderer may request up to6.
bool renderRoomGeometry(const RoomGeometryScene &scene,uint cut,bool animated,Graphics::Surface &image,const RoomProjection &projection,Common::Array<float> &depth,Common::String &error,const ActorFlash *flash=nullptr,uint rasterWorkers=1);
void drawRoomModelBanded(Graphics::Surface &,const SceneActorModel &,const RoomProjection &,const Math::Vector3d &position,float yaw,
	Common::Array<float> &depth,const Common::Array<Math::Vector3d> &pose,const Common::Array<Math::Vector3d> &normals,
	const RoomDiffuseLighting &,const ActorFlash &,uint rasterWorkers=6);
bool renderRoomGeometryBackdrop(const RoomGeometryScene &scene,uint cut,const RoomCamera &camera,Graphics::Surface &image,Common::Array<float> &depth,Common::String &error);
bool roomGeometryVertexLighting(const RoomGeometryScene &scene,uint cut,const Common::Array<Math::Vector3d> &positions,
	const Common::Array<Math::Vector3d> &normals,uint32 group,Common::Array<Math::Vector3d> &colors,Common::String &error);
} }
#endif
