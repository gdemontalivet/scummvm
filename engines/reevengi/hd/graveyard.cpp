/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/graveyard.h"
#include "math/quat.h"
namespace Reevengi {
namespace HD {
bool setCryptGate(GraveyardScene &scene,SceneMesh &collision,RoomCollisionScene &registry,bool closed,Common::String &error){
 if(!scene.gateCollision || scene.gateProxy>=registry.registry.proxies.size()){error="Original crypt gate collision owner is absent";return false;}
 auto &proxy=registry.registry.proxies[scene.gateProxy];
 if(proxy.resource!=scene.gateCollision.get()){error="Original crypt gate collision owner changed";return false;}
 if(scene.gateClosed==closed)return true;
 const auto &gate=scene.gateCollision->mesh;
 if(closed){
  scene.gateVertexStart=collision.vertices.size();scene.gateTriangleStart=collision.triangles.size();
  for(const auto &v:gate.vertices)collision.vertices.push_back(v);
  for(auto face:gate.triangles)if(collisionAttributeMatches(0x200,face.collisionFlags)){
   for(uint a=0;a<3;++a)face.vertex[a]+=scene.gateVertexStart;collision.triangles.push_back(face);
  }
 }else{
  if(collision.vertices.size()!=scene.gateVertexStart+gate.vertices.size() || collision.triangles.size()!=scene.gateTriangleStart+gate.triangles.size()){error="Crypt gate collision span changed";return false;}
  collision.vertices.resize(scene.gateVertexStart);collision.triangles.resize(scene.gateTriangleStart);
 }
 scene.gateClosed=closed;proxy.objectEnabled=closed;error.clear();return true;
}
// Original r10b events603a70/603ee0/604360/6047f0 and initializer4a7190.
static const CryptMaskProfile kMasks[] = {
 {126,50,10,6,16,3,Math::Vector3d(-843,192.5f,-3945),2.752803087f},
 {127,51,11,7,18,5,Math::Vector3d(-986,197.300003f,-4175.200195f),1.445464253f},
 {128,52,12,8,19,7,Math::Vector3d(-930,205.699997f,-4295.700195f),.893783092f},
 {125,53,13,9,17,9,Math::Vector3d(-956,190,-4049),2.012294769f}
};
const CryptMaskProfile *cryptMaskProfile(uint item) {
 for(const auto &mask:kMasks)if(mask.item==item)return &mask;
 return nullptr;
}
uint cryptMaskCount(const ProgressState &progress) {
 uint count=0;for(const auto &mask:kMasks)count+=progress.campaign.get(1,mask.bit);return count;
}
bool placeCryptMask(ProgressState &progress,uint slot) {
 if(!progress.health || !progress.campaign.get(1,49) || !progress.inventory.valid() || slot>=progress.inventory.capacity)return false;
 const auto &held=progress.inventory.slots[slot];const auto *mask=cryptMaskProfile(held.item);
 if(!mask || held.quantity!=1 || progress.campaign.get(1,mask->bit))return false;
 auto next=progress;if(!next.inventory.remove(slot) || !next.campaign.set(1,mask->bit))return false;
 next.inventory.compact();progress=next;return true;
}
bool configureCryptMaskEvents(Common::Array<RoomEvent> &events,const ProgressState &progress,Common::String &error) {
 if(events.size()<14){error="Original crypt mask regions are absent";return false;}
 for(const auto &mask:kMasks)if(events[mask.useArea].type!=11 || events[mask.useArea].number!=mask.item || events[mask.inspectArea].type || events[mask.inspectArea].number!=mask.inspectArea-4){error="Original crypt mask interaction profile differs";return false;}
 auto next=events;
 for(const auto &mask:kMasks){next[mask.useArea].enabled=!progress.campaign.get(1,mask.bit);next[mask.inspectArea].enabled=true;}
 if(next.size()>22){
  const bool all=cryptMaskCount(progress)==4,dead=progress.campaign.get(2,166),taken=progress.campaign.get(3,107);
  next[17].enabled=all && !dead;next[19].enabled=all && dead && !taken;next[22].enabled=all && dead && taken;
 }
 events=next;error.clear();return true;
}
bool poseCryptCoffin(GraveyardScene &scene,uint stage,float frame,Common::String &error) {
 if(stage>4 || scene.coffinMotions.size()!=4 || !(frame>=0)){error="Invalid crypt coffin stage";return false;}
 const auto &clip=scene.coffinMotions[stage ? stage-1:0];
 if(!clip.frames){error="Original coffin clip is empty";return false;}
 const float sample=MIN<float>(frame,clip.frames-1);
 const MotionTrack *translation=nullptr,*rotation=nullptr;
 for(const auto &track:clip.tracks)if(track.boneId==255){
  if(track.usage==3){if(rotation)return false;rotation=&track;}
  if(track.usage==4){if(translation)return false;translation=&track;}
 }
 if(!translation || !rotation || translation->keys.empty() || rotation->keys.empty()){error="Original coffin world-root channels are absent";return false;}
 Common::Array<Math::Vector3d> vertices,normals;Common::Array<Math::Matrix4> bones;
 if(!posePlayer(scene.coffin.mesh,scene.coffinBones,&clip,sample,vertices,error,false,&bones) || !poseNormals(scene.coffin.mesh,scene.coffinBones,bones,normals))return false;
 const auto root=sampleTrack(*translation,sample);const auto q=sampleTrack(*rotation,sample);
 const auto matrix=Math::Quaternion(q).toMatrix();
 for(auto *values:{&vertices,&normals})for(auto &v:*values)matrix.transform(&v,false);
 scene.coffinPose=vertices;scene.coffinNormals=normals;scene.coffinPosition=Math::Vector3d(root.x(),root.y(),root.z());
 // Source606ba0 explicitly fixes the landed coffin position on re-entry.
 if(stage==4 && frame>=clip.frames-1)scene.coffinPosition=Math::Vector3d(268.22045898f,21.81720543f,-4169.26123047f);
 const uint joints[]={4,5,1,3};
 for(uint c=0;c<4;++c){if(joints[c]>=bones.size()){error="Original coffin chain attachment bone is absent";return false;}
  auto p=bones[joints[c]].getPosition();matrix.transform(&p,false);scene.suspension.attachment[c]=p+scene.coffinPosition;
 }
 scene.suspension.stage=stage;
 if(!scene.suspension.initialized && !updateCryptChains(scene,0,error))return false;
 error.clear();return true;
}
bool beginTombOpening(TombOpening &state, const ProgressState &progress, uint slot) {
	if (state.active() || state.opened || progress.campaign.get(1,0x31) || !progress.health ||
	    !progress.inventory.valid() || slot>=progress.inventory.capacity || progress.inventory.slots[slot].item!=28 ||
	    progress.inventory.slots[slot].quantity!=1) return false;
	TombOpening next; next.phase=1; next.wait=30; next.slot=slot; state=next; return true;
}
bool advanceTombOpening(TombOpening &state, uint elapsed, TombStep &step) {
	if (!state.active() || state.phase>3 || !elapsed || state.opened ||
	    !(state.wait>=0 && state.wait<=30 && state.z<=-2588 && state.z>=-2900)) return false;
	TombOpening next=state; TombStep result; float units=MIN<uint>(elapsed,100)*0.03f;
	while (units>0.00001f && next.active()) {
		if (next.phase<3) {
			const float used=MIN(units,next.wait); units-=used; next.wait-=used;
			if (next.wait>0.00001f) break;
			if (next.phase==1) { next.phase=2; next.wait=30; result.inserted=true; }
			else { next.phase=3; result.sliding=true; }
		} else {
			// uEventR10b 0x606a92: tomb moves -2 Z per source unit.
			next.z-=2*units; units=0;
			if (!next.collisionChanged && next.z<-2800) { next.collisionChanged=true; result.collision=true; }
			if (next.z<=-2890) { next.phase=0; next.opened=true; result.finished=true; }
		}
	}
	state=next; step=result; return true;
}
bool commitTombOpening(const TombOpening &state, ProgressState &progress) {
	if (!state.opened || state.active() || !state.collisionChanged || progress.campaign.get(1,0x31) ||
	    !progress.inventory.valid() || state.slot>=progress.inventory.capacity || progress.inventory.slots[state.slot].item!=28 ||
	    progress.inventory.slots[state.slot].quantity!=1) return false;
	ProgressState next=progress;
	if (!next.inventory.remove(state.slot) || !next.campaign.set(1,0x31)) return false;
	progress=next; return true;
}
} // namespace HD
} // namespace Reevengi
