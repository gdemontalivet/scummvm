/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/greenhouse.h"
#include "common/file.h"
#include "engines/reevengi/hd/enemy.h"
#include <cmath>
#include "engines/reevengi/hd/combat.h"
#include "engines/reevengi/hd/beecapture.h"
#include "common/fs.h"
#include "common/config-manager.h"
namespace Reevengi { namespace HD {
namespace {
const float origins[9][4]={{-81.1f,4.29f,10.52f,0},{-107.18f,4.29f,2.77f,-.785398185f},{-102.54f,4.29f,-14.97f,-1.57079637f},{-93.37f,4.29f,-27.95f,-2.356194496f},{-70.35f,4.29f,-31.99f,-3.14159274f},{-51.06f,4.29f,-30.05f,2.356194496f},{-55.53f,4.29f,10.79f,.785398185f},{-45.41f,4.29f,-45.07f,.635299921f},{-110.09f,4.29f,-42.93f,2.09439516f}};
const uint enterMotion[9]={15,16,0,17,18,19,20,0,0},idleMotion[9]={9,10,0,11,12,13,14,0,0};
const uint attackMotion[9]={21,21,0,23,23,23,21,0,0},alternateMotion[9]={22,22,0,24,24,24,22,0,0};
}
bool applyGreenhouseTendrilHit(ProgressState &progress,PlayerDamageState &damage,CampaignRandom &random,float yaw){
 if(progress.supplyDifficulty>3 || !progress.validPlayerHealth() || !progress.health || damage.reaction>=0 || damage.invulnerability>0 || !(fabsf(yaw)<100000))return false;
 // Original589D50 requests5E2510(base20),474AA0(flags1),475380.
 // FAMILY3 flag1 makes this room's tendril damage nonlethal. Both fixed
 // damage request/receiver still consume their shared RNG draws.
 const uint amount=beeCaptureDamage(true,progress.supplyDifficulty,14,20);random.next();random.next();
 progress.health=progress.health>amount ? progress.health-amount:1;
 damage.reaction=atan2f(sinf(yaw),cosf(yaw))<0 ? 0:4;damage.frame=0;damage.invulnerability=10;return true;
}
Math::Vector3d greenhouseOrigin(uint i){return i<9 ? Math::Vector3d(origins[i][0],origins[i][1],origins[i][2]):Math::Vector3d();}
float greenhouseYaw(uint i){return i<9 ? origins[i][3]:0;}
bool greenhousePlayerClose(uint i,const Math::Vector3d &player,bool busy){
 if(i>=9 || busy || i==2 || i>=7)return false;
 const auto delta=player-greenhouseOrigin(i);
 // Original58AFA0: strict squared 3D200-unit reach and pi/4 facing.
 volatile float xx=delta.x()*delta.x(),yy=delta.y()*delta.y(),zz=delta.z()*delta.z();
 const float angle=atan2f(sinf(atan2f(delta.x(),delta.z())-greenhouseYaw(i)),cosf(atan2f(delta.x(),delta.z())-greenhouseYaw(i)));
 return (xx+yy)+zz<40000 && fabsf(angle)<.785398185f;
}
bool advanceGreenhouseSection(GreenhouseSection &s,uint i,const Common::Array<MotionClip> &clips,float units,const Math::Vector3d &player,bool busy,CampaignRandom &random){
 if(i>=9 || clips.size()<40 || s.state>2 || s.phase>1 || s.motion>=clips.size() || !clips[s.motion].frames ||
    !(units>0 && units<=3.001f) || !(s.frame>=0 && s.frame<10000) || !(player.length()<100000))return false;
 auto next=s;next.signals=0;
 if(i==2 || i>=7){next.frame=playbackFrame(clips[i],next.frame+units);s=next;return true;}
 if(next.state==0){next.frame=playbackFrame(clips[next.motion],next.frame+units);
  if(player.x()<180){next.state=1;next.phase=0;next.motion=enterMotion[i];next.frame=0;}
 }else if(next.state==1){
  next.frame=next.phase ? playbackFrame(clips[next.motion],next.frame+units):MIN<float>(next.frame+units,clips[next.motion].frames-1);
  if(!next.phase && next.frame>=clips[next.motion].frames-1){next.phase=1;next.motion=idleMotion[i];next.frame=0;}
  if(greenhousePlayerClose(i,player,busy)){next.state=2;next.phase=0;}
 }else{
  if(!next.phase){next.motion=random.nextByte()%3==0 ? alternateMotion[i]:attackMotion[i];next.frame=5;next.phase=1;}
  else next.frame=MIN<float>(next.frame+units,clips[next.motion].frames-1);
  if(next.frame>=clips[next.motion].frames-1){next.state=1;next.phase=1;next.motion=idleMotion[i];next.frame=0;}
 }
 s=next;return true;
}
bool configureGreenhouseEvents(Common::Array<RoomEvent> &events,const ProgressState &p,Common::String &error){
 if(events.size()!=12 || events[2].type || events[2].number!=1 || events[3].type!=11 || events[3].number!=76 || events[7].type || events[7].number!=2 || events[8].type!=4 || events[9].type!=2){error="Original greenhouse interaction profile differs";return false;}
 auto next=events;next[3].enabled=!p.campaign.get(1,101);next[8].enabled=p.campaign.get(1,103);next[9].enabled=!p.campaign.get(1,103);
 for(uint i:{0U,1U,4U,5U,6U}){next[i].enabled=true;next[i].type=p.campaign.get(1,102) ? 10:4;next[i].number=p.campaign.get(1,102) ? 4:0;}
 events=next;error.clear();return true;
}
bool addGreenhouseChemical(ProgressState &p,uint slot){
 if(p.campaign.get(1,101) || slot>=p.inventory.capacity || p.inventory.slots[slot].item!=76)return false;
 auto next=p;if(!next.inventory.remove(slot))return false;next.inventory.compact();next.campaign.set(1,101);p=next;return true;
}
bool runGreenhouseValve(ProgressState &p,bool red){
 if(!p.campaign.get(1,101))return false;
 p.campaign.set(1,red ? 103:102);return true;
}
bool buildGreenhouseCollision(const GreenhouseScene &scene,const ProgressState &p,SceneMesh &collision){
 if(!scene.loaded || scene.baseCollision.vertices.empty())return false;auto next=scene.baseCollision;
 if(!p.campaign.get(1,103)){const uint first=next.vertices.size();for(auto v:scene.barrier.vertices)next.vertices.push_back(v);for(auto f:scene.barrier.triangles){for(uint i=0;i<3;++i)f.vertex[i]+=first;next.triangles.push_back(f);}}
 collision=next;return true;
}
bool poseGreenhouse(GreenhouseScene &s,const ProgressState &p,Common::String &error){
 if(!s.loaded || s.motions.size()<40)return false;
 // r10c takes58b4b0's ordinary nine-section path.58a6f0 is the
 // separate r40f ceiling plant and must never supply this room's transform.
 Common::Array<GreenhousePart> parts;
 for(uint i=0;i<9;++i){
  const bool dead=p.campaign.get(1,103);const uint clip=dead ? 31+i:s.sections[i].motion;
  const float frame=dead ? MIN<float>(s.deathFrame<0 ? 370:s.deathFrame,s.motions[clip].frames-1):s.sections[i].frame;
  GreenhousePart part;Common::Array<Math::Matrix4> bones;
  if(!posePlayer(s.plant.mesh,s.plant.bones,&s.motions[clip],frame,part.pose,error,false,&bones) || !poseNormals(s.plant.mesh,s.plant.bones,bones,part.normals))return false;

  const Math::Vector3d position=greenhouseOrigin(i);const float yaw=greenhouseYaw(i);
  const auto rotation=[&](const Math::Vector3d &v){return Math::Vector3d(v.x()*cosf(yaw)+v.z()*sinf(yaw),v.y(),v.z()*cosf(yaw)-v.x()*sinf(yaw));};
  for(auto &v:part.pose)v=rotation(v)+position;
  for(auto &n:part.normals)n=rotation(n);
  for(uint tip=0;tip<6;++tip){bool found=false;for(uint b=0;b<s.plant.bones.size();++b)if(s.plant.bones[b].animationId==5+tip*2){Math::Vector3d v;bones[b].transform(&v,true);part.tips[tip]=rotation(v)+position;found=true;break;}if(!found){error="Original plant contact joint is absent";return false;}}
  parts.push_back(part);
 }
 s.parts=parts;return true;
}
bool loadGreenhouse(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &p,GreenhouseScene &scene,Common::String &error){
 GreenhouseScene next;if(stage!=1 || room!=12){scene=next;return true;}
 Common::File plantFile;ArcIndex plantArchive;
 if(!plantFile.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em05.arc"))) || !plantArchive.load(plantFile,error) || !loadSceneActorModel(plantFile,plantArchive,"model\\em\\em05\\em05",next.plant,error) || !loadSceneActorModel(file,archive,"model\\ido\\ido090\\ido090",next.lever,error))return false;
 for(uint i=0;i<plantArchive.entries().size();++i)if(plantArchive.entries()[i].path=="motion\\em\\em05\\em05_000" && plantArchive.entries()[i].type==0x76820d81){Common::Array<byte> b;if(!plantArchive.readEntry(plantFile,i,b,error) || !decodeMotions(b,next.motions,error))return false;}
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="room\\sbc\\st01\\r10c\\r10c9_em"){Common::Array<byte> b;if(!archive.readEntry(file,i,b,error) || !decodeCollisionMesh(b,next.barrier,error))return false;}
 const auto prop=[&](uint item,SceneActorModel &model){const auto id=Common::String::format("i%03u",item);Common::File f;ArcIndex a;return f.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/model/item/"+id+"p.arc"))) && a.load(f,error) && loadSceneActorModel(f,a,"model\\item\\"+id+"\\"+id+"p",model,error);};
 if(!prop(76,next.chemical) || !prop(p.campaign.get(3,135) ? 69:70,next.wall) || next.motions.size()<40 || next.barrier.triangles.empty()){if(error.empty())error="Original greenhouse scenery is absent";return false;}
 for(uint i=0;i<plantArchive.entries().size();++i)if(plantArchive.entries()[i].path=="motseq\\em\\em05\\em05_000"){
  Common::Array<byte> data;Common::Array<Common::Array<EnemyModel::Signal> > signals;
  if(!plantArchive.readEntry(plantFile,i,data,error) || !decodeEnemySignals(data,signals,error))return false;
  next.signals.resize(signals.size());for(uint m=0;m<signals.size();++m)for(const auto &v:signals[m]){GreenhouseScene::Signal signal;signal.frame=v.frame;signal.flags=v.flags;next.signals[m].push_back(signal);}
 }
 if(next.signals.size()!=256 || !loadGreenhouseWater(file,archive,next.water,error))return false;
 for(uint i=0;i<9;++i)next.sections[i].motion=i;
 next.herbShade=p.campaign.get(1,102) ? 15.f/255:1;
 next.loaded=true;if(!poseGreenhouse(next,p,error))return false;scene=next;return true;
}
} }
