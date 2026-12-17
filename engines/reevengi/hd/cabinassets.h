/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINASSETS_H
#define REEVENGI_HD_CABINASSETS_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/enemy.h"
#include "common/path.h"
namespace Reevengi { namespace HD {
struct CabinMotionBank {
 Common::String resource;
 Common::Array<byte> sourceLmt;
 Common::Array<MotionClip> clips;
 Common::Array<MotionChannelResource> channels;
};
struct CabinChildAsset {
 // Original5B60A0: all five children use em0aa's skeleton/model, each
 // with its OWN eight-slot LMT. Shared main MSL remains separately owned.
 CabinMotionBank motions;
 uint parentJoint=0;
 Math::Vector3d localEuler,localOffset;
};
struct CabinAssets {
 bool loaded=false;
 SceneActorModel ido012,crank,familyPicture,courtyardMap;
 CabinMotionBank idoMotions;
 SceneActorModel lisa,childModel,chainModel;
 CabinMotionBank lisaMotions;
 Common::Array<Common::Array<EnemyModel::Signal> > lisaSignals;
 Common::Array<byte> sourceLisaEffect,sourceLisaMsl,sourceChainCtc,sourceChainCcl;
 CabinChildAsset children[5];
 ChainDefinition chain;
 // CTC nodes address em0af; CCL bodies address Lisa's MAIN skeleton.
 ChainBinding chainNodes;
 Common::Array<uint> parentCollisionA,parentCollisionB;
 uint chainParentJoint=22;
};
// Exact r314 room archive supplied by caller; external resources are opened
// read-only. On ANY failure, out is unchanged. This loads resource owners;
// source child controllers, pose attachment and chain simulation are separate.
bool loadCabinAssets(Common::SeekableReadStream &roomFile,const ArcIndex &roomArchive,
 const Common::Path &game,CabinAssets &out,Common::String &error);
// Read-only original-install decoder/pose/resource and failure-conservation
// proof. Does not enter a game room, create actors, play audio or touch saves.
bool verifyCabinAssets(const Common::Path &game,Common::String &error);
} }
#endif
