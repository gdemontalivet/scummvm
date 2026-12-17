/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/keeper.h"
namespace Reevengi { namespace HD {
bool beginKeeperEvent(KeeperEvent &event){
 if(event.active)return false;
 event=KeeperEvent();event.active=event.locked=true;event.phase=1;return true;
}
bool advanceKeeperEvent(KeeperEvent &s,float units,bool finished,bool inside,uint &actions){
 actions=0;
 if(!s.active || !(units>0) || !(units<10000))return false;
 if(s.wait>0){s.wait-=units;if(s.wait>0)return true;s.wait=0;}
 switch(s.phase){
 case 1:actions=kKeeperAlign;s.phase=2;s.wait=61;return true;
 case 2:actions=kKeeperSpawn;s.phase=3;s.wait=1;return true;
 case 3:actions=kKeeperOpen;s.counter=0;s.flags=0;s.phase=4;break;
 case 6:case 10:
  actions=kKeeperReward;s.locked=false;s.phase++;s.wait=10;return true;
 case 7:actions=kKeeperFinish;s.active=false;return true;
 case 11:s.counter+=units;s.phase=4;return true;
 default:if(s.phase!=4)return false;
 }
 if(!finished || !(s.flags&1)){
  if(s.counter>=70 && !(s.flags&1)){s.flags|=1;actions|=kKeeperRelease;}
  if(!inside && !(s.flags&2)){s.flags|=2;actions|=kKeeperRestore;s.phase=10;return true;}
  s.counter+=units;return true;
 }
 if(s.flags&2){actions|=kKeeperFinish;s.active=false;return true;}
 s.flags|=2;actions|=kKeeperRestore;s.phase=6;return true;
}
uint keeperCameraCut(const KeeperScene &scene,uint cut){
 return scene.loaded && scene.remapped ? (cut==2 ? 6:cut==4 ? 7:cut):cut;
}
bool loadKeeperScene(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &progress,KeeperScene &scene,Common::String &error){
 KeeperScene next;
 if(!loadSceneActorModel(file,archive,"model\\ido\\ido006\\ido006",next.closed,error) ||
    !loadSceneActorModel(file,archive,"model\\ido\\ido025\\ido025",next.open,error))return false;
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="motion\\ido\\ido006" && archive.entries()[i].type==0x76820d81){
  Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,error) || !decodeMotions(bytes,next.motions,error))return false;
 }
 if(next.motions.size()<2 || next.motions[0].frames<2 || next.motions[1].frames<2){error="Original Keeper closet motion0/1 is absent";return false;}
 if(!posePlayerWithNormals(next.closed.mesh,next.closed.bones,&next.motions[0],0,next.closedPose,next.closedNormals,error) ||
    !posePlayerWithNormals(next.open.mesh,next.open.bones,nullptr,0,next.openPose,next.openNormals,error))return false;
 next.opened=progress.campaign.get(1,141);next.staticOpen=next.opened;next.remapped=!next.opened;
 next.alternate=progress.character==1;next.gatePending=next.alternate && !next.opened;
 next.loaded=true;scene=next;error.clear();return true;
}
bool configureKeeperEvents(Common::Array<RoomEvent> &events,const ProgressState &progress,KeeperScene &scene,Common::String &error){
 if(events.size()!=16 || events[4].type!=0 || events[4].number!=2 || events[7].type!=4 || events[10].type!=4 || events[13].type!=0 || events[13].number!=2){error="Original Keeper room event profile differs";return false;}
 auto next=events;next[4].enabled=false;next[5].enabled=false;
 next[7].enabled=progress.campaign.get(1,141);
 if(!progress.campaign.get(3,480))next[12].enabled=false;
 if(scene.alternate)next[13].enabled=false;

 events=next;error.clear();return true;
}
} }
