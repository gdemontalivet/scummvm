/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/diningclock.h"
namespace Reevengi { namespace HD {
bool loadDiningClock(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &progress,DiningClockScene &scene,Common::String &error) {
	DiningClockScene next;next.clockX=progress.campaign.get(1,77) ? 315.8000183105469f : 252;next.goldVisible=progress.campaign.get(1,64);
	for(uint i=0;i<7;++i){const uint id=i<2 ? i+1 : i+125;const Common::String name=Common::String::format("model\\ido\\ido%03u\\ido%03u",id,id);
		if(!loadSceneActorModel(file,archive,name,next.objects[i],error))return false;}
	for(uint i=0;i<archive.entries().size();++i){const ArcEntry &entry=archive.entries()[i];
		for(uint model=0;model<2;++model)if(entry.path==Common::String::format("motion\\ido\\ido%03u",model+1)){
			Common::Array<byte> data;if(!archive.readEntry(file,i,data,error) || !decodeMotions(data,next.motions[model],error))return false;}
	}
	if(next.motions[0].empty() || next.motions[1].empty()){error="Original dining clock motion profile is absent";return false;}
	for(uint i=0;i<7;++i)if(!posePlayerWithNormals(next.objects[i].mesh,next.objects[i].bones,i==0 ? &next.motions[0][0] : i==1 && next.goldVisible ? &next.motions[1][0] : nullptr,0,next.poses[i],next.normals[i],error))return false;
	// Original ido001 body/glass explicitly bind BSBlendAlpha (MFX hash
	// 23baf). Preserve their texture alpha in this bounded software profile.
	for(auto &material:next.objects[0].materials)material.sourceAlphaBlend=(material.definition.blendState>>12)==0x23baf;
	next.loaded=true;scene=next;return true;
}
} }
