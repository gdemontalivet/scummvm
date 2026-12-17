/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/hashmap.h"
#include "common/fs.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyResidenceControlAccess(){
 const auto fail=[&](const char*m){warning("HD Residence control access detail: %s",_status.c_str());_status=m;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=_automaticMotion=true;
 const auto dismiss=[&](){for(uint i=0;i<30&&!_dialogPages.empty();++i){_dialogRevealAll=true;closeDialog(true);}};
 const auto walk=[&](uint target){
  if(target>=_doors.size()||!_doors[target].enabled)return false;
  Math::Vector3d center;for(const auto&p:_doors[target].polygon)center+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);
  const auto heading=[&](const Math::Vector3d&p){return atan2f(center.x()-p.x(),center.z()-p.z());};
  const auto reached=[&](const Math::Vector3d&p){return facingDoor(_doors,p,heading(p))==int(target);};
  struct Node{Math::Vector3d p;int x=0,z=0,parent=-1;};Common::Array<Node> nodes;Common::HashMap<uint,int> seen;
  const auto origin=_playerPosition;const auto key=[](int x,int z,float y){return uint(((int(floorf(y/20))+256)*321+x+160)*321+z+160);};Node start;start.p=origin;nodes.push_back(start);seen[key(0,0,origin.y())]=0;int end=-1;
  for(uint at=0;at<nodes.size()&&end<0;++at){const auto current=nodes[at];if(reached(current.p)){end=at;break;}
   for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz){if((!dx&&!dz)||abs(current.x+dx)>160||abs(current.z+dz)>160)continue;
    Node n;n.x=current.x+dx;n.z=current.z+dz;n.parent=at;const float x=origin.x()+n.x*15,z=origin.z()+n.z*15;n.p=current.p;moveInRoom(_collisionMesh,n.p,Math::Vector3d(x-n.p.x(),0,z-n.p.z()));const uint k=key(n.x,n.z,n.p.y());
    if(fabsf(n.p.x()-x)>1||fabsf(n.p.z()-z)>1||seen.contains(k))continue;seen[k]=nodes.size();nodes.push_back(n);
   }
  }
  if(end<0){float closest=1e20f,low=1e20f,high=-1e20f;Math::Vector3d near;
   for(const auto&n:nodes){low=MIN(low,n.p.y());high=MAX(high,n.p.y());const auto d=n.p-center;const float distance=d.x()*d.x()+d.z()*d.z();if(distance<closest){closest=distance;near=n.p;}}
   debug("HD Residence control access: no walking path to r%u%02x ADR%u from %.2f,%.2f,%.2f (%u nodes), height %.2f..%.2f closest %.2f,%.2f,%.2f target %.2f,%.2f",_stage,_room,target,origin.x(),origin.y(),origin.z(),nodes.size(),low,high,near.x(),near.y(),near.z(),center.x(),center.z());return false;}
  Common::Array<Math::Vector3d> reverse,path;for(int n=end;n>=0;n=nodes[n].parent)reverse.push_back(nodes[n].p);for(uint n=reverse.size();n>0;--n)path.push_back(reverse[n-1]);uint point=0;
  for(uint tick=0;tick<6000;++tick){if(reached(_playerPosition)){_keys[0]=false;_playerYaw=heading(_playerPosition);return updatePose();}
   while(point+1<path.size()&&(path[point]-_playerPosition).length()<5)++point;const auto d=path[point]-_playerPosition;_playerYaw=atan2f(d.x(),d.z());_keys[0]=true;updateGameplayStep(33);_keys[0]=false;
  }return false;
 };
 for(uint ch=0;ch<2;++ch){
  //The key is earned by the existing bathtub route, copied into private saves.
  //Only the r40e entry is an isolated doorway fixture; lower crates/sharks and
  //control-room ladder/pump tasks are not claimed as earned/completed here.
  const auto prefix=Common::String::format("residence-control-owned-%u",ch);
  if(!loadProgress(prefix.c_str())||_progress.character!=ch||!_progress.inventory.count(110)||!_progress.campaign.get(3,340)||_progress.campaign.get(4,42))return fail("Earned Control Room Key checkpoint is absent or already unlocked");
  const auto entry=Math::Vector3d(-13.481696128845215f,800,-1182.365966796875f);
  if(!loadRoom(4,0x0e,&entry,0,0,nullptr,true))return fail("Cannot enter Aqua Ring fixture at the original ADR");
  uint playerFaces=0,enemyFaces=0,playerExcluded=0;
  for(const auto&t:_roomCollision->resources[0].mesh.triangles){if(collisionAttributeMatches(0x200,t.collisionFlags))++playerFaces;else ++playerExcluded;if(collisionAttributeMatches(0x100,t.collisionFlags))++enemyFaces;}
  if(!playerExcluded||!playerFaces||!enemyFaces||_collisionMesh.triangles.size()!=playerFaces||enemyRoomCollision().triangles.size()!=enemyFaces)return fail("Aqua Ring lost distinct source player/enemy collision views");
  for(const auto&t:_collisionMesh.triangles)if(!collisionAttributeMatches(0x200,t.collisionFlags))return fail("Aqua Ring still uses an enemy-only surface for player walking");
  if(!walk(1))return fail("Cannot walk from Aqua Ring entry to Control Room door");
  const auto bag=_progress.inventory;for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==110)_progress.inventory.remove(i);
  useDoor();if(_stage!=4||_room!=0x0e||_dialogPages.empty()||_progress.campaign.get(4,42))return fail("Control Room door did not require the earned key");dismiss();_progress.inventory=bag;
  useDoor();dismiss();if(!_progress.campaign.get(4,42)||_stage!=4||_room!=0x0e)return fail("Control Room key did not unlock source door/page42");
  useDoor();if(_stage!=4||_room!=0x11){warning("HD Residence control access entry notice: %s",_notice.c_str());return fail("Unlocked Aqua Ring door could not load Control Room");}
  if(_cameras.size()!=37||_events.size()!=21||_events[0].type!=7||_events[4].type!=7)return fail("Control Room entrance or authored ladders differ");
  if(_progress.campaign.get(1,320))return fail("Room entry incorrectly drained Aqua Ring");
  if(ConfMan.hasKey("hd_transition_capture")){draw();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("control-room-entry-%u.png",ch))).createWriteStream());if(!out||!Image::writePNG(*out,_scene))return false;}
  const auto save=Common::String::format("residence-control-entered-%u",ch);if(!saveProgress(save.c_str())||!loadProgress(save.c_str())||_stage!=4||_room!=0x11||!_progress.campaign.get(4,42))return fail("Control Room arrival did not survive private disk restore");
  if(!walk(1))return fail("Control Room entrance cannot reach the return doorway");useDoor();if(_stage!=4||_room!=0x0e)return fail("Control Room return door could not enter Aqua Ring");
 }
 debug("HD Residence control access: PASS C/J earned key, locked approach, unlock/page42, actual r40e->r411 entrance, private disk restore and walking return; control ladder and drain mechanics remain separate");return true;
}
} }
