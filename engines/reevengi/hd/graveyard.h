/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_GRAVEYARD_H
#define REEVENGI_HD_GRAVEYARD_H
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/material.h"
#include "engines/reevengi/hd/geometry.h"
#include "engines/reevengi/hd/animation.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/roomcollision.h"
namespace Reevengi {
namespace HD {
struct TombOpening {
	uint phase=0, slot=0;
	float wait=0, z=-2588.150146484375f;
	bool opened=false, collisionChanged=false;
	bool active() const { return phase!=0; }
	bool arrowVisible() const { return opened || phase>=2; }
};
struct TombStep { bool inserted=false, sliding=false, collision=false, finished=false; };
bool beginTombOpening(TombOpening &state, const ProgressState &progress, uint slot);
bool advanceTombOpening(TombOpening &state, uint elapsed, TombStep &step);
bool commitTombOpening(const TombOpening &state, ProgressState &progress);
struct CryptMaskProfile {
 uint item, bit, useArea, inspectArea, cut, message;
 Math::Vector3d position;
 float yaw;
};
const CryptMaskProfile *cryptMaskProfile(uint item);
uint cryptMaskCount(const ProgressState &progress);
bool placeCryptMask(ProgressState &progress,uint slot);
bool configureCryptMaskEvents(Common::Array<RoomEvent> &events,const ProgressState &progress,Common::String &error);
struct CryptMaskSequence {
 uint pending=0, item=0, phase=0, stage=0, returnCut=0;
 int inspectReturn=-1;
 float time=0, frame=0;
 bool active() const { return phase!=0; }
};
struct GraveyardObject {
	Common::String resource;
	uint32 lightGroup=0;
	SceneMesh mesh;
	Common::Array<SceneMaterial> materials;
	Common::Array<SceneTexture> textures;
};
struct CryptChainSegment { Common::Array<Math::Vector3d> pose,normals; };
struct CryptSuspension {
 bool initialized=false;
 uint stage=0;
 float clock=0,spacing[4]={};
 Math::Vector3d attachment[4],nodes[4][10],previous[4][10],velocity[4][10];
 CryptChainSegment segments[4][9];
};
struct GraveyardScene {
	bool loaded=false;
	TombOpening tomb;
	uint barrierVertexStart=0, barrierTriangleStart=0;
	GraveyardObject monument, arrow, crypt, stairs, bookStand, coffin, masks[4];
 Common::SharedPtr<SbcCollision> gateCollision;
 uint gateProxy=~0U,gateVertexStart=0,gateTriangleStart=0;
 bool gateClosed=false;
 GraveyardObject gate;
 Common::Array<Math::Vector3d> gatePose,gateNormals;
 GraveyardObject chainLink;
 CryptSuspension suspension;
 CryptMaskSequence mask;
 uint bossPhase=0;float bossFrame=0;bool bossRewardQuestion=false;
 bool bossBusy() const { return bossPhase==1 || bossPhase==2; }
 Common::Array<PlayerBone> coffinBones;
 Common::Array<MotionClip> coffinMotions;
 Common::Array<Math::Vector3d> coffinPose,coffinNormals;
 Math::Vector3d coffinPosition;
};
bool poseCryptCoffin(GraveyardScene &scene,uint stage,float frame,Common::String &error);
bool setCryptGate(GraveyardScene &scene,SceneMesh &collision,RoomCollisionScene &registry,bool closed,Common::String &error);
bool updateCryptChains(GraveyardScene &scene,float units,Common::String &error);
} // namespace HD
} // namespace Reevengi
#endif
