/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/itembox.h"
namespace Reevengi { namespace HD {
bool itemBoxPlacement(uint stage,uint room,Math::Vector3d &position,float &yaw) {
 struct Placement {uint stage,room;float x,y,z,yaw;};
 // Original object11 (ido012), position and Euler Y from each room body:
 // 4a0e40,4ac7d0,4b9bf0,4bd390,4bedb0,4bfe10,4c7c20.
 static const Placement placements[]={
  {1,0,111,0,175.1999969482422f,3.1415927410125732f},
  {1,24,37,1,121,3.2288591861724854f},
  {3,7,-136.60000610351562f,16.200000762939453f,-1288.5f,0},
  {3,20,129.3000030517578f,100,196.90000915527344f,-1.5707963705062866f},
  {3,22,388.3675f,700,898.155f,-1.5707963705062866f},
  {3,26,44.400001525878906f,702.7000122070312f,300,-3.1415927410125732f},
  {4,3,-407.1000061035156f,0,426.8000183105469f,1.5707963705062866f},
  {5,2,280.1000061035156f,0,207.1999969482422f,1.5707963705062866f},
  {5,14,-121.2675f,0,212.5225f,3.1415927410125732f}
 };
 for(const auto &p:placements)if(stage==p.stage && room==p.room){position=Math::Vector3d(p.x,p.y,p.z);yaw=p.yaw;return true;}
 return false;
}
bool loadItemBox(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,
 const Common::Array<RoomEvent> &events,ItemBoxScene &scene,Common::String &error) {
 ItemBoxScene next;
 if(!itemBoxPlacement(stage,room,next.position,next.yaw)){scene=next;error.clear();return true;}
 uint triggers=0;
 for(const auto &event:events)if(event.type==8){
  if(!event.enabled || event.areaType!=17 || event.polygon.size()!=4){error="Original item-box trigger differs";return false;}
  ++triggers;
 }
 if(triggers!=1){error="Original item-box trigger count differs";return false;}
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="motion\\ido\\ido012" && archive.entries()[i].type==0x76820d81){
  Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,error) || !decodeMotions(bytes,next.motions,error))return false;
 }
 if(next.motions.size()!=2 || next.motions[0].frames!=62 || next.motions[1].frames!=65){error="Original item-box motions differ";return false;}
 if(!loadSceneActorModel(file,archive,"model\\ido\\ido012\\ido012",next.model,error) ||
  !posePlayerWithNormals(next.model.mesh,next.model.bones,nullptr,0,next.pose,next.normals,error))return false;
 next.loaded=true;scene=next;error.clear();return true;
}
// Source694840 selects motion1, and6946a0 emits room-bank1/cue51 after
// ten animation units. Storage opens only after motion completion (or skip).
bool beginItemBoxOpening(ItemBoxScene &s,Common::String &error){
 if(!s.loaded || s.opening || s.motions.size()!=2)return false;
 if(!posePlayerWithNormals(s.model.mesh,s.model.bones,&s.motions[1],0,s.pose,s.normals,error))return false;
 s.frame=0;s.opening=true;s.openingSound=false;return true;
}
bool advanceItemBoxOpening(ItemBoxScene &s,uint32 elapsed,bool &sound,Common::String &error){
 sound=false;if(!s.loaded || !s.opening || !elapsed)return false;
 const float frame=MIN<float>(s.motions[1].frames-1,s.frame+MIN<uint32>(elapsed,100)*.03f);
 if(!posePlayerWithNormals(s.model.mesh,s.model.bones,&s.motions[1],frame,s.pose,s.normals,error))return false;
 s.frame=frame;
 if(!s.openingSound && frame>=10){s.openingSound=true;sound=true;}
 if(frame>=s.motions[1].frames-1)s.opening=false;
 return true;
}
bool closeItemBox(ItemBoxScene &s,Common::String &error){
 if(!s.loaded)return false;
 // Source694921 assigns the null motionffff/flags80 with no blend and cue52.
 if(!posePlayerWithNormals(s.model.mesh,s.model.bones,nullptr,0,s.pose,s.normals,error))return false;
 s.opening=s.openingSound=false;s.frame=0;return true;
}
} }
