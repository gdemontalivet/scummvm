/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionbinding.h"
#include "common/endian.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float product(float a,float b){volatile float r=a*b;return r;}
static bool valid(float v){return std::isfinite(v);}
static bool valid(const Math::Vector3d &v){return valid(v.x()) && valid(v.y()) && valid(v.z());}
static bool valid(const Math::Vector4d &v){return valid(v.x()) && valid(v.y()) && valid(v.z()) && valid(v.w());}
static Math::Vector4d inverse(const Math::Vector4d&q){
 const float n=(product(q.w(),q.w())+product(q.z(),q.z()))+(product(q.x(),q.x())+product(q.y(),q.y()));
 if(!(n>0))return Math::Vector4d(0,0,0,1);
 const float s=1/n;return Math::Vector4d(-product(q.x(),s),-product(q.y(),s),-product(q.z(),s),product(q.w(),s));
}
static Math::Vector4d multiply(const Math::Vector4d&a,const Math::Vector4d&b){
 return Math::Vector4d(((product(a.x(),b.w())+product(a.w(),b.x()))+product(a.y(),b.z()))-product(a.z(),b.y()),
 ((product(a.w(),b.y())+product(a.y(),b.w()))+product(a.z(),b.x()))-product(a.x(),b.z()),
 ((product(a.w(),b.z())+product(a.z(),b.w()))+product(a.x(),b.y()))-product(a.y(),b.x()),
 ((product(a.w(),b.w())-product(a.x(),b.x()))-product(a.y(),b.y()))-product(a.z(),b.z()));
}
static float readerWeight(const MotionRefreshReader&r){uint32 w=r.words[3];float f;memcpy(&f,&w,4);return f;}
static void bindReader(MotionRefreshReader&r,const MotionBindingTrack&t){r.words[0]=t.handle;r.words[1]=0;r.words[2]=t.initialDataOffset;memcpy(&r.words[3],&t.weight,4);}
class RootHost:public MotionRootSampleHost {
 MotionBindingHost &_host;MotionRefreshState &_state;
public:RootHost(MotionBindingHost &h,MotionRefreshState&s):_host(h),_state(s){}
 bool sampleRoot(uint c,float f,Math::Vector3d&p,Math::Vector4d&q){return _host.sampleRoot(_state,c,f,p,q);}
};
bool bindOrdinaryMotionChannel(MotionRefreshState &state,MotionControllerModel &model,uint channel,
 const MotionChannelResource *resource,const Common::Array<MotionBindingTrack>&tracks,const byte *mapping,uint capacity,MotionBindingHost&host){
 if(state.channelCount>4 || channel>=state.channelCount || state.bones.size()>4096 || state.channels[channel].bones.size()!=state.bones.size())return false;
 if(!resource)return true;
 if(!mapping || tracks.size()>100000)return false;
 for(const auto&t:tracks)if(t.mode || !valid(t.weight) || !t.handle || (mapping[t.bone]!=255 && mapping[t.bone]>=state.bones.size()))return false;
 auto next=state;auto controller=model;auto &slot=motionRefreshSlot(next,controller,channel);auto &data=next.channels[channel];
 if(!bindMotionChannelResource(*resource,slot))return false;
 data.positionReader=MotionRefreshReader();data.rotationReader=MotionRefreshReader();
 data.auxiliaryCount=MIN(capacity,resource->auxiliaryCount);data.auxiliaryOffset=resource->auxiliaryOffset;
 for(const auto&t:tracks){
  const uint index=mapping[t.bone];MotionRefreshBoneChannel *bone=index==255 ? nullptr:&data.bones[index];
  if(t.service<=2 && bone){bindReader(bone->readers[t.service],t);if(t.service==2)slot.options|=0x40;}
  else if(t.service==3)bindReader(data.rotationReader,t);
  else if(t.service==4)bindReader(data.positionReader,t);
  if(!bone)continue;
  auto &joint=next.bones[index];if(joint.mode!=0){joint.mode=0;joint.position=joint.bindPosition;}
  for(uint service=0;service<3;++service){const float weight=readerWeight(bone->readers[service]);if(weight!=0){bone->flags|=1<<service;if(weight==1)bone->flags|=0x10<<service;}}
 }
 Math::Vector3d start,end;Math::Vector4d startQ,endQ;
 if(!(slot.options&8)){
  if(!host.sampleRoot(next,channel,slot.loop,start,startQ) || !valid(start))return false;
  if(!host.sampleRoot(next,channel,slot.end,end,endQ) || !valid(end))return false;
  data.loopPosition=end-start;
 }else data.loopPosition=Math::Vector3d();
 if(!(slot.options&0x1000)){
  if(!host.sampleRoot(next,channel,slot.loop,start,startQ) || !valid(startQ))return false;
  if(!host.sampleRoot(next,channel,slot.end,end,endQ) || !valid(endQ))return false;
  data.loopRotation=multiply(inverse(startQ),endQ);
 }else data.loopRotation=Math::Vector4d(0,0,0,1);
 if(slot.options&0x8100){data.loopPosition.x()=-data.loopPosition.x();data.loopRotation.y()=-data.loopRotation.y();data.loopRotation.z()=-data.loopRotation.z();}
 data.roots.positionWeight=readerWeight(data.positionReader);data.roots.rotationWeight=readerWeight(data.rotationReader);
 RootHost rootHost(host,next);if(!bindMotionRootState(slot,channel,model.units,rootHost,data.roots))return false;
 if(!valid(data.loopPosition) || !valid(data.loopRotation))return false;
 state=next;model=controller;return true;
}
} }
