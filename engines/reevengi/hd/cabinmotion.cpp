/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinmotion.h"
#include "cabinrootloop.h"
#include "engines/reevengi/hd/motionmodelupdate.h"
#include "math/quat.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String &e,const char *s){e=s;return false;}
bool finite(float v){return std::isfinite(v) && fabsf(v)<1e10f;}
bool vector(const Math::Vector3d &v){return finite(v.x())&&finite(v.y())&&finite(v.z());}
bool shape(const CabinMotionRuntime &s){return s.bound && s.modelChannelCount==2 && s.auxiliaryLanesPerChannel==4 && s.refresh.channelCount==2 && s.child>=-1 && s.child<5;}
struct View {const SceneActorModel *model=nullptr;const CabinMotionBank *bank=nullptr;};
bool view(const CabinAssets &a,const CabinMotionRuntime &s,View &v,Common::String &e){
 if(!a.loaded || !shape(s))return fail(e,"Cabin runtime/assets or two-slot/four-cache profile is not bound");
 v.model=s.child<0 ? &a.lisa:&a.childModel;v.bank=s.child<0 ? &a.lisaMotions:&a.children[s.child].motions;
 if(v.model->bones.empty() || v.bank->clips.size()!=v.bank->channels.size() || a.lisaSignals.empty())return fail(e,"Cabin concrete model/LMT/MOT/MSL owners are incomplete");return true;
}
class Owner final:public MotionControllerHost,public MotionAssignmentHost,public MotionRefreshHost,public MotionBindingHost,
 public MotionRootSampleHost,public MotionChannelClockHost,public MotionSignalFrameHost,public MotionSignalIntervalHost,public CabinOrdinaryPoseSampler {
 const CabinAssets &_assets;CabinMotionRuntime &_s;const View &_v;Common::String &_e;
 MotionControllerModel _signalModel;bool _signalModelBound=false;
 const MotionTrack *track(uint32 h)const {if(!h)return nullptr;uint c=h>>16,t=(h&65535)-1;return c<_v.bank->clips.size()&&t<_v.bank->clips[c].tracks.size()?&_v.bank->clips[c].tracks[t]:nullptr;}
 bool read(const MotionRefreshReader &r,float frame,bool rotation,Math::Vector4d &v){
  if(!r.words[0]){v=rotation?Math::Vector4d(0,0,0,1):Math::Vector4d();return true;}
  const auto *t=track(r.words[0]);if(!t || t->keys.empty())return fail(_e,"Cabin root reader has no concrete decoded track");v=sampleTrack(*t,frame);
  for(uint i=0;i<4;++i)if(!finite(v.getData()[i]))return fail(_e,"Cabin root sampler produced nonfinite data");return true;
 }
 bool syncSignals(const MotionControllerModel &m){
  auto &i=_s.intervals;i.bound=i.modelPresent=i.enabled=true;i.channelCount=2;
  for(uint b=0;b<16;++b)i.resourcePresent[b]=b==0;
  for(uint c=0;c<2;++c){i.channels[c].frame=m.slots[c].frame;i.channels[c].weight=m.slots[c].weight;i.channels[c].end=m.slots[c].end;}return true;
 }
public:
 Owner(const CabinAssets&a,CabinMotionRuntime&s,const View&v,Common::String&e):_assets(a),_s(s),_v(v),_e(e){}
 bool bind(MotionControllerModel &m,const MotionControllerBinding &r)override{
  if(r.channel>=2)return fail(_e,"Cabin assignment attempted a third active model channel");
  const uint bank=(r.motion>>8)&15,clip=r.motion&255;
  const MotionChannelResource *resource=bank==0 && clip<_v.bank->channels.size()?&_v.bank->channels[clip]:nullptr;
  bool resolved=false;if(!assignMotionChannel(m.slots[r.channel],_s.assignment[r.channel],r,resource,true,*this,resolved))return fail(_e,"Cabin exact7FE290 assignment/cache owner refused");
  _signalModel=m;_signalModelBound=true;return true;
 }
 bool sampleAssignedCache(MotionChannelSlot &,MotionAssignmentState &a,uint,float)override{
  if(a.auxiliaryCount || a.auxiliaryOffset || a.auxiliaryCache.size()!=4)return fail(_e,"Unsupported actual Cabin auxiliary assignment stream");return true;
 }
 bool assignSignals(MotionControllerState &c,uint32 motion,uint32 start)override{
  if((motion>>8)&15)return fail(_e,"Cabin MSL resource bank is not bound");
  if(!_signalModelBound)return fail(_e,"Cabin signal assignment has no actual newly bound model");
  if(!syncSignals(_signalModel) || !resetMotionSignals(_s.signals,c.frame) || !resetMotionSignalInterval(_s.intervals,0))return false;
  _s.intervals.channels[0].motion=motion;
  return executeMotionSignalInterval(_s.intervals,0,int32(start),int32(uint32(start)+1),true,*this);
 }
 bool refreshSignal(MotionControllerState &c,uint index)override{
  uint32 flags;if(!refreshMotionSignal(_s.signals,c.frame,index,flags))return false;if(index<3)c.markers[index]=_s.signals.markers[index];return true;
 }
 bool signalWindow(MotionControllerState &c,byte mask,uint index,bool &out)override{return queryMotionSignalWindow(_s.signals,c.frame,mask,index,out);}
 bool executeFrame(uint bank,uint clip,int32 frame)override{
  if(bank)return fail(_e,"Cabin interval requested an unbound MSL bank");if(clip>=_assets.lisaSignals.size())return true;
  for(const auto &command:_assets.lisaSignals[clip])if(int32(command.frame)==frame)enqueueMotionSignal(_s.signals,command.flags,command.sound);return true;
 }
 bool loopStart(uint32 motion,bool &present,int32 &frame)override{
  if((motion>>8)&15)return fail(_e,"Cabin interval requested an unbound MOT bank");uint clip=motion&255;
  present=clip<_v.bank->clips.size() && _v.bank->clips[clip].frames;frame=present?_v.bank->clips[clip].loopFrame:0;return true;
 }
 bool executeFrame(MotionSignalState &,uint channel,int32 frame)override{return sampleMotionSignalFrame(_s.intervals,channel,frame,*this);}
 bool advanceIntervals(MotionSignalState &)override{return advanceMotionSignalIntervals(_s.intervals,*this);}
 bool signals(){
  if(!syncSignals(_s.model))return false;auto &f=_s.signalFrame;auto &c=_s.controller;
  f.signalsBound=c.signalsBound;f.modelBound=true;f.controllerFrame=c.frame;f.modelFrame=_s.model.slots[0].frame;f.modelSpeed=_s.model.slots[0].speed;f.sampleChanged=c.sampleChanged;f.signalsAssigned=c.signalsAssigned;
  if(!advanceMotionSignalFrame(_s.signals,f,*this))return fail(_e,"Cabin exact487ED0/MSL interval owner refused");
  c.sampleChanged=f.sampleChanged;c.signalsAssigned=f.signalsAssigned;c.event50=f.event50;
  for(uint i=0;i<3;++i){c.markers[i]=_s.signals.markers[i];c.previousMarkers[i]=f.previousMarkers[i];}return true;
 }
 bool bindChannel(MotionRefreshState &s,MotionControllerModel &m,uint channel)override{
  const uint id=m.slots[channel].id;const uint bank=(id>>8)&15,clip=id&255;Common::Array<MotionBindingTrack> tracks;
  const MotionChannelResource *resource=nullptr;
  if(id!=0xffff){
   if(bank || clip>=_v.bank->clips.size() || clip>=_v.bank->channels.size())return fail(_e,"Cabin refresh requested an absent concrete LMT slot");resource=&_v.bank->channels[clip];
   const auto &motion=_v.bank->clips[clip];for(uint i=0;i<motion.tracks.size();++i){const auto &t=motion.tracks[i];MotionBindingTrack b;b.bone=t.boneId;b.service=t.usage;b.handle=(clip<<16)|(i+1);b.initialDataOffset=t.sourceDataOffset;b.weight=t.sourceWeight;tracks.push_back(b);}
  }
  return bindOrdinaryMotionChannel(s,m,channel,resource,tracks,_s.animationMap,4,*this) || fail(_e,"Cabin exact7FED20 ordinary reader/resource binder refused");
 }
 bool resetPose(MotionRefreshState &s,MotionControllerModel &)override{
  for(uint i=0;i<s.bones.size();++i){auto &b=s.bones[i];b.position=b.bindPosition;if(!cabinBindQuaternion(_v.model->bones[i].localBind,b.rotation,_e))return false;b.scale=Math::Vector3d(1,1,1);}return true;
 }
 bool sampleRoot(MotionRefreshState &s,uint channel,float frame,Math::Vector3d &p,Math::Vector4d &q)override{
  if(channel>=2)return fail(_e,"Cabin root reader requested inactive slot");Math::Vector4d position;
  if(!read(s.channels[channel].positionReader,frame,false,position) || !read(s.channels[channel].rotationReader,frame,true,q))return false;p=Math::Vector3d(position.x(),position.y(),position.z());return true;
 }
 bool sampleBone(const MotionRefreshReader&r,float frame,Math::Vector4d&v)override{return read(r,frame,false,v);}
 bool mirrorBone(uint physical,Math::Vector3d&p,Math::Vector4d&q,Common::String&e)override{if(!_s.mirrorModel)return fail(e,"Cabin actual raw MOD mirror owner has not been bound");return mirrorCabinBonePose(*_s.mirrorModel,physical,p,q,e);}
 bool sampleRoot(uint channel,float frame,Math::Vector3d &p,Math::Vector4d &q)override{return sampleRoot(_s.refresh,channel,frame,p,q);}
 bool transitionCurve(MotionChannelSlot &,uint,float ratio,float &v)override{return evaluateMotionTransitionCurve(0,0,ratio,v);}
 bool releaseBoneOwners(MotionChannelSlot &,uint c)override{for(auto &b:_s.refresh.transitions)if(b.owner==int(c))b.owner=-1;return true;}
 bool wrapRoot(MotionChannelSlot &,uint c,bool reverse,uint count)override{
  auto &r=_s.refresh.channels[c];return wrapCabinMotionRoots(r.roots,r.loopPosition,r.loopRotation,reverse,count,_e);
 }
 bool sampleCache(MotionChannelSlot &,uint c,float)override{
  if(c>=2)return fail(_e,"Cabin cache sampler requested an inactive model channel");auto &a=_s.assignment[c];if(a.auxiliaryCount || a.auxiliaryOffset || a.auxiliaryCache.size()!=4)return fail(_e,"Unsupported reached Cabin auxiliary cache stream");
  for(auto &r:a.auxiliaryCache)r.previous=r.current;return true;
 }
};
bool stage(const CabinAssets &assets,const CabinMotionRuntime &s,View &v,Common::String &e){e.clear();return view(assets,s,v,e);}
bool nativeHierarchy(const View &v,CabinMotionRuntime &s,Common::SharedPtr<CabinMotionPose> &pose,Common::String &e){
 if(s.refresh.bones.size()!=v.model->bones.size() || v.model->mesh.skin.size()!=v.model->mesh.vertices.size())return fail(e,"Cabin hierarchy/skin owners are incomplete");
 Common::SharedPtr<CabinMotionPose> p(new CabinMotionPose);p->epoch=s.updateEpoch;Common::Array<Math::Matrix4> skin;
 for(uint b=0;b<v.model->bones.size();++b){const auto &bone=s.refresh.bones[b];Math::Matrix4 local=Math::Quaternion(bone.rotation.x(),bone.rotation.y(),bone.rotation.z(),bone.rotation.w()).toMatrix();
  for(uint c=0;c<3;++c)for(uint row=0;row<3;++row)local(row,c)*=bone.scale.getData()[c];local.setPosition(bone.position);const uint parent=v.model->bones[b].parent;
  if(parent!=255 && parent>=b)return fail(e,"Cabin physical hierarchy is not in source parent order");p->modelJoints.push_back(parent==255?local:p->modelJoints[parent]*local);skin.push_back(p->modelJoints[b]*v.model->bones[b].inverseBind);
 }
 for(uint vertex=0;vertex<v.model->mesh.vertices.size();++vertex){Math::Vector3d point;
  for(uint w=0;w<ARRAYSIZE(v.model->mesh.skin[vertex].weight);++w){const auto &influence=v.model->mesh.skin[vertex];if(!influence.weight[w])continue;if(influence.bone[w]>=skin.size())return fail(e,"Cabin mesh influence exceeds actual physical skeleton");auto source=v.model->mesh.vertices[vertex];skin[influence.bone[w]].transform(&source,true);point+=source*influence.weight[w];}
  if(!vector(point))return fail(e,"Cabin native skinning produced nonfinite vertex");p->modelVertices.push_back(point);
 }
 if(!poseNormals(v.model->mesh,v.model->bones,p->modelJoints,p->modelNormals))return fail(e,"Cabin native normal skinning refused");pose=p;return true;
}
bool affine(const Math::Matrix4 &m){for(uint i=0;i<16;++i)if(!finite(m.getData()[i]))return false;return m(3,0)==0 && m(3,1)==0 && m(3,2)==0 && m(3,3)==1;}
bool worldPose(const Common::SharedPtr<CabinMotionPose> &model,const Math::Matrix4 &matrix,Common::SharedPtr<CabinMotionPose> &out,Common::String &e){
 if(!model || !affine(matrix))return fail(e,"Cabin world publication has no finite complete affine owner");auto inverse=matrix;if(!inverse.inverse())return fail(e,"Cabin world transform is singular");
 Common::SharedPtr<CabinMotionPose> p(new CabinMotionPose(*model));p->actorWorld=matrix;p->worldJoints.clear();p->worldVertices.clear();p->worldNormals.clear();
 for(const auto &joint:p->modelJoints)p->worldJoints.push_back(matrix*joint);
 for(auto vertex:p->modelVertices){matrix.transform(&vertex,true);if(!vector(vertex))return fail(e,"Cabin full affine produced a nonfinite world vertex");p->worldVertices.push_back(vertex);}
 for(const auto &normal:p->modelNormals){Math::Vector3d n;for(uint r=0;r<3;++r)n.getData()[r]=inverse(0,r)*normal.x()+inverse(1,r)*normal.y()+inverse(2,r)*normal.z();if(!vector(n)||!(n.length()>1e-8f))return fail(e,"Cabin world normal publication refused");n.normalize();p->worldNormals.push_back(n);}out=p;return true;
}
Common::SharedPtr<CabinParentPoseFrame> cache(const CabinMotionRuntime&s,const CabinMotionPose&p){Common::SharedPtr<CabinParentPoseFrame> f(new CabinParentPoseFrame);f->epoch=p.epoch;f->modelClockAndHierarchyComplete=true;memcpy(f->animationMap,s.animationMap,256);for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)f->root.words[r*4+c]=p.actorWorld(c,r);f->physicalJoints.resize(p.worldJoints.size());for(uint b=0;b<p.worldJoints.size();++b)for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)f->physicalJoints[b].words[r*4+c]=p.worldJoints[b](c,r);return f;}
} //namespace
bool cabinActorWorldMatrix(const SceneActorTransform &a,Math::Matrix4 &m,Common::String &e){
 if(!vector(a.position)||!vector(a.scale))return fail(e,"Cabin actor transform is not finite");float norm=0;for(uint i=0;i<4;++i){if(!finite(a.rotation.getData()[i]))return fail(e,"Cabin preview actor quaternion is nonfinite");norm+=a.rotation.getData()[i]*a.rotation.getData()[i];}
 if(!(norm>0) || fabsf(norm-1)>1e-4f)return fail(e,"Cabin actor quaternion has no normalized source owner");
 Math::Matrix4 next=Math::Quaternion(a.rotation.x(),a.rotation.y(),a.rotation.z(),a.rotation.w()).toMatrix();for(uint c=0;c<3;++c){if(a.scale.getData()[c]==0)return fail(e,"Cabin actor scale is singular");for(uint r=0;r<3;++r)next(r,c)*=a.scale.getData()[c];}next.setPosition(a.position);m=next;e.clear();return true;
}
bool initializeCabinMotionRuntime(const CabinAssets &assets,int child,const SceneActorTransform &actor,CabinMotionRuntime &out,Common::String &e){
 CabinMotionWorldPlacement initial;initial.sourceWorldBound=true;if(!cabinActorWorldMatrix(actor,initial.world,e))return false;return initializeCabinMotionRuntimeWithWorld(assets,child,actor,initial,out,e);
}
bool initializeCabinMotionRuntimeWithWorld(const CabinAssets &assets,int child,const SceneActorTransform &actor,const CabinMotionWorldPlacement &initial,CabinMotionRuntime &out,Common::String &e){
 if(!initial.sourceWorldBound||initial.sampledEpoch!=0)return fail(e,"Cabin initial source world owner/epoch is absent");
 CabinMotionRuntime s;s.bound=true;s.child=child;s.actor=actor;s.refresh.channelCount=2;View v;if(!stage(assets,s,v,e))return false;s.refresh.resourceBound=true;s.refresh.channelCount=2;
 s.refresh.bones.resize(v.model->bones.size());s.refresh.transitions.resize(v.model->bones.size());s.jointFlags90.resize(v.model->bones.size(),0);
 for(uint i=0;i<v.model->bones.size();++i){const auto &bone=v.model->bones[i];if(bone.animationId!=255){if(s.animationMap[bone.animationId]!=255)return fail(e,"Cabin source animation map has duplicate IDs");s.animationMap[bone.animationId]=i;}auto &b=s.refresh.bones[i];b.position=b.bindPosition=bone.localBind.getPosition();if(!cabinBindQuaternion(bone.localBind,b.rotation,e))return false;b.scale=Math::Vector3d(1,1,1);}
 for(uint c=0;c<2;++c){s.refresh.channels[c].bones.resize(v.model->bones.size());s.assignment[c].auxiliaryCache.resize(4);s.model.slots[c].status=2;s.model.slots[c].weight=s.model.slots[c].previousStep=1;}
 s.controller.signalsBound=true;Common::SharedPtr<CabinMotionPose> model;
 if(!nativeHierarchy(v,s,model,e) || !worldPose(model,initial.world,s.published,e))return false;s.currentWorldCache=cache(s,*s.published);out=s;e.clear();return true;
}
bool initializeCabinMotionRuntimeWithSourceWorld(const CabinAssets&a,int child,const SceneActorTransform&actor,const SourceActorWorldState&source,uint64 epoch,CabinMotionRuntime&out,Common::String&e){CabinMotionWorldPlacement p;p.sourceWorldBound=true;p.sampledEpoch=epoch;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)p.world(r,c)=source.world.words[c*4+r];return initializeCabinMotionRuntimeWithWorld(a,child,actor,p,out,e);}
bool publishCabinMotionSourceWorld(CabinMotionRuntime&s,const SourceActorWorldState&source,uint64 epoch,Common::String&e){CabinMotionWorldPlacement p;p.sourceWorldBound=true;p.sampledEpoch=epoch;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)p.world(r,c)=source.world.words[c*4+r];return publishCabinMotionWorld(s,p,e);}
bool reposeCabinMotionSourceWorld(const CabinAssets&a,CabinMotionRuntime&state,const SourceActorWorldState&source,Common::String&e){
 View v;if(!stage(a,state,v,e)||state.frameOpen||state.worldEpoch!=state.updateEpoch||state.clockEpoch!=state.updateEpoch)return fail(e,"Cabin no-clock placement has no completed model owner");
 auto s=state;Common::SharedPtr<CabinMotionPose> local;Math::Matrix4 world;
 for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)world(r,c)=source.world.words[c*4+r];
 if(!nativeHierarchy(v,s,local,e)||!worldPose(local,world,s.published,e))return false;
 s.currentWorldCache=cache(s,*s.published);++s.cacheRevision;state=s;e.clear();return true;
}
bool bindCabinMotionMirrorModel(const CabinAssets &a,CabinMotionRuntime &state,const CabinMirrorModel &mirror,Common::String&e){
 View v;if(!stage(a,state,v,e))return false;if(mirror.bones.size()!=v.model->bones.size())return fail(e,"Cabin raw mirror MOD differs from actual physical skeleton");
 for(uint i=0;i<mirror.bones.size();++i){const auto &b=mirror.bones[i];const auto &actual=v.model->bones[i];if(b.animationId!=actual.animationId||b.parent!=actual.parent||b.mirror!=actual.mirror)return fail(e,"Cabin raw mirror animation/parent/counterpart mapping differs");}
 auto s=state;s.mirrorModel=Common::SharedPtr<CabinMirrorModel>(new CabinMirrorModel(mirror));state=s;e.clear();return true;
}
bool appendCabinMotionPartSelector(CabinMotionRuntime&s,uint32 selector,Common::String&e){if(!shape(s)||s.previousParts.size()>=256)return fail(e,"Cabin actual previous-part registration is absent/unbounded");auto next=s;CabinPreviousPartPoint p;p.selector=selector;next.previousParts.push_back(p);s=next;e.clear();return true;}
Math::Vector3d cabinMotionPreviousPartPoint(const CabinMotionRuntime&s,uint32 selector){return cabinPreviousPartPoint5E2550(s.previousParts,selector);}
bool translateCabinMotionCurrentJointCache(CabinMotionRuntime&s,const Math::Vector3d&delta,Common::String&e){if(!shape(s)||!s.currentWorldCache||(s.frameOpen&&s.snapshotEpoch==s.updateEpoch))return fail(e,"Cabin body cache translation is absent or follows the previous-point snapshot");auto next=s;Common::SharedPtr<CabinParentPoseFrame> f(new CabinParentPoseFrame(*s.currentWorldCache));if(!translateCabinCachedWorldJoints(*f,delta,e))return false;next.currentWorldCache=f;++next.cacheRevision;s=next;e.clear();return true;}
bool assignCabinMotion(const CabinAssets &a,CabinMotionRuntime &state,uint motion,uint start,uint32 flags,float blend,Common::String &e){
 View v;if(!stage(a,state,v,e))return false;auto s=state;Owner host(a,s,v,e);
 if(!assignControllerMotion(s.controller,&s.model,motion,start,flags,blend,Math::Vector3d(),&host))return e.empty()?fail(e,"Cabin controller assignment refused"):false;
 for(uint i=0;i<3;++i)s.signals.markers[i]=s.controller.markers[i];state=s;return true;
}
bool scriptCabinActorMotion571E20(const CabinAssets&a,CabinMotionRuntime&state,CabinActorMovieFields&fields,uint motion,uint start,uint32 flags,uint32 blend,Common::String&e){
 if(!fields.spatialKnown)return fail(e,"Actor movie query/spatial owner is unknown");View v;if(!stage(a,state,v,e))return false;
 const uint clip=motion&255;if(((motion>>8)&15)||clip>=v.bank->clips.size()||!v.bank->clips[clip].frames||start>=v.bank->clips[clip].frames)return fail(e,"Actor movie actual bank/clip/frame is unbound");auto next=state;
 // Source tests physical model channel1, not a wrapper's cached motion ID.
 if(next.model.slots[1].id!=0xffff){Owner host(a,next,v,e);MotionControllerBinding request;request.channel=1;request.motion=0xffff;if(!host.bind(next.model,request))return false;}
 if(!assignCabinMotion(a,next,motion,start,flags,float(blend),e))return false;
 auto f=fields;
 if(f.spatialBound){if(f.spatialFlags10&8)f.queryFF4|=0x10;else f.queryFF4&=~0x10U;}
 f.queryFF4|=0x40;f.movie1540=1;f.primary1430=4;f.action1434=f.phase1438=f.parameter143C=0;
 state=next;fields=f;e.clear();return true;
}
bool endCabinActorMovie571EA0(CabinActorMovieFields&fields,Common::String&e){
 if(!fields.spatialKnown)return fail(e,"Actor movie exit query/spatial owner is unknown");auto f=fields;
 f.parameter1500=0;
 if(f.spatialBound){if(f.spatialFlags10&8)f.queryFF4|=0x10;else f.queryFF4&=~0x10U;}
 f.queryFF4&=~0x40U;f.movie1540=0;fields=f;e.clear();return true;
}
bool blendCabinMotion(const CabinAssets &a,CabinMotionRuntime &state,uint first,uint second,uint start,uint32 flags,float duration,byte weight,Common::String &e){
 View v;if(!stage(a,state,v,e))return false;auto s=state;Owner host(a,s,v,e);
 if(!assignControllerBlend(s.controller,&s.model,first,second,start,flags,duration,weight,Math::Vector3d(),&host))return e.empty()?fail(e,"Cabin controller blend assignment refused"):false;
 for(uint i=0;i<3;++i)s.signals.markers[i]=s.controller.markers[i];state=s;return true;
}
bool queryCabinMotionCompletion(CabinMotionRuntime &state,uint &result,Common::String &e){if(!shape(state))return fail(e,"Cabin completion has no two-slot model");auto s=state;uint r;if(!queryMotionCompletion(s.controller,&s.model,r))return fail(e,"Cabin exact487290 synchronization refused");state=s;result=r;e.clear();return true;}
bool publishCabinMotionControllerFrame(CabinMotionRuntime &state,Common::String &e){if(!shape(state))return fail(e,"Cabin frame publisher has no model");auto s=state;if(!publishMotionControllerFrame(s.controller,&s.model))return fail(e,"Cabin exact487D50 publication refused");state=s;e.clear();return true;}
bool beginCabinMotionFrame(CabinMotionRuntime &state,float units,Common::String &e){
 if(!shape(state)||state.frameOpen||!finite(units)||units<0||state.updateEpoch!=state.clockEpoch)return fail(e,"Cabin begin would overlap or double-advance a model frame");auto s=state;++s.updateEpoch;s.frameOpen=true;s.model.units=units;s.pendingModel.reset();state=s;e.clear();return true;
}
bool maintainCabinMotionFrame(const CabinAssets &a,CabinMotionRuntime &state,Common::String &e){
 View v;if(!stage(a,state,v,e))return false;if(!state.frameOpen||state.maintenanceEpoch==state.updateEpoch||state.sampledEpoch==state.updateEpoch)return fail(e,"Cabin maintenance phase is repeated/out of order");auto s=state;Owner host(a,s,v,e);
 if(!maintainMotionController(s.controller,&s.model,&host)||!host.signals())return e.empty()?fail(e,"Cabin exact487C40 maintenance refused"):false;s.maintenanceEpoch=s.updateEpoch;state=s;return true;
}
bool snapshotCabinMotionPrevious(CabinMotionRuntime &state,Common::String &e){
 if(!shape(state)||!state.frameOpen||!state.published||state.maintenanceEpoch!=state.updateEpoch||state.snapshotEpoch==state.updateEpoch||state.sampledEpoch==state.updateEpoch)return fail(e,"Cabin previous-anchor snapshot is missing/repeated/out of order");auto s=state;if(!s.currentWorldCache)return fail(e,"Cabin previous-point snapshot has no cached physical world producer");if(!snapshotCabinPartPoints5E2E60(*s.currentWorldCache,s.previousParts,e))return false;
 Common::SharedPtr<CabinMotionPose> previous(new CabinMotionPose);previous->epoch=s.currentWorldCache->epoch;previous->actorWorld=s.published->actorWorld;previous->worldJoints.resize(s.currentWorldCache->physicalJoints.size());for(uint b=0;b<previous->worldJoints.size();++b)for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)previous->worldJoints[b](r,c)=s.currentWorldCache->physicalJoints[b].words[c*4+r];s.previous=previous;s.snapshotCacheRevision=s.cacheRevision;s.snapshotEpoch=s.updateEpoch;state=s;e.clear();return true;
}
bool sampleCabinMotionModel(const CabinAssets &a,CabinMotionRuntime &state,Common::String &e){
 View v;if(!stage(a,state,v,e))return false;if(!state.frameOpen||state.maintenanceEpoch!=state.updateEpoch||state.snapshotEpoch!=state.updateEpoch||state.sampledEpoch==state.updateEpoch)return fail(e,"Cabin model sampling lacks ordered maintenance/previous anchors");auto s=state;Owner host(a,s,v,e);
 if(!refreshMotionChannels(s.refresh,s.model,host))return e.empty()?fail(e,"Cabin exact7FE5D0 refresh refused"):false;
 uint32 options=0;for(uint c=0;c<2;++c)options|=s.model.slots[c].options;s.refresh.flags=(s.refresh.flags&0xff000000)|(options&0xffffff)|(s.refresh.retainedFlags&0xffffff);
 if(s.refresh.flags&0x20000000){MotionRootState roots[2];MotionChannelSlot slots[2];for(uint c=0;c<2;++c){roots[c]=s.refresh.channels[c].roots;slots[c]=s.model.slots[c];}
  if(!sampleMotionRoots(slots,roots,2,s.model.units,host,s.actor,s.rootResult))return e.empty()?fail(e,"Cabin exact802F80 root sampling refused"):false;for(uint c=0;c<2;++c)s.refresh.channels[c].roots=roots[c];}
 if(s.model.slots[0].options&0x200)return fail(e,"Unsupported reached Cabin disabled skeletal sampling branch");
 if(!sampleCabinOrdinaryLocals(s.refresh,s.model,v.model->bones,s.jointFlags90,host,e))return false;s.sampledEpoch=s.updateEpoch;state=s;return true;
}
bool publishCabinMotionWorld(CabinMotionRuntime &state,const CabinMotionWorldPlacement &p,Common::String &e){
 if(!shape(state)||!state.frameOpen||!p.sourceWorldBound||p.sampledEpoch!=state.updateEpoch||state.transitionEpoch!=state.updateEpoch||state.worldEpoch==state.updateEpoch)return fail(e,"Cabin world publication lacks actual current-epoch affine owner");auto s=state;
 if(!worldPose(s.pendingModel,p.world,s.published,e))return false;s.currentWorldCache=cache(s,*s.published);++s.cacheRevision;s.worldEpoch=s.updateEpoch;s.frameOpen=false;state=s;e.clear();return true;
}
bool advanceCabinMotionClock(const CabinAssets &a,CabinMotionRuntime &state,Common::String &e){
 View v;if(!stage(a,state,v,e))return false;if(!state.frameOpen||state.sampledEpoch!=state.updateEpoch||state.clockEpoch==state.updateEpoch)return fail(e,"Cabin8000E0 clock is repeated or precedes local-pose sampling");auto s=state;Owner host(a,s,v,e);
 for(uint c=0;c<2;++c)if(!advanceMotionChannel(s.model.slots[c],s.model.units,c,host))return e.empty()?fail(e,"Cabin exact8000E0 clock refused"):false;s.clockEpoch=s.updateEpoch;++s.clockSteps;state=s;return true;
}
bool blendCabinMotionTransitions(const CabinAssets &a,CabinMotionRuntime &state,Common::String &e){
 View v;if(!stage(a,state,v,e))return false;if(!state.frameOpen||state.clockEpoch!=state.updateEpoch||state.transitionEpoch==state.updateEpoch)return fail(e,"Cabin7FDC00 transition is repeated or precedes8000E0");auto s=state;
 if(!applyCabinMotionTransitions(s.refresh,s.model,s.jointFlags90,e)||!nativeHierarchy(v,s,s.pendingModel,e))return false;s.transitionEpoch=s.updateEpoch;state=s;return true;
}
bool advanceCabinMotionRegistered94(const CabinAssets&a,CabinMotionRuntime&state,Common::String&e){
 auto s=state;if(!snapshotCabinMotionPrevious(s,e)||!sampleCabinMotionModel(a,s,e)||!advanceCabinMotionClock(a,s,e))return false;state=s;return true;
}
bool cabinMotionWorldJoint(const CabinMotionRuntime &s,bool previous,int32 id,uint64 epoch,Math::Matrix4 &out,bool &fallback,Common::String &e){
 if(!shape(s))return fail(e,"Cabin joint query has no runtime");auto pose=previous?s.previous:s.published;const uint64 actual=previous?s.snapshotEpoch:s.worldEpoch;
 if(!pose||actual!=epoch)return fail(e,"Cabin joint query has stale/missing current or previous pose epoch");bool root=id<0;uint physical=255;if(!root){physical=s.animationMap[uint(id)&255];root=physical==255;}
 if(!root && physical>=pose->worldJoints.size())return fail(e,"Cabin animation-ID map exceeds actual physical hierarchy");if(!previous){if(!s.currentWorldCache)return fail(e,"Cabin current joint cache producer is absent");const auto &matrix=root?s.currentWorldCache->root:s.currentWorldCache->physicalJoints[physical];for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)out(r,c)=matrix.words[c*4+r];}else out=root?pose->actorWorld:pose->worldJoints[physical];fallback=root;e.clear();return true;
}
bool cabinMotionParentFrame(const CabinMotionRuntime&s,uint64 epoch,CabinParentPoseFrame&out,Common::String&e){if(!shape(s)||!s.currentWorldCache||s.worldEpoch!=epoch||s.clockEpoch!=epoch||s.currentWorldCache->epoch!=epoch)return fail(e,"Cabin parent frame precedes complete cached world/hierarchy/clock publication");out=*s.currentWorldCache;e.clear();return true;}
} }
