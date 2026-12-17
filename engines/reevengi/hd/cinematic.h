/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_CINEMATIC_H
#define REEVENGI_HD_CINEMATIC_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/modeluniform.h"
#include "engines/reevengi/hd/backdrop.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/sound.h"
#include "engines/reevengi/hd/lighting.h"
namespace Reevengi {
namespace HD {
struct CinematicChoice {
	uint frame=0;
	Common::String fallback;
	bool answered=false,accepted=false,verifyAccept=true;
};
struct CinematicActorAsset {
	SceneActorModel model;
	Common::Array<MotionClip> motions;
	uint clipTrack=~0U,frameTrack=~0U,speedTrack=~0U;
	uint drawTrack=~0U,positionTrack=~0U;
};
struct CinematicScreen {
	uint32 stage=0,room=0,cut=0;
	CutScreenParams params;
	Common::Array<byte> rgba;
	Common::Array<byte> alternateRgba; // Retained paired layer; initial source blend is zero.
	Common::Array<float> depth;
};
struct CinematicDefinition {
	Common::String name;
	SceneTimeline timeline;
	Common::Array<CinematicActorAsset> actors;
	Common::Array<CameraMotion> cameras;
	Common::Array<CinematicScreen> screens;
	EventAudioDefinition audio;
	Common::Array<EventMessageCue> cues;
	Common::Array<GameMessage> messages;
	Common::Array<Common::String> unhandledUnits;
	Common::Array<SceneLightBinding> lights;
	uint blendTrack=~0U;
	uint stageTrack=~0U,roomTrack=~0U,cutTrack=~0U;
	uint cameraClipTrack=~0U,cameraFrameTrack=~0U,cameraSpeedTrack=~0U,nearTrack=~0U,farTrack=~0U;
};
struct CinematicActorPose {
	uint32 clip=0xffff;
	float frame=0,speed=1;
	bool rebind=false;
	bool visible=true;
	SceneActorRoot root;
	SceneActorTransform transform;
	Common::Array<Math::Vector3d> vertices,normals,tangents;
	ModelJointRows jointRows; // Model-space rows; transform remains separate.
};
struct CinematicState {
	Math::Vector4d backgroundBlend;
	Common::String name;
	uint32 stage=~0U,room=~0U,cut=~0U,cameraClip=0;
	uint screen=~0U;
	float cameraFrame=0,cameraSpeed=1,nearPlane=0,farPlane=0;
	RoomCamera camera={};
	Common::Array<CinematicActorPose> actors;
	Common::Array<SceneLightValues> lights;
};
// Supported execution subset: constant character/model/motion resources,
// ordinary slot-zero actors with SDL-driven frames and zero automatic speed,
// one motion camera and preloaded static screens at the initial zero blend. Unsupported
// gameplay callbacks/actor controls refuse; visual effect units and their
// Finish callbacks, plus controller-vibration requests, remain listed without
// execution. Animated scenery is evaluated through the actor bindings.
bool loadCinematicDefinition(const Common::Path &game,const Common::String &name,uint character,uint costume,
	CinematicDefinition &scene,Common::String &error);
bool beginCinematic(const CinematicDefinition &scene,CinematicState &state,Common::String &error);
// Preserve the original phases: properties, controller messages/audio, then
// actor/camera movement. No wall clock, sound call or story flag is hidden here.
bool applyCinematicProperties(const CinematicDefinition &scene,const SceneTimelineEvaluation &evaluation,
	CinematicState &state,Common::String &error);
bool updateCinematicModels(const CinematicDefinition &scene,CinematicState &state,Common::String &error);
struct RoomDiffuseLighting;
bool cinematicActorLighting(const CinematicActorAsset &asset,const CinematicActorPose &pose,const RoomDiffuseLighting &sceneLight,RoomDiffuseLighting &lighting,Common::String &error);
bool cinematicDiffuseLighting(const CinematicDefinition &scene,const CinematicState &state,RoomDiffuseLighting &lighting,Common::String &error);
bool renderCinematic(const CinematicDefinition &scene,const CinematicState &state,Graphics::Surface &image,
	bool actorsOnly,Common::Array<float> *depth,Common::String &error);
} // namespace HD
} // namespace Reevengi
#endif
