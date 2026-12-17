/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/endian.h"
#include "common/debug.h"
#include "common/system.h"
#include "image/png.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyAppearance() {
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,screenHeight(_wide),&format);
 const ProgressState saved=_progress;
 const uint originalCut=_cameraIndex;
 const Math::Vector3d originalPosition=_playerPosition;const float originalYaw=_playerYaw;
 const bool automatic=_automaticCamera,automaticMotion=_automaticMotion,occlusion=_occlusion;
 const bool quality=ConfMan.getBool("hd_actor_supersampling");
 const auto fail=[&](const char *reason){_status=reason;warning("HD appearance: %s",reason);return false;};
 _automaticCamera=false;_automaticMotion=true;
 bool rightHand=false,leftHand=false;
 for(const auto &batch:_playerMesh.streams->batches){rightHand|=batch.group==10;leftHand|=batch.group==30;}
 if(!rightHand || !leftHand || _playerMesh.normals.size()!=_playerMesh.vertices.size())return fail("Original relaxed hand parts or vertex normals were omitted");
 for (uint weapon : {2U,3U}) {
  _progress.startChris(); if (weapon==3) _progress.inventory.addHandgun(15);
  _progress.equipWeapon(weapon); if(!selectWeaponBank(weapon))return false;
  for (uint hp : {1400U,700U,699U}) for (int mode : {0,1,-1,2,3,-3}) {
   const bool turning=mode==3 || mode==-3;const int direction=turning ? 0 : mode==2 ? 1 : mode;const bool running=mode==2;
   _progress.health=hp; const uint clip=turning ? playerTurningMotion(hp,1400,0,mode) : playerLocomotionMotion(hp,1400,0,direction,running);
   if(clip>=_motions.size() || !_motions[clip].frames)return false;
   float lowest=10000,highest=-10000;
   for(uint frame=0;frame<_motions[clip].frames;++frame){
    _motionIndex=clip; _motionFrame=frame; if(!updatePose())return false;
    if(frame==_motions[clip].frames/2) {
     Common::Array<Math::Vector3d> normals;if(!poseNormals(_playerMesh,_bones,_playerBonePose,normals) || normals.size()!=_pose.size())return fail("Posed original normals were unavailable");
     for(const auto &normal:normals)if(fabsf(normal.length()-1)>.0001f)return fail("Animated normal lost unit length");
    }
    float bottom=10000;for(const auto &point:_pose)bottom=MIN(bottom,point.y());
    lowest=MIN(lowest,bottom);highest=MAX(highest,bottom);
   }
   if(lowest<-.0001f)return fail("Locomotion sole penetrates the support plane");
   if(direction){Math::Vector3d delta;float frame;if(!loopedRootTranslation(_motions[clip],0,3,delta,frame) || (direction>0 ? delta.z()<=0 : delta.z()>=0))return fail("Original gait moves in the wrong direction");}
   debug("HD gait sample: weapon %u hp %u mode %d motion %u feet %.6f..%.6f",weapon,hp,mode,clip,lowest,highest);
  }
 }
 _progress.startChris(); selectWeaponBank(2); _showPlayer=true; _animate=true;
 for(uint cut : {0U,5U,7U}) {
  if(!loadBackground(cut))return false;
  float best=1e20f;
  const RoomProjection projection(_cameras[cut],kSceneWidth,kSceneHeight);
  for(float x=-600;x<=600;x+=25)for(float z=-400;z<=900;z+=25){
   float ground;if(!floorHeight(_collisionMesh,x,z,203,20,20,ground))continue;
   const Math::Vector3d feet(x,ground,z);ProjectedPoint p,head;
   if(!projection.project(feet,p)||!projection.project(feet+Math::Vector3d(0,180,0),head)||p.x<192||p.x>1728||head.y<72)continue;
   const float score=(p.x-960)*(p.x-960)+(p.y-1080)*(p.y-1080);
   if(score<best){best=score;_playerPosition=feet;}
  }
  debug("HD grounding sample: cut %u feet %.3f %.3f %.3f",cut,_playerPosition.x(),_playerPosition.y(),_playerPosition.z());
  _playerYaw=0;_motionIndex=0x201;_motionFrame=15;updatePose();
  for(uint occlude=0;occlude<2;++occlude) {
   _occlusion=occlude;draw();Common::DumpFile image;
   if(!image.open(ConfMan.getPath("hd_transition_capture").join(Common::String::format("feet-hall-%u-%u.png",cut,occlude))) || !Image::writePNG(image,_scene))return false;
  }
 }
 _occlusion=true;
 // Exercise the same input handler as live play. Opening a menu must not
 // equip anything until the second confirmation, and Escape backs out.
 _progress.startChris();_inventoryOpen=true;_inventorySelection=0;_inventoryMenu=-1;_inventoryHeader=-1;
 if(!loadInventoryIcon(3) || !_progress.inventory.addHandgun(15))return false;
 const auto captureInventory=[&](const char *name,uint height){
  Graphics::Surface inventory;inventory.create(kSceneWidth,height,format);drawInventory(inventory);Common::DumpFile file;
  const bool ok=file.open(ConfMan.getPath("hd_transition_capture").join(name)) && Image::writePNG(file,inventory);inventory.free();return ok;
 };
 if(!captureInventory("original-inventory.png",kSceneHeight))return false;
 inventoryKey(Common::KEYCODE_RETURN);
 if(_inventoryMenu!=0 || _progress.equippedWeapon)return fail("First item confirmation skipped its action menu");
 if(!captureInventory("original-inventory-equip.png",kSceneHeight))return false;
 const Math::Vector3d menuPosition=_playerPosition;const float menuFrame=_motionFrame;
 _keys[0]=true;updatePlayerControl(100);_keys[0]=false;
 if(_playerPosition!=menuPosition || _motionFrame!=menuFrame)return fail("Inventory action menu did not pause movement");
 inventoryKey(Common::KEYCODE_ESCAPE);if(_inventoryMenu!=-1 || !_inventoryOpen)return fail("Action-menu cancellation closed inventory");
 inventoryKey(Common::KEYCODE_RETURN);inventoryKey(Common::KEYCODE_RETURN);
 if(_progress.equippedWeapon!=2 || !_inventoryOpen)return fail("Original Equip action did not equip the knife");
 _inventorySelection=1;inventoryKey(Common::KEYCODE_RETURN);inventoryKey(Common::KEYCODE_RETURN);
 if(_progress.equippedWeapon!=3 || _progress.handgunRounds()!=15)return fail("Original Equip action did not switch weapon");
 if(!captureInventory("original-inventory-handgun.png",kSceneHeight))return false;
 _progress.health=700;if(!captureInventory("original-inventory-caution.png",kSceneHeight))return false;_progress.health=1400;
 inventoryKey(Common::KEYCODE_RETURN);inventoryKey(Common::KEYCODE_DOWN);inventoryKey(Common::KEYCODE_DOWN);inventoryKey(Common::KEYCODE_RETURN);
 if(!_examineOpen || _examineItem!=3)return fail("Original Examine action did not open selected object");
 examinationKey(Common::KEYCODE_ESCAPE);if(_examineOpen || !_inventoryOpen)return fail("Examine did not return to inventory");
 _progress.inventory.add(34);_progress.inventory.add(35);if(!loadInventoryIcon(34)||!loadInventoryIcon(35))return false;
 _inventorySelection=2;inventoryKey(Common::KEYCODE_RETURN);inventoryKey(Common::KEYCODE_DOWN);inventoryKey(Common::KEYCODE_RETURN);
 if(_combineSource!=2)return fail("Original Combine action did not select its source");
 inventoryKey(Common::KEYCODE_RIGHT);inventoryKey(Common::KEYCODE_RETURN);
 if(_combineSource>=0 || _progress.inventory.count(34) || _progress.inventory.count(35) || _progress.inventory.count(39)!=1)return fail("Original Combine action failed its recipe");
 _progress.health=200;_progress.poisonFlags=1;
 if(!captureInventory("original-inventory-poison-wide.png",kWideHeight))return false;
 inventoryKey(Common::KEYCODE_ESCAPE);if(_inventoryOpen)return fail("Inventory did not close");
 // Verify the actual control path, health transitions and collision support.
 _progress.startChris();selectWeaponBank(2);_paused=false;_inventoryOpen=false;_focusPaused=false;
 _playerPosition=Math::Vector3d(300,203,200);_playerYaw=0;_motionIndex=0x200;_motionFrame=0;updatePose();
 memset(_keys,0,sizeof(_keys));_keys[0]=true;
 for(uint hp : {1400U,699U,1400U}){
  _progress.health=hp;const float before=_playerPosition.z();
  updatePlayerControl(100);
  if(_playerPosition.z()<=before || _motionIndex!=(hp==1400 ? 0x201U : 40U))return fail("Live forward gait did not follow current health");
 }
 _keys[0]=false;_keys[1]=true;const float before=_playerPosition.z();updatePlayerControl(100);
 if(_playerPosition.z()>=before || _motionIndex!=0x205)return fail("Live backward gait did not move backwards");
 memset(_keys,0,sizeof(_keys));_progress.poisonFlags=4;updatePlayerControl(100);
 if(_motionIndex!=39)return fail("Poison did not select the injured idle");
 _progress.poisonFlags=0;updatePlayerControl(100);if(_motionIndex!=0x200)return fail("Cure did not restore healthy idle");
 // An ordinary gait transition keeps destination root motion, fades only the
 // previous skeleton, and freezes both clocks in modal/focus pauses.
 _progress.startChris();_playerPosition=Math::Vector3d(300,203,200);_playerYaw=0;
 _motionIndex=0x200;_motionFrame=8;_motionBlend=LocomotionBlend();updatePose();
 memset(_keys,0,sizeof(_keys));_keys[0]=true;
 Math::Vector3d expected;float next;loopedRootTranslation(_motions[0x201],0,.48f,expected,next);
 updatePlayerControl(16);
 if(_motionBlend.weight()!=214 || fabsf(_motionBlend.frame-8.48f)>.001f || fabsf(_playerPosition.z()-200-expected.z())>.01f) return fail("Gait blend changed destination movement or lost continuous source time");
 const uint blendElapsed=_motionBlend.elapsed; const float blendFrame=_motionFrame;const Math::Vector3d blendPosition=_playerPosition;
 _inventoryOpen=true;updatePlayerControl(40);_inventoryOpen=false;_focusPaused=true;updatePlayerControl(40);_focusPaused=false;
 if(_motionBlend.elapsed!=blendElapsed || _motionFrame!=blendFrame || _playerPosition!=blendPosition) return fail("A paused gait blend advanced");
 updatePlayerControl(84);if(_motionBlend.weight())return fail("Gait blend did not finish after 100 ms");
 memset(_keys,0,sizeof(_keys));
 // Turning in place must move the feet/body through the source left/right
 // clips rather than rotate a held idle frame. Translation remains fixed.
 _playerPosition=Math::Vector3d(-25,203,350);_playerYaw=0;if(!loadBackground(0))return false;
 for(uint hp:{1400U,699U})for(int direction:{-1,1}){
  _progress.health=hp;_progress.poisonFlags=0;_motionIndex=playerLocomotionMotion(hp,1400,0,0,false);_motionFrame=0;_motionBlend=LocomotionBlend();updatePose();
  const Math::Vector3d origin=_playerPosition;const float angle=_playerYaw;
  memset(_keys,0,sizeof(_keys));_keys[direction<0 ? 2 : 3]=true;
  updatePlayerControl(100);const auto firstPose=_pose;updatePlayerControl(100);
  float deformation=0;for(uint i=0;i<_pose.size();++i)deformation=MAX(deformation,(_pose[i]-firstPose[i]).length());
  if(_motionIndex!=playerTurningMotion(hp,1400,0,direction) || (_playerPosition-origin).length()>.001f || fabsf(_playerYaw-angle)<.1f || deformation<.01f)return fail("Turning retained a static standing pose or translated the player");
  uint wraps=0;
  for(uint tick=0;tick<40;++tick){const float before=_motionFrame;updatePlayerControl(100);if(_motionFrame<before)++wraps;}
  const auto laterPose=_pose;updatePlayerControl(100);float laterDeformation=0;
  for(uint i=0;i<_pose.size();++i)laterDeformation=MAX(laterDeformation,(_pose[i]-laterPose[i]).length());
  if(wraps<2 || laterDeformation<.01f || (_playerPosition-origin).length()>.001f)return fail("Held turning froze after its first step cycle");
  if(hp==1400){
   draw();Common::DumpFile turnImage;if(!turnImage.open(ConfMan.getPath("hd_transition_capture").join(direction<0 ? "chris-turn-left.png" : "chris-turn-right.png")) || !Image::writePNG(turnImage,_scene))return false;
  }
  debug("HD stationary turn: hp %u direction %d clip %u, %u wraps, first/late pose displacement %.3f/%.3f, actor remains on its support point",hp,direction,_motionIndex,wraps,deformation,laterDeformation);
 }
 memset(_keys,0,sizeof(_keys));_progress.health=1400;
 // Controlled close-up isolates the reported triangle-lighting artefact.
 _motionIndex=0x200;_motionFrame=0;_motionBlend=LocomotionBlend();updatePose();
 Common::Array<Math::Vector3d> closeNormals;if(!poseNormals(_playerMesh,_bones,_playerBonePose,closeNormals))return false;
 RoomCamera portrait={};portrait.position[1]=145;portrait.position[2]=160;portrait.target[1]=135;portrait.fovY=45;
 for(uint smooth=0;smooth<2;++smooth){
  Graphics::Surface portraitImage;portraitImage.create(kSceneWidth,kSceneHeight,format);portraitImage.fillRect(portraitImage.getRect(),format.RGBToColor(20,20,20));
  Common::Array<float> depth;depth.resize(kScenePixels);for(auto &z:depth)z=1;
  RoomProjection projection(portrait,kSceneWidth,kSceneHeight);projection.setLinearSampling(true);
  drawPlayer(portraitImage,_playerMesh,projection,Math::Vector3d(),.6f,depth,&_playerMaterials,&_playerTextures,&_pose,nullptr,smooth ? &closeNormals : nullptr);
  Common::DumpFile file;const bool ok=file.open(ConfMan.getPath("hd_transition_capture").join(smooth ? "chris-lighting-smooth.png" : "chris-lighting-flat.png")) && Image::writePNG(file,portraitImage);portraitImage.free();if(!ok)return false;
 }
 // Original font availability, proportional metrics, complete pagination and
 // private captures through the actual interaction drawing path.
 if(!_dialogFont.loaded() || !_subtitleFont.loaded() || _dialogFont.getCharWidth('A')<=_dialogFont.getCharWidth('I'))return fail("Original proportional dialogue font did not load");
 if(!showDoorMessage(58))return fail("Original typewriter refusal cannot be displayed with its font");
 Graphics::Surface dialog;dialog.create(kWideWidth,kWideHeight,format);dialog.fillRect(dialog.getRect(),format.RGBToColor(0,0,0));
 drawDialog(dialog);Common::DumpFile dialogImage;
 if(!dialogImage.open(ConfMan.getPath("hd_transition_capture").join("original-dialogue-font.png")) || !Image::writePNG(dialogImage,dialog)){dialog.free();return false;}dialog.free();
 _dialogPages.clear();_dialogPage=0;
 Common::String longText;for(uint i=0;i<100;++i)longText+="Continuous dialogue remains readable. ";
 if(!showMessage(longText) || _dialogPages.size()<2)return fail("Larger dialogue font did not paginate long text");
 for(const auto &page:_dialogPages) {
  Common::Array<Common::U32String> lines;_dialogFont.wordWrapText(Common::U32String(page,Common::kUtf8),int(roundf(690 * (kSceneWidth / 800.0f))),lines);
  if(lines.size()>7)return fail("A dialogue page was clipped by larger glyphs");
 }
 _dialogPages.clear();_dialogPage=0;
 _playerPosition=Math::Vector3d(-25,203,350);_playerYaw=0;loadBackground(0);_motionIndex=0x201;_motionFrame=15;_motionBlend=LocomotionBlend();updatePose();
 Graphics::Surface noPlayer;_showPlayer=false;draw();noPlayer.copyFrom(_scene);_showPlayer=true;
 for(uint sample=0;sample<2;++sample) {
  ConfMan.setBool("hd_actor_supersampling",sample!=0);
  const uint32 started=_system->getMillis();for(uint i=0;i<8;++i)draw();
  debug("HD character quality: %ux world render, filtered original textures, %.2f ms per frame (headless sample)",sample+1,(_system->getMillis()-started)/8.0f);
  uint playerPixels=0;for(int y=0;y<_scene.h;++y)for(int x=0;x<_scene.w;++x)if(READ_UINT32(_scene.getBasePtr(x,y))!=READ_UINT32(noPlayer.getBasePtr(x,y)))++playerPixels;
  if(playerPixels<200){noPlayer.free();return fail("Character quality sample has no visible player");}
  Common::DumpFile image;if(!image.open(ConfMan.getPath("hd_transition_capture").join(Common::String::format("character-quality-%ux.png",sample+1))) || !Image::writePNG(image,_scene))return false;
 }
 noPlayer.free();ConfMan.setBool("hd_actor_supersampling",quality);
 _progress=saved; selectWeaponBank(saved.equippedWeapon);
 _playerPosition=originalPosition;_playerYaw=originalYaw;loadBackground(originalCut);
 _automaticCamera=automatic;_automaticMotion=automaticMotion;_occlusion=occlusion;
 _motionIndex=playerLocomotionMotion(saved.health,saved.maxHealth,saved.poisonFlags,0,false);_motionFrame=0;updatePose();
 debug("HD appearance: PASS: original healthy/injured idle, forward, reverse and running banks; grounded soles across every sampled frame; live damage/heal/poison/cure gait changes; original inventory art, Equip/Combine/Examine input, cancel, pause and 600/450 layouts; original Latin GFD dialogue glyphs and complete pagination; 2x world composition; 100 ms skeletal gait fades, original destination root motion and pause guards; both relaxed hand groups, original posed normals and animated healthy/injured left/right turns");
 return true;
}
} }
