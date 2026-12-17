/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/motionresources.h"
#include "common/endian.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool number(float value){return std::isfinite(value);}
bool decodeMotionChannelResources(const Common::Array<byte> &data,
 Common::Array<MotionChannelResource> &resources,Common::String &error){
 error="Unsupported or malformed LMT67 channel resources";
 if(data.size()<8 || memcmp(data.data(),"LMT\0",4) || READ_LE_UINT16(data.data()+4)!=67)return false;
 const uint count=READ_LE_UINT16(data.data()+6),tableEnd=8+count*4;
 if(!count || count>512 || tableEnd>data.size())return false;
 Common::Array<MotionChannelResource> next;next.resize(count);uint totalRuns=0;
 for(uint clip=0;clip<count;++clip){
  const uint32 offset=READ_LE_UINT32(data.data()+8+clip*4);if(!offset)continue;
  if(offset<tableEnd || uint64(offset)+64>data.size())return false;
  const byte *header=data.data()+offset;auto &resource=next[clip];
  resource.frames=READ_LE_UINT32(header+8);resource.loopFrame=int32(READ_LE_UINT32(header+12));
  if(!resource.frames || resource.frames>10000 || resource.loopFrame< -1 || resource.loopFrame>=int(resource.frames))return false;
  for(uint axis=0;axis<3;++axis){const float value=READ_LE_FLOAT32(header+0x10+axis*4);if(!number(value))return false;resource.rootTranslationDelta.getData()[axis]=value;}
  for(uint axis=0;axis<4;++axis){const float value=READ_LE_FLOAT32(header+0x20+axis*4);if(!number(value))return false;resource.rootRotationDelta.getData()[axis]=value;}
  resource.motionFlags=READ_LE_UINT16(header+0x30);resource.auxiliaryFlags=READ_LE_UINT16(header+0x32);
  resource.auxiliaryCount=resource.auxiliaryFlags&31;resource.auxiliaryOffset=READ_LE_UINT32(header+0x38);
  if(resource.auxiliaryCount && (!resource.auxiliaryOffset || uint64(resource.auxiliaryOffset)+resource.auxiliaryCount*12>data.size()))return false;
  const uint32 streams=READ_LE_UINT32(header+0x34);
  if(!streams || streams<tableEnd || uint64(streams)+4*72>data.size())return false;
  for(uint lane=0;lane<4;++lane){
   const byte *descriptor=data.data()+streams+lane*72;
   // These descriptor fields have not yet been translated. All installed
   // em30 descriptors are zero here; other resource owners must not vanish.
   for(uint byteIndex=0;byteIndex<64;++byteIndex)if(descriptor[byteIndex]){
    error="Unsupported LMT channel descriptor prefix";return false;
   }
   const uint32 runs=READ_LE_UINT32(descriptor+64),array=READ_LE_UINT32(descriptor+68);
   if(runs>100000 || totalRuns+runs>500000 || (runs && (array<tableEnd || uint64(array)+uint64(runs)*8>data.size())))return false;
   totalRuns+=runs;int64 duration=0;
   for(uint run=0;run<runs;++run){
    const byte *record=data.data()+array+run*8;MotionChannelMarkerRun parsed;
    parsed.value=READ_LE_UINT32(record);parsed.duration=int32(READ_LE_UINT32(record+4));
    if(parsed.duration<0 || (duration+=parsed.duration)>2147483647)return false;
    resource.markerRuns[lane].push_back(parsed);
   }
  }
  resource.bound=true;
 }
 resources=next;error.clear();return true;
}
bool bindMotionChannelResource(const MotionChannelResource &resource,MotionChannelSlot &slot){
 if(!resource.bound || !resource.frames || resource.frames>10000 || resource.loopFrame< -1 || resource.loopFrame>=int(resource.frames))return false;
 auto next=slot;next.end=float(resource.frames-1);next.loop=resource.loopFrame<0 ? 0.f:float(resource.loopFrame);
 //7fe290 initializes slot58 to zero; refresh7fed20 then binds header+c.
 if(resource.loopFrame<0)next.options|=4;
 if(resource.motionFlags&1)next.options|=0x4000;
 if(resource.motionFlags&2)next.options|=0x100000;
 for(uint lane=0;lane<4;++lane){
  int64 duration=0;for(const auto &run:resource.markerRuns[lane])if(run.duration<0 || (duration+=run.duration)>2147483647)return false;
  next.markerRuns[lane]=resource.markerRuns[lane];
 }
 next.markerStreamsBound=true;slot=next;return true;
}
static float add32(float a,float b){volatile float result=a+b;return result;}
static float subtract32(float a,float b){volatile float result=a-b;return result;}
bool advanceIdentityMotionRootTranslation(Math::Vector3d &accumulated,
 const Math::Vector3d &delta,bool reverse,uint count){
 if(count>100000)return false;
 auto next=accumulated;
 for(uint axis=0;axis<3;++axis){
  const float start=accumulated.getData()[axis],step=delta.getData()[axis];
  if(!number(start) || !number(step))return false;
  if(!count)continue;
  float value=reverse ? start:subtract32(start,step),correction=0;
  if(!number(value))return false;
  for(uint wrap=reverse ? 0:1;wrap<count;++wrap){
   correction=reverse ? add32(correction,step):subtract32(correction,step);
   if(!number(correction))return false;
  }
  value=add32(value,correction);if(!number(value))return false;
  next.getData()[axis]=value;
 }
 accumulated=next;return true;
}
} }
