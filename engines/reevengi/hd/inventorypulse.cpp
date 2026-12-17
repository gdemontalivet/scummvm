/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/inventorypulse.h"
#include "common/endian.h"
#include "common/util.h"
#include <math.h>
namespace Reevengi { namespace HD {
bool decodeInventoryPulse(const Common::Array<byte> &image,InventoryPulseData &data,Common::String &error){
 error="Original inventory ECG tables are invalid";
 if(image.size()<64 || image.size()>32*1024*1024 || READ_LE_UINT16(image.data())!=0x5a4d)return false;
 const uint32 pe=READ_LE_UINT32(image.data()+60);
 if(uint64(pe)+24>image.size() || READ_LE_UINT32(image.data()+pe)!=0x4550 || READ_LE_UINT16(image.data()+pe+4)!=0x14c)return false;
 const uint count=READ_LE_UINT16(image.data()+pe+6),optional=READ_LE_UINT16(image.data()+pe+20);const uint64 sections=uint64(pe)+24+optional;
 if(!count || count>16 || optional<60 || sections+count*40>image.size() || READ_LE_UINT16(image.data()+pe+24)!=0x10b || READ_LE_UINT32(image.data()+pe+52)!=0x400000)return false;
 const byte *tables=nullptr;
 for(uint i=0;i<count;++i){const byte *s=image.data()+sections+i*40;const uint32 rva=READ_LE_UINT32(s+12),size=READ_LE_UINT32(s+16),raw=READ_LE_UINT32(s+20);
  if(uint64(raw)+size>image.size() || (size && raw<sections+count*40))return false;
  // Original colors c3a530..c3a58f, six sample rows c3a598..c3aa47.
  if(rva<=0x83a530 && uint64(rva)+size>=0x83aa48){if(tables)return false;tables=image.data()+raw+(0x83a530-rva);}
 }
 if(!tables)return false;
 InventoryPulseData parsed;parsed.samples.resize(300);
 for(uint row=0;row<6;++row){uint32 channels[4];for(uint c=0;c<4;++c){channels[c]=READ_LE_UINT32(tables+row*16+c*4);if(channels[c]>255)return false;}
  parsed.colors[row]=(channels[3]<<24)|(channels[0]<<16)|(channels[1]<<8)|channels[2];
 }
 for(uint i=0;i<300;++i){const float value=READ_LE_FLOAT32(tables+0x68+i*4);if(!(value>=-90 && value<=90))return false;parsed.samples[i]=value;}
 data=parsed;error.clear();return true;
}
uint inventoryPulsePeriod(uint row){static const uint periods[]={50,38,35,43,45,37};return row<6 ? periods[row] : 0;}
static void append(InventoryPulse &state,const InventoryPulseData &data,uint row,float value){
 for(uint i=49;i>0;--i){state.trace[i]=state.trace[i-1];state.colors[i]=state.colors[i-1];}
 // 542300 maps the authored angle through the source's 4096-entry sine
 // lookup. Retain its single-precision angle arithmetic and nearest index.
 volatile float angle=(value-90.0f)*11.377777099609375f;
 volatile float packed=angle+12582912.0f;float rounded=packed;uint32 bits;memcpy(&bits,&rounded,4);
 const uint index=(bits+1024)&4095;
 state.trace[0]=float(sin(double(index)*6.2831853071795864769/4096))*90.0f;
 state.colors[0]=data.colors[row];
}
bool resetInventoryPulse(InventoryPulse &state,const InventoryPulseData &data,uint row){
 if(!data.loaded() || !inventoryPulsePeriod(row))return false;
 InventoryPulse next;for(uint i=0;i<50;++i)append(next,data,row,data.samples[row*50+i]);next.initialized=true;state=next;return true;
}
bool advanceInventoryPulse(InventoryPulse &state,const InventoryPulseData &data,uint row,uint32 elapsed,bool paused){
 if(paused || !elapsed || !data.loaded() || !inventoryPulsePeriod(row) || state.clock>=1000 || state.sample>=50)return false;
 if(!state.initialized && !resetInventoryPulse(state,data,row))return false;
 state.clock+=MIN<uint32>(elapsed,100)*30;bool changed=false;
 while(state.clock>=1000){state.clock-=1000;state.sample=(state.sample+1)%inventoryPulsePeriod(row);append(state,data,row,data.samples[row*50+state.sample]);changed=true;}
 return changed;
}
} }
