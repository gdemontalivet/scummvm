/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/system.h"
#include "common/savefile.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyDiningStatue(){
 const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *message){warning("HD statue detail: %s; statue %.3f %.3f %.3f, player %.3f %.3f %.3f, phase%u frame%.3f",_status.c_str(),_diningStatue.position.x(),_diningStatue.position.y(),_diningStatue.position.z(),_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_diningStatue.pushing.phase,_diningStatue.pushing.frame);_status=message;return false;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
 const auto capture=[&](const char *name){if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
 const char *prefix="hd-statue-verify";for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 _progress.startChris();const Math::Vector3d arrival(250,400,250);
 if(!loadRoom(2,2,&arrival,0,0) || !_diningStatue.visible || _enemies.actors.size()!=1 || _enemies.models[0].name!="em11" || _enemies.actors[0].persistentId!=258)return fail("Original upstairs statue/enemy assets or source identity are absent");
 const auto ledgeClosed=[&](){Math::Vector3d p(-100,400,260);moveInRoom(_collisionMesh,p,Math::Vector3d(0,0,-200));return p.z()>=235 && fabsf(p.y()-400)<.01f;};
 if(!ledgeClosed())return fail("Initial upstairs ledge boundary is absent");
 if(!capture("dining-statue-before.png"))return false;
 // The real variant must animate/pursue and accept the existing weapon's
 // contact/damage path, not merely appear as a static mesh.
 EnemyActor &enemy=_enemies.actors[0];const EnemyModel &model=_enemies.models[0];EnemyActor pursuit=enemy;Math::Vector3d movement;CampaignRandom rng=_campaignRandom;
 if(!advanceOpeningZombie(pursuit,model,enemy.position+Math::Vector3d(0,0,300),enemy.position+Math::Vector3d(0,0,300),true,true,100,rng,movement) || !poseEnemy(model,pursuit,_status))return fail("Upstairs zombie cannot advance original pursuit");
 if(!_progress.collectPickup(3,15,18) || !_progress.equipWeapon(3) || !selectWeaponBank(3))return false;
 const uint health=enemy.health;bool hit=false;
 for(uint i=0;i<16 && !hit;++i){const float a=i*float(M_PI/8);const Math::Vector3d p=enemy.position-Math::Vector3d(sinf(a)*150,0,cosf(a)*150);_playerPosition=p;_playerYaw=a;updatePose();hit=applyHandgunContact(1,p,a,_playerBonePose);}
 if(!hit || enemy.health>=health)return fail("Actual handgun contact does not damage the original upstairs zombie");
 _progress.campaign.set(2,258);enemy.health=0;enemy.combatPhase=3;
 _playerPosition=arrival;_playerYaw=0;_knifeInput=KnifeInput();_handgun=HandgunState();_playerDamage=PlayerDamageState();
	uint walked=0;
	const auto approach=[&](const Math::Vector3d &target,int event)->bool{
		const float grid=16;const Math::Vector3d origin=_playerPosition;
		const int x0=int(floorf((_collisionMesh.minimum.x()-origin.x())/grid)),z0=int(floorf((_collisionMesh.minimum.z()-origin.z())/grid));
		const int width=int(ceilf((_collisionMesh.maximum.x()-origin.x())/grid))-x0+1,height=int(ceilf((_collisionMesh.maximum.z()-origin.z())/grid))-z0+1;
		if(width<=0 || height<=0 || uint64(width)*height>65536)return false;
		struct Cell{int parent=-2;Math::Vector3d feet;};Common::Array<Cell> cells;cells.resize(width*height);Common::Array<uint> queue;
		const uint start=(-z0)*width-x0;cells[start].parent=-1;cells[start].feet=origin;queue.push_back(start);int goal=-1;
		const int dx[]={1,-1,0,0,1,1,-1,-1},dz[]={0,0,1,-1,1,-1,1,-1};
		for(uint at=0;at<queue.size();++at){const uint id=queue[at];const Math::Vector3d position=cells[id].feet;Math::Vector3d relative=target-position;relative.y()=0;
			if((event<0 ? relative.length()<12 : relative.length()<100 && canReachEvent(_events[event],position,atan2f(target.x()-position.x(),target.z()-position.z())))){goal=id;break;}
			for(uint d=0;d<8;++d){const int x=int(id%width)+dx[d],z=int(id/width)+dz[d];if(x<0 || x>=width || z<0 || z>=height)continue;const uint next=z*width+x;if(cells[next].parent!=-2)continue;
				const Math::Vector3d delta(dx[d]*grid,0,dz[d]*grid);Math::Vector3d point=position;if(!moveInRoom(_collisionMesh,point,delta) || fabsf(point.x()-position.x()-delta.x())>.5f || fabsf(point.z()-position.z()-delta.z())>.5f)continue;
				cells[next].parent=id;cells[next].feet=point;queue.push_back(next);}
		}
		if(goal<0)return false;Common::Array<uint> path;for(int id=goal;cells[id].parent>=0;id=cells[id].parent)path.push_back(id);
		for(int p=int(path.size())-1;p>=0;--p){const Math::Vector3d point=cells[path[p]].feet;uint steps=0;while((point-_playerPosition).length()>3 && steps++<50){const Math::Vector3d delta=point-_playerPosition;_playerYaw=atan2f(delta.x(),delta.z());_keys[0]=true;updatePlayer(16);_keys[0]=false;++walked;}if((point-_playerPosition).length()>3)return false;}
		if(event<0)for(uint i=0;i<120;++i){Math::Vector3d d=target-_playerPosition;d.y()=0;if(d.length()<2)break;_playerYaw=atan2f(d.x(),d.z());_keys[0]=true;updatePlayer(16);_keys[0]=false;++walked;}
        _playerYaw=atan2f(target.x()-_playerPosition.x(),target.z()-_playerPosition.z());return true;
	};

 const ShelfBody body=diningStatueBody();
 if(!approach(_diningStatue.position+Math::Vector3d(body.center.x()+body.halfX+30,0,0),-1))return fail("Cannot collision-walk to statue's east push face");
 _playerYaw=-float(M_PI/2);_keys[0]=true;
 for(uint i=0;i<1400 && _diningStatue.position.x()>-85;++i)updatePlayer(33);_keys[0]=false;
 for(uint i=0;i<100 && _diningStatue.pushing.active();++i)updatePlayer(33);
 if(_diningStatue.position.x()>-80 || !diningStatueUnsafe() || saveProgress(prefix))return fail("Original pushing failed or partial push can be lost in a save");
 if(!capture("dining-statue-at-gap.png"))return false;
 if(!approach(_diningStatue.position+Math::Vector3d(body.center.x(),0,body.halfZ+30),-1))return fail("Cannot walk behind statue at balcony gap");
 _playerYaw=float(M_PI);_keys[0]=true;for(uint i=0;i<900 && !diningStatueBusy();++i)updatePlayer(33);_keys[0]=false;
 if(!diningStatueBusy() || _progress.campaign.get(1,69) || _cameraIndex!=6)return fail("Object AEV1 did not start original fall in cut6");
 const float frame=_diningStatue.frame;_focusPaused=true;updateDiningStatue(100);_focusPaused=false;_paused=true;updateDiningStatue(100);_paused=false;updateDiningStatue(0);
 if(_diningStatue.frame!=frame || updatePlayer(100) || saveProgress(prefix) || loadRoom())return fail("Statue fall loses pause/input/save/room ownership");
 for(uint i=0;i<8;++i)updateDiningStatue(100);if(!capture("dining-statue-falling.png"))return false;
 for(uint i=0;i<1000 && diningStatueBusy();++i)if(!updateDiningStatue(100))return fail("Original statue fall motion stalls");
 if(!ledgeClosed())return fail("Statue fall removed the actor ledge boundary");
 if(diningStatueBusy() || _diningStatue.visible || !_progress.campaign.get(1,69) || !saveProgress(prefix) || !loadProgress(prefix) || _diningStatue.visible || _enemies.actors.size()!=1 || _enemies.actors[0].health)return fail("Statue/enemy completion does not survive actual disk reload");
 const Math::Vector3d downstairs(-240,0,240);if(!loadRoom(1,5,&downstairs,3,0) || !_diningStatue.visible || _diningStatue.upper)return fail("Broken statue did not appear downstairs");
 uint visible=0,best=0,bestCut=_cameraIndex;const uint originalCut=_cameraIndex;
 for(uint view:{0U,2U,3U,4U,10U}){
  if(!loadBackground(view))return false;Graphics::Surface picture;picture.copyFrom(_background);Common::Array<float> depth=_roomDepth;
  drawDiningStatue(picture,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),depth,ActorFlash());uint pixels=0;
  for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(picture.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));picture.free();
  debug("HD broken statue visibility: cut%u %u visible pixels",view,pixels);visible+=pixels;if(pixels>best){best=pixels;bestCut=view;}
 }
 if(visible<100 || !loadBackground(bestCut) || !capture("dining-statue-broken-visible.png") || !loadBackground(originalCut))return fail("Original broken statue is not visible through actual room depth");
 int gem=-1;for(uint i=0;i<_pickups.size();++i)if(_pickups[i].item==73)gem=i;
 if(gem<0 || !pickupAvailable(_pickups[gem],_progress) || !capture("dining-statue-broken-gem.png") || !approach(_pickups[gem].position,10))return fail("Revealed Blue Gemstone cannot be reached downstairs");
 const auto finish=[&](bool yes){for(uint i=0;i<20 && !_dialogPages.empty();++i){_dialogPage=_dialogPages.size()-1;_dialogRevealAll=true;closeDialog(yes);}};
 interact();if(_pendingWorldPickup!=gem)return fail("Original gemstone pickup prompt is absent");finish(false);if(!pickupAvailable(_pickups[gem],_progress))return fail("Cancelled gemstone pickup consumed it");
 interact();finish(true);if(!_progress.inventory.count(73) || !_progress.campaign.get(3,130) || pickupAvailable(_pickups[gem],_progress))return fail("Blue Gemstone was not collected exactly once");
 if(!saveProgress(prefix) || !loadProgress(prefix) || !_progress.inventory.count(73) || !_diningStatue.visible || pickupAvailable(_pickups[gem],_progress))return fail("Broken statue/collected gemstone did not survive disk reload");
 // Adjacent room20e owns the same enemy134 as the later cupboard event.
 // Its initializer removes this placement after flags1/9 or1/39.
 const Math::Vector3d adjacent(0,0,0);if(!loadRoom(2,14,&adjacent,0,0) || _enemies.actors.size()!=1 || _enemies.actors[0].persistentId!=134 || _enemies.models[0].name!="em10")return fail("Original adjacent-room zombie placement is absent");
 const EnemyActor adjacentActor=_enemies.actors[0];EnemyActor active=adjacentActor;active.controller=1;Math::Vector3d step;CampaignRandom adjacentRandom=_campaignRandom;
 if(!advanceOpeningZombie(active,_enemies.models[0],adjacent,adjacent,true,true,100,adjacentRandom,step) || !poseEnemy(_enemies.models[0],active,_status) || !capture("music-room-adjacent-zombie.png"))return fail("Adjacent zombie controller/model cannot animate");
 _progress.campaign.set(1,9);if(!loadRoom(2,14,&adjacent,0,0) || !_enemies.actors.empty())return fail("Adjacent-room source exit gate did not remove this placement");_progress.campaign.set(1,9,false);
 // Skip uses the same completion path and conserves the already taken gem.
 _progress.campaign.set(1,69,false);if(!loadRoom(2,2,&arrival,0,0))return false;
 _diningStatue.position=Math::Vector3d(-85,400,204);buildDiningStatueCollision(_diningStatue,_collisionMesh);_playerPosition=Math::Vector3d(-85,400,262);_playerYaw=float(M_PI);_keys[0]=true;
 for(uint i=0;i<200 && !diningStatueBusy();++i)updatePlayer(33);_keys[0]=false;
 if(!diningStatueBusy())return fail("Skip checkpoint did not reach original fall trigger");
 Common::Event skip;skip.type=Common::EVENT_KEYDOWN;skip.kbd.keycode=Common::KEYCODE_RETURN;uint32 now=_system->getMillis();handleInputEvent(skip,now);
 if(diningStatueBusy() || !_progress.campaign.get(1,69) || !_progress.inventory.count(73) || !_progress.campaign.get(3,130))return fail("Enter skip did not commit the same statue outcome");
 if(!ledgeClosed())return fail("Skipped statue fall removed the actor ledge boundary");
 for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);
 _progress=original;_campaignRandom=random;if(!loadRoom(stage,room,&feet,cut,yaw))return false;
 debug("HD dining statue: PASS %u collision-walk updates, original push/fall cut6, em11 pursuit/gun damage/corpse reload, Blue Gemstone take/cancel and disk saves",walked);return true;
}
} }
