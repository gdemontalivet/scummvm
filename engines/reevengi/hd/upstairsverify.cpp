/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/savefile.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyUpstairsEncounter() {
 const auto fail=[&](const char *text){_status=text;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();
 initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_progress.startChris();
 const Math::Vector3d arrival(250,400,250);
 if(!loadRoom(2,2,&arrival,0,0) || _enemies.actors.size()!=1 || _enemies.models[0].name!="em11" || _enemies.actors[0].persistentId!=258)return fail("Original upstairs encounter is absent");
 const EnemyScene initial=_enemies;const CampaignRandom random=_campaignRandom;
 // The SBC's main floor is a solid plane even beneath the visual void.
 // The room's registered auxiliary walls, rather than a new floor, close it.
 const auto barrier=[&]()->bool{
  for(const Math::Vector3d &delta:{Math::Vector3d(0,0,-200),Math::Vector3d(60,0,-200),Math::Vector3d(-60,0,-200)}){
   Math::Vector3d p(-100,400,260);moveInRoom(_collisionMesh,p,delta);
   if(p.z()<235 || fabsf(p.y()-400)>.01f)return false;
  }return true;
 };
 if(_diningStatue.ledgeBarrier.triangles.size()!=8 || _diningStatue.eastBarrier.triangles.size()!=8 || _diningStatue.westBarrier.triangles.size()!=8 || !barrier())return fail("Actor can cross the original balcony ledge barrier");
 uint updates=0,worst=0;uint32 total=0;
 for(const Math::Vector3d &target:{arrival,Math::Vector3d(-800,400,-280),Math::Vector3d(850,400,100),Math::Vector3d(300,400,-280)}){
  _enemies=initial;_campaignRandom=random;_playerPosition=target;
  Math::Vector3d feet=target;moveInRoom(_collisionMesh,feet,Math::Vector3d());
  if((feet-target).length()>2)return fail("Upstairs pursuit fixture is outside the walkway");
  float closest=100000;uint ticks=0;
  for(;ticks<1600;++ticks){const auto previous=_enemies.actors[0].position;
   if((previous-target).length()<220)break;
   const uint32 start=_system->getMillis();updateEnemies(100);const uint32 cost=_system->getMillis()-start;
   worst=MAX(worst,cost);total+=cost;++updates;const auto &p=_enemies.actors[0].position;float floor;
   if(!floorHeight(_collisionMesh,p.x(),p.z(),p.y(),35,40,floor) || fabsf(p.y()-floor)>.01f)return fail("Upstairs pursuing zombie lost floor support");
   if(p.x()>-650 && p.x()<650 && p.z()>-200 && p.z()<210)return fail("Upstairs pursuing zombie entered the central void");
   if(!roomSegmentClear(_collisionMesh,previous+Math::Vector3d(0,50,0),p+Math::Vector3d(0,50,0)))return fail("Upstairs zombie crossed a solid ledge wall");
   closest=MIN(closest,(p-target).length());
  }
  debug("HD upstairs chase: target%.1f %.1f %.1f ticks%u closest%.2f",target.x(),target.y(),target.z(),ticks,closest);
  if(ticks==1600)return fail("Upstairs zombie cannot follow the original route around the void");
 }
 debug("HD upstairs update timing: %u steps total%u worst%u ms",updates,total,worst);
 _enemies=initial;_playerPosition=arrival;if(!updatePose())return false;
 // Warm steady-state software frames; timings are observations, not flaky
 // pass/fail FPS thresholds. Supersampling, lighting and textures stay on.
 for(uint cut=0;cut<_cameras.size();++cut){
  if(!loadBackground(cut))return false;draw();uint32 sum=0,slowest=0;
  for(uint frame=0;frame<6;++frame){const uint32 start=_system->getMillis();draw();const uint32 elapsed=_system->getMillis()-start;sum+=elapsed;slowest=MAX(slowest,elapsed);}
  debug("HD upstairs render timing: cut%u six frames total%u max%u ms supersampling%u",cut,sum,slowest,ConfMan.getBool("hd_actor_supersampling"));
  if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("upstairs-cut%u.png",cut))).createWriteStream());if(!out || !Image::writePNG(*out,_scene))return false;}
 }
 // The boundary must survive statue removal, room return and actual save
 // reload. The complete original push/fall route has its own verifier.
 _progress.campaign.set(1,69);
 if(!loadRoom(2,2,&arrival,0,0) || _diningStatue.visible || !barrier())return fail("Completed statue room lost its ledge barrier");
 const char *slot="hd-upstairs-verify";
 if(!saveProgress(slot) || !loadProgress(slot) || !barrier())return fail("Upstairs ledge barrier is lost in a saved game");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(slot)+suffix);
 _progress.campaign.set(1,63);_progress.campaign.set(1,69,false);
 if(!loadRoom(2,2,&arrival,0,0) || _enemies.actors.size()!=1 || _enemies.actors[0].source!=3 || !barrier())return fail("Alternate original upstairs encounter lost its barriers");
 debug("HD upstairs: PASS: four live chases around both balcony sides, original actor barriers, seven rendered cuts, completed statue/disk reload and alternate EMS selector");
 // Reachability is shared with existing encounters. Keep the established
 // multi-corner route and Crimson action replay as a cross-room regression.
 _progress.startChris();const Math::Vector3d mirror(-298.11f,0,-803.22f);
 if(!loadRoom(2,0x14,&mirror,0,0) || !verifyRoomEnemy())return false;
 return true;
}
} }
