/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINLEGTRIG_H
#define REEVENGI_HD_CABINLEGTRIG_H
#include "cabinlegmath.h"
#include "engines/reevengi/hd/sourceeuler-body-extension.h"
namespace Reevengi { namespace HD {
class CabinLegSourcePackedXY : public CabinLegPackedXYOwner {
public:
 explicit CabinLegSourcePackedXY(SourcePackedTrigBackend backend_) : backend(backend_) {}
 SourcePackedTrigBackend backend;
 Common::String error;
 bool packedXY(float x,float y,float (&out)[4]) override {
  SourceBodyTrig value;
  if(!sourceEulerBodyTrig(Math::Vector3d(x,y,0),backend,value,error))return false;
  for(uint i=0;i<4;++i)out[i]=value.xy[i];
  return true;
 }
};
} }
#endif
