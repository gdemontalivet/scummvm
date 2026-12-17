/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/shotgun.h"
namespace Reevengi { namespace HD {
uint shotgunRackItem(const ProgressState &p) {
 if(!p.campaign.get(1,108) || p.campaign.get(1,109))return 6;
 return p.campaign.get(1,110) ? 75 : 0;
}
bool takeRackGun(ProgressState &p,uint item) {
 if(p.shotgunRackRounds>6 || !p.health || !p.inventory.valid() || (item!=6 && item!=75) || shotgunRackItem(p)!=item || p.inventory.count(item))return false;
 Inventory bag=p.inventory;
 if(!bag.add(item))return false;
 if(item==6)for(uint i=0;i<bag.capacity;++i)if(bag.slots[i].item==6)bag.slots[i].ammunition=p.shotgunRackRounds;
 p.inventory=bag;p.campaign.set(1,108);p.campaign.set(1,item==6 ? 109 : 110,false);p.campaign.set(3,item==6 ? 207 : 208);
 return true;
}
bool placeRackGun(ProgressState &p,uint slot) {
 if(p.shotgunRackRounds>6 || !p.health || !p.inventory.valid() || slot>=p.inventory.capacity || shotgunRackItem(p))return false;
 const InventorySlot gun=p.inventory.slots[slot];
 if((gun.item!=6 && gun.item!=75) || gun.quantity!=1)return false;
 Inventory bag=p.inventory;if(!bag.remove(slot))return false;
 if(gun.item==6)p.shotgunRackRounds=gun.ammunition;
 p.inventory=bag;p.campaign.set(1,gun.item==6 ? 109 : 110);p.campaign.set(3,gun.item==6 ? 207 : 208,false);
 if(p.equippedWeapon==gun.item)p.equippedWeapon=0;
 return true;
}
bool startCeilingTrap(const ProgressState &p,CeilingTrap &trap) {
 if(!p.health || shotgunRackItem(p) || trap.unsafe())return false;
 trap=CeilingTrap();trap.phase=CeilingTrap::kWarning;return true;
}
bool advanceCeilingTrap(CeilingTrap &trap,float units) {
 if(!(units>0 && units<=3) || trap.phase==CeilingTrap::kSafe || trap.phase==CeilingTrap::kDead)return false;
 if(trap.phase==CeilingTrap::kWarning){trap.phase=CeilingTrap::kLower;trap.height-=1000;}
 const float low=1351.2979736328125f-1000-169.8000030517578f;
 if(trap.phase==CeilingTrap::kLower){
  trap.height=MAX(low,trap.height-units*.30000001192092896f);
  if(trap.height<=low){trap.phase=CeilingTrap::kCrush;trap.remaining=100;}
 }else if(trap.phase==CeilingTrap::kCrush){
  trap.height-=units*.30000001192092896f;trap.remaining-=units;
  if(trap.remaining<=0){trap.height=low-30;trap.phase=CeilingTrap::kDead;}
 }
 return true;
}
bool poseShotgunRack(ShotgunRoomScene &s,Common::String &error) {
 if(!s.loaded || !s.rack || s.motion>=s.motions.size())return false;
 const MotionClip &clip=s.motions[s.motion];
 if(!posePlayerWithNormals(s.model.mesh,s.model.bones,&clip,s.frame,s.pose,s.normals,error))return false;
 Common::Array<Math::Vector3d> vertices;Common::Array<Math::Matrix4> matrices;
 if(!posePlayer(s.model.mesh,s.model.bones,&clip,s.frame,vertices,error,false,&matrices) || matrices.size()<2){error="Shotgun rack attachment is absent";return false;}
 // Source60f460 reads joint1's world translation, plus6 (Shotgun) or4
// (Broken Shotgun). Both items have yaw90 degrees, no guessed screen offsets.
 s.attachment=Math::Vector3d();matrices[1].transform(&s.attachment,true);s.attachment+=s.position;
 return true;
}
bool loadShotgunRoom(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &p,ShotgunRoomScene &scene,Common::String &error) {
 ShotgunRoomScene next;
 if(stage!=1 || (room!=0x15 && room!=0x16)){scene=next;error.clear();return true;}
 next.rack=room==0x16;
 next.position=next.rack ? Math::Vector3d(525,180,454.5f) : Math::Vector3d(-183,1351.2979736328125f,200);
 const Common::String resource=next.rack ? "model\\ido\\ido008\\ido008" : "model\\ido\\ido007\\ido007";
 if(!loadSceneActorModel(file,archive,resource,next.model,error))return false;
 if(next.rack){
  for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="motion\\ido\\ido008"){
   Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,error) || !decodeMotions(bytes,next.motions,error))return false;
  }
  if(next.motions.size()!=2 || !next.motions[0].frames || !next.motions[1].frames){error="Original Shotgun rack motions are absent";return false;}
  next.motion=shotgunRackItem(p) ? 0 : 1;next.frame=next.motions[next.motion].frames-1;
  next.loaded=true;if(!poseShotgunRack(next,error))return false;
 }else{
  if(!posePlayerWithNormals(next.model.mesh,next.model.bones,nullptr,0,next.pose,next.normals,error))return false;
  startCeilingTrap(p,next.trap);next.loaded=true;
 }
 scene=next;error.clear();return true;
}
} }
