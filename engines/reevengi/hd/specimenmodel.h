/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_SPECIMENMODEL_H
#define REEVENGI_HD_SPECIMENMODEL_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/enemy.h"
#include "common/path.h"
namespace Reevengi { namespace HD {
struct SpecimenModel {
 uint item=0;
 SceneActorModel model;
 // Source Euler sets:0 identity,1 insect wall(-pi,-pi,+pi),
 //2 fishing display(+pi/2,+pi/2,+pi/2). Yaw is baked too.
 Common::Array<Math::Vector3d> pose[3],normals[3];
};
struct SpecimenObject {
 uint item=0,orientation=0;
 Math::Vector3d position;
};
struct SpecimenScene {
 bool loaded=false;
 SceneActorModel caseModel,fileModel;
 EnemyModel beeModel;
 Common::Array<Math::Vector3d> casePose,caseNormals,filePose,fileNormals;
 Common::Array<SpecimenModel> models;
};
// Actual4b0f60 startup locations/flags. Item0 denotes the moving case.
void specimenObjects(const ProgressState &progress,Common::Array<SpecimenObject> &objects);
// External world-model ARCs for115..118 and room-local ido031. Unknown rooms
// clear the scene; a failed supported load preserves its previous contents.
bool loadSpecimen(Common::SeekableReadStream &roomFile,const ArcIndex &roomArchive,
 const Common::Path &game,uint stage,uint room,SpecimenScene &scene,Common::String &error);
} }
#endif
