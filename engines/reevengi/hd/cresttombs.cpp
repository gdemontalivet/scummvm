/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cresttombs.h"
#include "common/file.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
// r312 initializer4bc2a0, use handlers63c110/63c460..63e1d0.
static const CrestProfile kCrests[]={{56,110,58,5,4},{59,111,59,6,3},{58,112,60,4,2}};
const CrestProfile *crestProfile(uint item){for(const auto &p:kCrests)if(p.item==item)return &p;return nullptr;}
uint fittedTombCrests(const ProgressState &p){uint count=0;for(const auto &c:kCrests)count+=p.campaign.get(1,c.placed);return count;}
bool fitTombCrest(ProgressState &p,uint slot,bool back){
 if(!p.health || !p.inventory.valid() || slot>=p.inventory.capacity)return false;
 const auto &held=p.inventory.slots[slot];if(held.quantity!=1)return false;
 const auto *c=crestProfile(held.item);auto next=p;
 if(held.item==57){
  if(back || p.campaign.get(1,61) || p.campaign.get(1,56))return false;
  next.campaign.set(1,61);next.campaign.set(3,113,false);
 }else{
  if(!c || !p.campaign.get(3,c->collected) || p.campaign.get(1,c->placed))return false;
  if(back){if(!p.campaign.get(1,56))return false;next.campaign.set(3,c->collected,false);}
  else {if(!p.campaign.get(6,c->item) || p.campaign.get(1,57))return false;next.campaign.set(1,c->placed);}
 }
 if(!next.inventory.remove(slot))return false;next.inventory.compact();p=next;return true;
}
bool takeTombItem(ProgressState &p,uint item){
 if(!p.health || !p.inventory.valid())return false;
 auto next=p;const auto *c=crestProfile(item);uint bit=0;
 if(c){if(!p.campaign.get(1,56) || p.campaign.get(3,c->collected) || p.campaign.get(1,c->placed))return false;bit=c->collected;}
 else if(item==11){if(!p.campaign.get(1,57) || p.campaign.get(3,109))return false;bit=109;}
 else if(item==57){if(!p.campaign.get(1,61) || p.campaign.get(3,113))return false;bit=113;next.campaign.set(1,61,false);}
 else return false;
 if(next.inventory.count(item) || next.itemBox.count(item) || !next.inventory.add(item))return false;
 if(item==11)for(auto &slot:next.inventory.slots)if(slot.item==11)slot.ammunition=6;
 next.campaign.set(3,bit);p=next;return true;
}
bool stepCrestTombPitch(float &pitch,bool opening){
 const float step=.01745329238f;
 pitch=opening ? MIN(kCrestTombOpenPitch,pitch+step):MAX(kCrestTombClosedPitch,pitch-step);
 return pitch==(opening ? kCrestTombOpenPitch:kCrestTombClosedPitch);
}
Math::Vector3d crestPanelOrigin(uint panel){return Math::Vector3d(panel ? -165.0380096f:60.26099777f,27.5f,68);}
bool configureCrestTombs(Common::Array<RoomEvent> &events,const ProgressState &p,Common::String &e){
 if(events.size()!=16){e="Original r312 crest areas are absent";return false;}
 for(uint i=0;i<12;++i){const uint type=i<4 || i>=9 ? 11:i<8 ? 4:0;
  const uint items[]={56,58,59,57,0,0,0,0,1,56,58,59};
  if(events[i].type!=type || events[i].number!=items[i] || events[i].polygon.size()!=4){e="Original r312 crest interaction profile differs";return false;}
 }
 auto next=events;
 for(uint i=0;i<16;++i)next[i].enabled=true;
 next[3].enabled=!p.campaign.get(1,61) && !p.campaign.get(1,56);
 next[7].enabled=p.campaign.get(1,57) && !p.campaign.get(3,109);
 next[14].enabled=p.campaign.get(1,61) && !p.campaign.get(1,56) && !p.campaign.get(3,113);
 for(const auto &c:kCrests){next[c.area].enabled=p.campaign.get(1,56) && !p.campaign.get(3,c.collected);}
 events=next;e.clear();return true;
}
bool loadCrestTombs(Common::SeekableReadStream &file,const ArcIndex &archive,const Common::Path &game,uint stage,uint room,const ProgressState &p,CrestTombsScene &scene,Common::String &e){
 CrestTombsScene next;if(stage!=3 || room!=0x12){scene=next;return true;}
 for(uint i=0;i<2;++i){const auto name=Common::String::format("ido%03u",41+i);
  if(!loadSceneActorModel(file,archive,"model\\ido\\"+name+"\\"+name,next.panels[i],e) || next.panels[i].bones.size()<5 || !posePlayer(next.panels[i].mesh,next.panels[i].bones,nullptr,0,next.pose[i],e,false,&next.joints[i]) || !poseNormals(next.panels[i].mesh,next.panels[i].bones,next.joints[i],next.normals[i]))return false;
  next.pitch[i]=p.campaign.get(1,i ? 56:57) ? kCrestTombOpenPitch:kCrestTombClosedPitch;
 }
 const uint items[]={56,59,58,57,11};
 for(uint i=0;i<5;++i){Common::File f;ArcIndex a;const auto id=Common::String::format("i%03u",items[i]);
  if(!f.open(Common::FSNode(game.join("nativePC/arc/model/item/"+id+"p.arc"))) || !a.load(f,e) || !loadSceneActorModel(f,a,"model\\item\\"+id+"\\"+id+"p",next.props[i],e))return false;
 }
 next.loaded=true;scene=next;e.clear();return true;
}
} }
