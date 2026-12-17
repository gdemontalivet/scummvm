/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/tiger.h"
namespace Reevengi { namespace HD {
uint tigerOpenSide(const ProgressState &p){return p.campaign.get(1,132) ? 74:p.campaign.get(1,133) ? 73:0;}
bool placeTigerGem(ProgressState &p,uint slot){
 if(tigerOpenSide(p) || p.campaign.get(1,131) || slot>=p.inventory.capacity)return false;
 const uint item=p.inventory.slots[slot].item;if(item!=73 && item!=74)return false;
 const uint flag=item==73 ? 129:130;if(p.campaign.get(1,flag))return false;
 auto next=p;if(!next.inventory.remove(slot))return false;next.inventory.compact();next.campaign.set(1,flag);p=next;return true;
}
float tigerTurnOffset(float frame,float direction){
 if(!(frame>=0 && frame<=100000 && (direction==1 || direction==-1)))return 0;
 // 609b90 builds a cumulative213-key curve from these source increments.
 float keys[214];keys[0]=0;
 for(uint i=0;i<213;++i){const float step=i<70 ? i*.0002300000051036477f:i<113 ? .01600000075995922f:i<183 ? (183-i)*.0002300000051036477f:i<203 ? -.003000000026077032f:.0012000000569969416f;keys[i+1]=keys[i]+step;}
 const float f=MIN(frame,213.f);const uint at=MIN<uint>(uint(f),212);return (keys[at]+(keys[at+1]-keys[at])*(f-at))*direction;
}
bool configureTigerEvents(Common::Array<RoomEvent> &events,const ProgressState &p,Common::String &error){
 if(events.size()!=8 || events[0].type!=11 || events[0].number!=72 || events[1].type!=11 || events[1].number!=73 || events[2].type!=11 || events[2].number!=74 || events[3].type!=10 || events[4].type!=4 || events[7].type!=4){error="Original tiger interaction profile differs";return false;}
 auto next=events;const uint open=tigerOpenSide(p);next[0].enabled=false; // Red's snake trap has its own unfinished executor.
 next[1].enabled=!open && !p.campaign.get(1,129) && !p.campaign.get(1,131);next[2].enabled=!open && !p.campaign.get(1,130) && !p.campaign.get(1,131);next[3].enabled=!open;
 next[4].enabled=open==73;next[7].enabled=open==74;events=next;error.clear();return true;
}
Math::Vector3d tigerAttachment(const Math::Vector3d &v,float yaw){return Math::Vector3d(-27.4394989f,0,-.24f)+Math::Vector3d(v.x()*cosf(yaw)+v.z()*sinf(yaw),v.y(),v.z()*cosf(yaw)-v.x()*sinf(yaw));}
bool loadTiger(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &p,TigerScene &scene,Common::String &error){
 TigerScene next;if(stage!=1 || room!=13){scene=next;return true;}
 if(!loadSceneActorModel(file,archive,"model\\ido\\ido016\\ido016",next.statue,error) || !posePlayerWithNormals(next.statue.mesh,next.statue.bones,nullptr,0,next.pose,next.normals,error))return false;
 next.loaded=true;const uint open=tigerOpenSide(p);next.yaw=open==73 ? -1.799999952f:open==74 ? 1.799999952f:0;scene=next;return true;
}
} }
