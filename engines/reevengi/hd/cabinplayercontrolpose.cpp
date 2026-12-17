/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinplayercontrol.h"
#include "cabinposecache.h"
#include "math/quat.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String&e,const char*m){e=m;return false;}
bool finite(float x){return std::isfinite(x)&&fabsf(x)<1e10f;}
bool vector(const Math::Vector3d&p){return finite(p.x())&&finite(p.y())&&finite(p.z());}
struct ControlView {const SceneActorModel*model=nullptr;};
// Same existing native hierarchy/skinning boundary as frozen player runtime;
// no claim of whole original7C92E0 bitwise parity is introduced here.
bool nativeHierarchy(const ControlView &v,CabinPlayerMotionRuntime &s,Common::SharedPtr<CabinPlayerMotionPose> &pose,Common::String &e){
 if(s.refresh.bones.size()!=v.model->bones.size() || v.model->mesh.skin.size()!=v.model->mesh.vertices.size())return fail(e,"Cabin hierarchy/skin owners are incomplete");
 Common::SharedPtr<CabinPlayerMotionPose> p(new CabinPlayerMotionPose);p->epoch=s.updateEpoch;Common::Array<Math::Matrix4> skin;
 for(uint b=0;b<v.model->bones.size();++b){const auto &bone=s.refresh.bones[b];Math::Matrix4 local=Math::Quaternion(bone.rotation.x(),bone.rotation.y(),bone.rotation.z(),bone.rotation.w()).toMatrix();
  for(uint c=0;c<3;++c)for(uint row=0;row<3;++row)local(row,c)*=bone.scale.getData()[c];local.setPosition(bone.position);const uint parent=v.model->bones[b].parent;
  if(parent!=255 && parent>=b)return fail(e,"Cabin physical hierarchy is not in source parent order");p->modelJoints.push_back(parent==255?local:p->modelJoints[parent]*local);skin.push_back(p->modelJoints[b]*v.model->bones[b].inverseBind);
 }
 for(uint vertex=0;vertex<v.model->mesh.vertices.size();++vertex){Math::Vector3d point;
  for(uint w=0;w<ARRAYSIZE(v.model->mesh.skin[vertex].weight);++w){const auto &influence=v.model->mesh.skin[vertex];if(!influence.weight[w])continue;if(influence.bone[w]>=skin.size())return false;auto source=v.model->mesh.vertices[vertex];skin[influence.bone[w]].transform(&source,true);point+=source*influence.weight[w];}
  if(!vector(point))return fail(e,"Cabin native skinning produced nonfinite vertex");p->modelVertices.push_back(point);
 }
 if(!poseNormals(v.model->mesh,v.model->bones,p->modelJoints,p->modelNormals))return fail(e,"Cabin native normal skinning refused");pose=p;return true;
}
bool affine(const Math::Matrix4 &m){for(uint i=0;i<16;++i)if(!finite(m.getData()[i]))return false;return m(3,0)==0 && m(3,1)==0 && m(3,2)==0 && m(3,3)==1;}
bool worldPose(const Common::SharedPtr<CabinPlayerMotionPose> &model,const Math::Matrix4 &matrix,Common::SharedPtr<CabinPlayerMotionPose> &out,Common::String &e){
 if(!model || !affine(matrix))return fail(e,"Cabin world publication has no finite complete affine owner");auto inverse=matrix;if(!inverse.inverse())return fail(e,"Cabin world transform is singular");
 Common::SharedPtr<CabinPlayerMotionPose> p(new CabinPlayerMotionPose(*model));p->actorWorld=matrix;p->worldJoints.clear();p->worldVertices.clear();p->worldNormals.clear();
 for(const auto &joint:p->modelJoints)p->worldJoints.push_back(matrix*joint);
 for(auto vertex:p->modelVertices){matrix.transform(&vertex,true);if(!vector(vertex))return false;p->worldVertices.push_back(vertex);}
 for(const auto &normal:p->modelNormals){Math::Vector3d n;for(uint r=0;r<3;++r)n.getData()[r]=inverse(0,r)*normal.x()+inverse(1,r)*normal.y()+inverse(2,r)*normal.z();if(!vector(n)||!(n.length()>1e-8f))return fail(e,"Cabin world normal publication refused");n.normalize();p->worldNormals.push_back(n);}out=p;return true;
}
Common::SharedPtr<CabinParentPoseFrame> cache(const CabinPlayerMotionRuntime&s,const CabinPlayerMotionPose&p){Common::SharedPtr<CabinParentPoseFrame> f(new CabinParentPoseFrame);f->epoch=p.epoch;f->modelClockAndHierarchyComplete=true;memcpy(f->animationMap,s.animationMap,256);for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)f->root.words[r*4+c]=p.actorWorld(c,r);f->physicalJoints.resize(p.worldJoints.size());for(uint b=0;b<p.worldJoints.size();++b)for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)f->physicalJoints[b].words[r*4+c]=p.worldJoints[b](c,r);return f;}
}
bool rebindCabinPlayerGeometryFromPublishedPose(const CabinPlayerAssets&a,CabinPlayerMotionRuntime&state,Common::String&e){
 if(!a.loaded||!state.bound||state.frameOpen||!state.published||state.character!=a.character||state.weaponResource!=a.weaponResource||state.worldEpoch!=state.updateEpoch||state.published->modelJoints.size()!=a.body.bones.size()||a.body.mesh.skin.size()!=a.body.mesh.vertices.size())return fail(e,"Player part view lacks complete actual pose/material ownership");
 auto s=state;Common::SharedPtr<CabinPlayerMotionPose>model(new CabinPlayerMotionPose(*state.published));model->modelVertices.clear();model->modelNormals.clear();model->worldVertices.clear();model->worldNormals.clear();model->worldJoints.clear();Common::Array<Math::Matrix4>skin;
 for(uint i=0;i<a.body.bones.size();++i)skin.push_back(model->modelJoints[i]*a.body.bones[i].inverseBind);
 for(uint v=0;v<a.body.mesh.vertices.size();++v){Math::Vector3d point;for(uint w=0;w<ARRAYSIZE(a.body.mesh.skin[v].weight);++w){const auto&weight=a.body.mesh.skin[v];if(!weight.weight[w])continue;if(weight.bone[w]>=skin.size())return fail(e,"Player selected part references missing original bone");auto p=a.body.mesh.vertices[v];skin[weight.bone[w]].transform(&p,true);point+=p*weight.weight[w];}if(!vector(point))return fail(e,"Player selected part skin produced nonfinite geometry");model->modelVertices.push_back(point);}
 if(!poseNormals(a.body.mesh,a.body.bones,model->modelJoints,model->modelNormals)||!worldPose(model,state.published->actorWorld,s.published,e))return e.empty()?fail(e,"Player selected part normal/world publication failed"):false;
 s.pendingModel=model;state=s;e.clear();return true;
}
bool adoptCabinPlayerPhysicalPose(const CabinPlayerAssets&a,CabinPlayerMotionRuntime&state,const Common::Array<Math::Matrix4>&joints,const Common::Array<Math::Vector3d>&vertices,Common::String&e){
 if(!a.loaded||!state.bound||state.frameOpen||state.updateEpoch||state.clockSteps||!state.published||
    state.character!=a.character||state.weaponResource!=a.weaponResource||state.model.slots[0].id!=0xffff||state.model.slots[1].id!=0xffff||
    joints.size()!=a.body.bones.size()||state.refresh.bones.size()!=joints.size()||vertices.size()!=a.body.mesh.vertices.size())return fail(e,"Player physical handoff requires a fresh actual model and complete current pose");
 auto s=state;
 for(uint b=0;b<joints.size();++b){
  if(!affine(joints[b]))return fail(e,"Player physical handoff contains a nonfinite/nonaffine joint");
  Math::Matrix4 local=joints[b];const uint parent=a.body.bones[b].parent;
  if(parent!=255){if(parent>=b)return fail(e,"Player physical handoff hierarchy differs from current model");auto inverse=joints[parent];if(!inverse.inverse())return fail(e,"Player physical handoff has a singular parent");local=inverse*local;}
  auto rotation=local;Math::Vector3d scale;
  for(uint c=0;c<3;++c){const Math::Vector3d column(local(0,c),local(1,c),local(2,c));const float length=column.length();if(!finite(length)||length<1e-8f)return fail(e,"Player physical handoff has a singular local scale");scale.getData()[c]=length;for(uint r=0;r<3;++r)rotation(r,c)/=length;}
  rotation.setPosition(Math::Vector3d());Math::Vector4d quaternion;
  if(!cabinBindQuaternion(rotation,quaternion,e))return false;
  auto reconstructed=Math::Quaternion(quaternion.x(),quaternion.y(),quaternion.z(),quaternion.w()).toMatrix();
  for(uint c=0;c<3;++c)for(uint r=0;r<3;++r)if(fabsf(reconstructed(r,c)-rotation(r,c))>.0002f)return fail(e,"Player physical handoff local pose contains unsupported shear/reflection");
  auto&bone=s.refresh.bones[b];bone.position=local.getPosition();bone.rotation=quaternion;bone.scale=scale;
 }
 for(const auto&p:vertices)if(!vector(p))return fail(e,"Player physical handoff contains a nonfinite vertex");
 Common::SharedPtr<CabinPlayerMotionPose> model(new CabinPlayerMotionPose());model->epoch=0;model->modelJoints=joints;model->modelVertices=vertices;
 if(!poseNormals(a.body.mesh,a.body.bones,joints,model->modelNormals)||!worldPose(model,state.published->actorWorld,s.published,e))return e.empty()?fail(e,"Player physical handoff normal/world publication refused"):false;
 s.currentWorldCache=cache(s,*s.published);state=s;e.clear();return true;
}
bool adoptCabinPlayerCurrentPhysicalWorld(const CabinPlayerAssets&a,CabinPlayerMotionRuntime&state,const CabinParentPoseFrame&physical,Common::String&e){
 if(!a.loaded||!state.bound||state.frameOpen||state.updateEpoch||state.clockSteps||state.character!=a.character||state.weaponResource!=a.weaponResource||state.model.slots[0].id!=0xffff||state.model.slots[1].id!=0xffff||!state.published||a.body.mesh.skin.size()!=a.body.mesh.vertices.size()||!physical.modelClockAndHierarchyComplete||physical.physicalJoints.size()!=a.body.bones.size()||state.published->modelJoints.size()!=a.body.bones.size()||memcmp(physical.animationMap,state.animationMap,sizeof(state.animationMap)))return fail(e,"Current player world handoff lacks the same complete physical model/map");
 Common::SharedPtr<CabinPlayerMotionPose> pose(new CabinPlayerMotionPose(*state.published));
 for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)pose->actorWorld(r,c)=physical.root.words[c*4+r];
 if(!affine(pose->actorWorld))return fail(e,"Current player world handoff root is invalid");
 Common::Array<Math::Matrix4> skin;pose->worldJoints.clear();pose->worldVertices.clear();pose->worldNormals.clear();
 for(uint b=0;b<physical.physicalJoints.size();++b){Math::Matrix4 matrix;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)matrix(r,c)=physical.physicalJoints[b].words[c*4+r];
  if(!affine(matrix))return fail(e,"Current player world handoff physical joint is invalid");pose->worldJoints.push_back(matrix);skin.push_back(matrix*a.body.bones[b].inverseBind);
 }
 for(uint v=0;v<a.body.mesh.vertices.size();++v){Math::Vector3d point;const auto&influence=a.body.mesh.skin[v];
  for(uint w=0;w<ARRAYSIZE(influence.weight);++w){if(!influence.weight[w])continue;if(influence.bone[w]>=skin.size())return fail(e,"Current player physical skin references an absent joint");auto p=a.body.mesh.vertices[v];skin[influence.bone[w]].transform(&p,true);point+=p*influence.weight[w];}
  if(!vector(point))return fail(e,"Current player physical world skin is invalid");pose->worldVertices.push_back(point);
 }
 if(!poseNormals(a.body.mesh,a.body.bones,pose->worldJoints,pose->worldNormals))return fail(e,"Current player physical world normals refused");
 Common::SharedPtr<CabinParentPoseFrame> frame(new CabinParentPoseFrame(physical));frame->epoch=state.worldEpoch;
 state.published=pose;state.currentWorldCache=frame;e.clear();return true;
}
bool prepareCabinPlayerRegisteredTransitions(const CabinPlayerAssets&a,CabinPlayerMotionRuntime&state,bool noClock,Common::String&e){
 if(!a.loaded||!state.bound||state.character!=a.character||state.weaponResource!=a.weaponResource||state.modelChannelCount!=2||state.auxiliaryLanesPerChannel!=4||state.clockEpoch!=state.updateEpoch||state.sampledEpoch!=state.updateEpoch)return fail(e,"Registered player transition phase lacks actual sampled/clocked owner");
 if(noClock){if(state.frameOpen||state.worldEpoch!=state.updateEpoch)return fail(e,"Registered no-clock transition lacks completed first pass");}
 else if(!state.frameOpen||state.transitionEpoch==state.updateEpoch)return fail(e,"Registered player transition is repeated/out of order");
 auto s=state;if(!applyCabinMotionTransitions(s.refresh,s.model,s.jointFlags90,e))return false;s.transitionEpoch=s.updateEpoch;s.pendingModel=Common::SharedPtr<CabinPlayerMotionPose>();state=s;e.clear();return true;
}
bool prepareCabinPlayerNoClockLocals(const CabinPlayerAssets&a,CabinPlayerMotionRuntime&state,Common::String&e){
 if(!a.loaded||!state.bound||state.frameOpen||state.character!=a.character||state.weaponResource!=a.weaponResource||state.modelChannelCount!=2||state.auxiliaryLanesPerChannel!=4||!state.published||state.worldEpoch!=state.updateEpoch||state.clockEpoch!=state.updateEpoch)return fail(e,"Player no-clock repose lacks completed actual model pass");
 auto s=state;ControlView view;view.model=&a.body;
 if(!applyCabinMotionTransitions(s.refresh,s.model,s.jointFlags90,e)||!nativeHierarchy(view,s,s.pendingModel,e))return false;state=s;e.clear();return true;
}
bool publishCabinPlayerNoClockWorld(CabinPlayerMotionRuntime&state,const SourceActorWorldState&source,Common::String&e){
 if(!state.bound||state.frameOpen||!state.pendingModel||state.pendingModel->epoch!=state.updateEpoch||state.clockEpoch!=state.updateEpoch||state.worldEpoch!=state.updateEpoch)return fail(e,"Player no-clock world lacks actual current local publication");auto s=state;
 Math::Matrix4 world;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)world(r,c)=source.world.words[c*4+r];
 if(!worldPose(s.pendingModel,world,s.published,e))return false;s.currentWorldCache=cache(s,*s.published);state=s;e.clear();return true;
}
bool reposeCabinPlayerMotionWithoutClock(const CabinPlayerAssets&a,CabinPlayerMotionRuntime&state,const SourceActorWorldState&source,Common::String&e){auto s=state;if(!prepareCabinPlayerNoClockLocals(a,s,e)||!publishCabinPlayerNoClockWorld(s,source,e))return false;state=s;return true;}
bool translateCabinPlayerCurrentPhysicalPose(CabinPlayerMotionRuntime&state,const Math::Vector3d&delta,Common::String&e){
 if(!state.bound||state.frameOpen||!state.published||!state.currentWorldCache||state.worldEpoch!=state.updateEpoch||state.currentWorldCache->epoch!=state.worldEpoch)return fail(e,"Player current physical translation lacks a completed model/world owner");
 Common::SharedPtr<CabinParentPoseFrame> frame(new CabinParentPoseFrame(*state.currentWorldCache));
 if(!translateCabinCachedWorldJoints(*frame,delta,e))return false;
 if(frame->physicalJoints.size()!=state.published->worldJoints.size())return fail(e,"Player translated current cache and physical hierarchy differ");
 Common::SharedPtr<CabinPlayerMotionPose> pose(new CabinPlayerMotionPose(*state.published));
 for(uint b=0;b<pose->worldJoints.size();++b)for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)pose->worldJoints[b](r,c)=frame->physicalJoints[b].words[c*4+r];
 for(auto&p:pose->worldVertices){for(uint k=0;k<3;++k){volatile float v=p.getData()[k]+delta.getData()[k];p.getData()[k]=v;}if(!vector(p))return fail(e,"Player translated physical skin is nonfinite");}
 state.currentWorldCache=frame;state.published=pose;e.clear();return true;
}
} }
