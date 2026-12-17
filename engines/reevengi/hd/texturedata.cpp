/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/texturedata.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
bool decodeTextureImage(const Common::Array<byte> &data,TextureImage &image,Common::String &error) {
	error="Unsupported or malformed Windows TEX v157 storage";
	if(data.size()<20 || data.size()>64*1024*1024 || READ_BE_UINT32(data.data())!=MKTAG('T','E','X',0))return false;
	TextureImage parsed;parsed.attributes=READ_LE_UINT32(data.data()+4);const uint32 dimensions=READ_LE_UINT32(data.data()+8);parsed.layout=READ_LE_UINT32(data.data()+12);
	if((parsed.attributes&65535)!=0x209d)return false;
	parsed.type=parsed.attributes>>28;parsed.width=(dimensions>>6)&8191;parsed.height=dimensions>>19;parsed.mipCount=dimensions&63;
	parsed.format=(parsed.layout>>8)&255;parsed.faces=parsed.layout&255;
	if((parsed.type!=2 && parsed.type!=6) || !parsed.width || !parsed.height || !parsed.mipCount || parsed.mipCount>14 ||
		((parsed.layout>>16)&8191)!=1 || parsed.faces!=(parsed.type==6?6U:1U) || (parsed.type==6&&parsed.width!=parsed.height))return false;
	// Do not duplicate clamped 1x1 levels beyond the complete dimension chain.
	uint maximum=MAX(parsed.width,parsed.height),levels=1;while(maximum>1){maximum>>=1;++levels;}if(parsed.mipCount>levels)return false;
	uint block=0;
	switch(parsed.format){
	case 19:case 20:case 25:parsed.storage=kTextureBC1;block=8;break;
	case 24:case 31:case 43:parsed.storage=kTextureBC3;block=16;break;
	case 39:case 40:parsed.storage=kTextureBGRA8;break;
	case 14:parsed.storage=kTextureR32F;break;
	default:error="Unsupported original TEX storage format";return false;
	}
	const uint table=parsed.type==6?124:16,count=parsed.faces*parsed.mipCount,tableEnd=table+count*4;
	if(tableEnd>data.size())return false;
	uint64 previousEnd=tableEnd;
	for(uint face=0;face<parsed.faces;++face)for(uint level=0;level<parsed.mipCount;++level){
		TextureMip mip;mip.face=face;mip.level=level;mip.width=MAX(1U,parsed.width>>level);mip.height=MAX(1U,parsed.height>>level);
		mip.rowPitch=block?((mip.width+3)/4)*block:mip.width*4;mip.rows=block?(mip.height+3)/4:mip.height;
		mip.size=mip.rowPitch*mip.rows;mip.offset=READ_LE_UINT32(data.data()+table+(face*parsed.mipCount+level)*4);
		const uint64 end=uint64(mip.offset)+mip.size;
		if(mip.offset<previousEnd || end>data.size()){error="Original TEX mip overlaps its table/neighbor or exceeds storage";return false;}
		previousEnd=end;parsed.mips.push_back(mip);
	}
	parsed.bytes=Common::SharedPtr<const Common::Array<byte>>(new Common::Array<byte>(data));image=parsed;error.clear();return true;
}
} }
