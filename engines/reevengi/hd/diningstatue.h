/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_DININGSTATUE_H
#define REEVENGI_HD_DININGSTATUE_H
#include "engines/reevengi/hd/piano.h"
namespace Reevengi { namespace HD {
struct DiningStatueScene {
 bool loaded=false,upper=false,visible=false,falling=false;
 uint returnCut=0;
 float frame=0;
 Math::Vector3d position=Math::Vector3d(130,400,250);
 SceneActorModel object;
 Common::Array<MotionClip> motions;
 Common::Array<Math::Vector3d> pose,normals;
 SceneActorRoot root;
 SceneActorTransform transform;
 ShelfPushState pushing;
 SceneMesh baseCollision;
 // Room initializer 4adec0 registers auxiliary SBC resources 0/4/5.
 // The actor ledge barrier is separate from the statue's push sweep.
 SceneMesh ledgeBarrier,eastBarrier,westBarrier;
 bool westBarrierActive=true;
};
ShelfBody diningStatueBody();
bool loadDiningStatue(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &progress,DiningStatueScene &scene,Common::String &error);
bool buildDiningStatueCollision(const DiningStatueScene &scene,SceneMesh &collision,const Math::Vector3d *position=nullptr);
} }
#endif
