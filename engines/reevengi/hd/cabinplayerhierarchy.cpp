/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cabinplayerhierarchy.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String&e,const char*s){e=s;return false;}
bool finite(const Math::Matrix4&m){for(uint i=0;i<16;++i)if(!std::isfinite(m.getData()[i]))return false;return m(3,0)==0&&m(3,1)==0&&m(3,2)==0&&m(3,3)==1;}
bool finite(const Math::Vector3d&p){return std::isfinite(p.x())&&std::isfinite(p.y())&&std::isfinite(p.z());}
Math::Matrix4 matrix(const CabinLegMatrix&m){Math::Matrix4 out;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)out(c,r)=m.words[r*4+c];return out;}
bool owners(const CabinPlayerAssets&a,const CabinPlayerMotionRuntime&s){return a.loaded&&s.bound&&s.character==a.character&&s.weaponResource==a.weaponResource&&s.refresh.bones.size()==a.body.bones.size()&&s.jointFlags90.size()==a.body.bones.size()&&s.currentWorldCache&&s.currentWorldCache->modelClockAndHierarchyComplete&&s.currentWorldCache->physicalJoints.size()==a.body.bones.size()&&s.currentWorldCache->epoch==s.worldEpoch;}
bool skin(const SceneActorModel&a,const Common::Array<Math::Matrix4>&joints,Common::Array<Math::Vector3d>&vertices,Common::Array<Math::Vector3d>&normals){
 if(a.mesh.skin.size()!=a.mesh.vertices.size())return false;Common::Array<Math::Matrix4> matrices;
 for(uint b=0;b<joints.size();++b)matrices.push_back(joints[b]*a.bones[b].inverseBind);
 for(uint v=0;v<a.mesh.vertices.size();++v){Math::Vector3d point;const auto&influence=a.mesh.skin[v];
  for(uint w=0;w<ARRAYSIZE(influence.weight);++w){if(!influence.weight[w])continue;if(influence.bone[w]>=matrices.size())return false;auto vertex=a.mesh.vertices[v];matrices[influence.bone[w]].transform(&vertex,true);point+=vertex*influence.weight[w];}
  if(!finite(point))return false;vertices.push_back(point);
 }
 return poseNormals(a.mesh,a.bones,joints,normals);
}
}
bool importCabinPlayerRegisteredLocals(const CabinPlayerAssets&a,const CabinPlayerMotionRuntime&s,const SourceActorWorldState&root,uint64 producerEpoch,CabinLegPhysicalModel&out,Common::String&e){
 if(!owners(a,s)||producerEpoch!=s.updateEpoch||s.transitionEpoch!=s.updateEpoch||s.sampledEpoch!=s.updateEpoch||s.clockEpoch!=s.updateEpoch||s.pendingModel)return fail(e,"Registered locals lack the actual sampled/transited model and previous/current WORLD owner");
 if(std::memcmp(s.animationMap,s.currentWorldCache->animationMap,256))return fail(e,"Registered locals animation map differs from the actual physical cache");
 CabinLegPhysicalModel m;m.currentWorldBound=true;m.epoch=producerEpoch;std::memcpy(m.root.words,root.world.words,64);std::memcpy(m.animationMap,s.animationMap,256);m.bones.resize(a.body.bones.size());
 if(!finite(matrix(m.root)))return fail(e,"Registered locals require a finite actual affine rootB0");
 for(uint b=0;b<m.bones.size();++b){auto&bone=m.bones[b];const auto&local=s.refresh.bones[b];bone.parent=a.body.bones[b].parent==255?-1:a.body.bones[b].parent;bone.rotation=CabinLegPoint(local.rotation.x(),local.rotation.y(),local.rotation.z(),local.rotation.w());bone.scale=CabinLegPoint(local.scale.x(),local.scale.y(),local.scale.z(),0);bone.position=CabinLegPoint(local.position.x(),local.position.y(),local.position.z(),1);std::memcpy(bone.world.words,s.currentWorldCache->physicalJoints[b].words,64);}
 out=m;e.clear();return true;
}
bool publishCabinPlayerRegisteredHierarchy(const CabinPlayerAssets&a,CabinPlayerMotionRuntime&s,SourceActorWorldState&root,CabinLegGraph&g,const CabinLegPhysicalModel&m,bool noClock,Common::String&e){
 if(!owners(a,s)||g.model!=&m||!m.currentWorldBound||m.epoch!=s.updateEpoch||g.completedEpoch!=s.updateEpoch||!g.passes||g.passes==g.publishedPass||g.lastFlags||m.bones.size()!=a.body.bones.size()||g.bones.size()!=m.bones.size()||s.clockEpoch!=s.updateEpoch||s.sampledEpoch!=s.updateEpoch||s.transitionEpoch!=s.updateEpoch||s.pendingModel)return fail(e,"Player publication lacks a fresh complete actual registered hierarchy");
 if(noClock?(s.frameOpen||s.worldEpoch!=s.updateEpoch):(!s.frameOpen||s.worldEpoch==s.updateEpoch))return fail(e,"Player registered publication is outside its actual model phase");
 if(std::memcmp(m.root.words,root.world.words,64)||std::memcmp(m.animationMap,s.animationMap,256)||(g.model498&~0x1000000u)!=(s.refresh.flags&~0x1000000u))return fail(e,"Player registered hierarchy differs from its actual root/map/model flags");
 uint32 expected108=root.modelFlags108;selectCabinBoneWorld7C92E0(g.model498,expected108);if(g.model108!=expected108)return fail(e,"Player registered hierarchy actor flags differ from its actual root owner");
 for(uint b=0;b<m.bones.size();++b){const auto&bone=m.bones[b];const auto&local=s.refresh.bones[b];const int parent=a.body.bones[b].parent==255?-1:a.body.bones[b].parent;
  if(bone.parent!=parent||g.bones[b].flags90!=s.jointFlags90[b]||bone.rotation.x!=local.rotation.x()||bone.rotation.y!=local.rotation.y()||bone.rotation.z!=local.rotation.z()||bone.rotation.w!=local.rotation.w()||bone.scale.x!=local.scale.x()||bone.scale.y!=local.scale.y()||bone.scale.z!=local.scale.z()||bone.position.x!=local.position.x()||bone.position.y!=local.position.y()||bone.position.z!=local.position.z())return fail(e,"Player registered hierarchy does not own the current physical locals/flags");
 }
 Common::SharedPtr<CabinPlayerMotionPose> p(new CabinPlayerMotionPose);p->epoch=s.updateEpoch;p->actorWorld=matrix(m.root);auto inverse=p->actorWorld;if(!finite(p->actorWorld)||!inverse.inverse())return fail(e,"Player registered world root is singular/nonfinite");
 for(const auto&bone:m.bones){const auto world=matrix(bone.world);if(!finite(world))return fail(e,"Player registered physical WORLD is nonfinite/nonaffine");p->worldJoints.push_back(world);p->modelJoints.push_back(inverse*world);}
 if(!skin(a.body,p->worldJoints,p->worldVertices,p->worldNormals)||!skin(a.body,p->modelJoints,p->modelVertices,p->modelNormals))return fail(e,"Original selected player geometry cannot skin from the registered WORLD");
 Common::SharedPtr<CabinParentPoseFrame> cache(new CabinParentPoseFrame);cache->epoch=s.updateEpoch;cache->modelClockAndHierarchyComplete=true;std::memcpy(cache->animationMap,m.animationMap,256);std::memcpy(cache->root.words,m.root.words,64);cache->physicalJoints.resize(m.bones.size());for(uint b=0;b<m.bones.size();++b)std::memcpy(cache->physicalJoints[b].words,m.bones[b].world.words,64);
 s.pendingModel=p;s.published=p;s.currentWorldCache=cache;s.worldEpoch=s.updateEpoch;s.frameOpen=false;s.refresh.flags=g.model498;root.modelFlags108=g.model108;g.publishedPass=g.passes;e.clear();return true;
}
} }
