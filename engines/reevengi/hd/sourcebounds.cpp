/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sourcebounds.h"
#include "common/endian.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool decodeSourceModelBounds210(const Common::Array<byte> &data,SourceModelBounds &out,Common::String &e) {
 e="Source model bounds require an intact MOD210 header";
 if(data.size()<128||READ_BE_UINT32(data.data())!=MKTAG('M','O','D',0)||READ_LE_UINT16(data.data()+4)!=210)return false;
 SourceModelBounds next;
 for(uint i=0;i<4;++i)next.sphere[i]=READ_LE_FLOAT32(data.data()+0x40+i*4);
 for(uint i=0;i<3;++i){
  next.minimum[i]=READ_LE_FLOAT32(data.data()+0x50+i*4);
  next.maximum[i]=READ_LE_FLOAT32(data.data()+0x60+i*4);
 }
 e="Source model bounds are nonfinite";
 for(float v:next.sphere)if(!std::isfinite(v))return false;
 for(float v:next.minimum)if(!std::isfinite(v))return false;
 for(float v:next.maximum)if(!std::isfinite(v))return false;
 out=next;e.clear();return true;
}
} }
