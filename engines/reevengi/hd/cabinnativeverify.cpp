/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinnative.h"
#include "engines/reevengi/hd/playerscript.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCabinNative(){
 const auto fail=[&](const char*message){warning("HD Cabin native detail: %s",_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_focusPaused=false;_gameMenuOpen=false;
 const auto finish=[&](bool yes){for(uint n=0;n<30&&!_dialogPages.empty();++n)closeDialog(yes);};
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();
  const Math::Vector3d entry(-150,100,-220);
  if(!loadRoom(3,0x14,&entry)||!_cabinNative)return fail("Actual Cabin did not acquire its concrete room host");
  auto owner=_cabinNative;
  const auto flags=_progress.campaign;const auto bag=_progress.inventory;const auto rng=_campaignRandom;const auto position=_playerPosition;const uint cut=_cameraIndex;
  if(owner->begin()||owner->tasks()||playerScriptOwned()||cabinRuntimeBusy()||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(rng.words,_campaignRandom.words,sizeof(rng.words))||position!=_playerPosition||cut!=_cameraIndex)return fail("Incomplete initializer changed authoritative game state");
  const auto send=[&](CabinR314Operation op,uint a=0,uint b=0,uint c=0,uint d=0,void*actor=nullptr){CabinR314Call r(op);r.a=a;r.b=b;r.c=c;r.d=d;r.actor=actor;CabinR314Reply reply;return owner->call(r,reply);};
  CabinR314Reply out;CabinR314Call r(kCabinPlayer);
  if(!owner->call(r,out)||out.actor!=this)return fail("Host did not resolve the actual current player");
  void*player=out.actor;r.operation=kCabinCharacter;if(!owner->call(r,out)||out.a!=character)return fail("Host resolved another character");
  auto expected=_campaignRandom;r.operation=kCabinRandomWord;if(!owner->call(r,out)||out.a!=expected.next()||memcmp(expected.words,_campaignRandom.words,sizeof(expected.words)))return fail("Host did not consume exactly one shared source RNG word");
  const bool enabled=_events[4].enabled;const uint number=_events[12].number,type=_events[12].type;
  if(!send(kCabinAevEnabled,4,!enabled)||_events[4].enabled==enabled||!send(kCabinAevEnabled,4,enabled)||!send(kCabinAevNumber,12,3)||!send(kCabinAevType,12,10)||_events[12].number!=3||_events[12].type!=10||!send(kCabinAevNumber,12,number)||!send(kCabinAevType,12,type))return fail("Host wrote a shadow area instead of the room AEV owner");
  if(send(kCabinAevEnabled,_events.size(),1)||send(kCabinAevType,12,256)||send(kCabinAevNumber,12,65536)||_events[12].type!=type||_events[12].number!=number)return fail("Invalid AEV request mutated actual areas");
  if(!send(kCabinSelectCamera,18)||_cameraIndex!=18||!send(kCabinCameraNotification,1))return fail("Source encounter camera did not load into the actual room");
  r.operation=kCabinCameraSettled;if(!owner->call(r,out)||!out.a||!cabinRuntimeBusy()||!send(kCabinCameraNotification,0))return fail("Host fabricated camera completion or lost pending ownership");
  if(send(kCabinSelectCamera,_cameras.size())||_cameraIndex!=18||!send(kCabinSelectCamera,cut))return fail("Invalid source camera changed the room view");
  r.operation=kCabinContextRead;r.a=0;if(!owner->call(r,out)||out.a||!send(kCabinContextWrite,0))return fail("Source task context initial read/write failed");
  if(!owner->call(r,out)||out.a!=1)return fail("Source task context was not shared");
  const auto controlsBefore=_nativeControl;_nativeControl.word34|=0x20;
  CabinR314Reply pauseWords;if(!owner->call(CabinR314Call(kCabinPauseWords),pauseWords)||pauseWords.b!=_nativeControl.word34)return fail("Room scheduler does not read the actual shared global34 owner");_nativeControl=controlsBefore;
  if(!send(kCabinGlobalBit,0x30,8,1)||!(_nativeControl.word30&(1U<<8))||!cabinControlsLocked()||!cabinRuntimeBusy())return fail("Source global control lock has no live owner");
  const auto held=_playerPosition;_keys[0]=true;updatePlayer(33);_keys[0]=false;
  ProgressState saved;
  if(_playerPosition!=held||writeProgress(_progress,"cabin-native-incomplete-must-refuse",saved)||loadRoom(3,0x13))return fail("Transient room task lock allowed movement, room replacement or save");
  if(!send(kCabinGlobalBit,0x30,8,0)||cabinControlsLocked()||cabinRuntimeBusy())return fail("Native control lock did not release");
  if(send(kCabinPlayerControllerReset,0,0,0,0,player)||owner->queue(100)||_progress.campaign.get(1,45))return fail("Missing reset/Lisa owner was accepted or completed the encounter");
  if(!send(kCabinActorMotion,0x51,0,0x10,0,player)||!playerScriptOwned())return fail("Room host did not hand source motion to the current player");
  r=CabinR314Call(kCabinActorPose);r.actor=player;r.p=Math::Vector3d(-70,0,-620);r.q=Math::Vector3d(0,1.5707963705f,0);
  if(!owner->call(r,out)||_playerPosition!=r.p||!send(kCabinPlayerWeaponMode,1,0,0,0,player)||_playerScript->equipmentVisible||!send(kCabinPlayerWeaponMode,0,0,0,0,player)||!_playerScript->equipmentVisible||!send(kCabinPlayerResume,0,0,0,0,player)||playerScriptOwned())return fail("Native room/player placement/equipment/handback services disagree");
  if(memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots)))return fail("Native room service exercise changed inventory/story");
  // Fresh concrete host.101 sees the flag earned by the ordinary pickup
  // UI below, never a fixture write of3/96. Stop before unbound103/104.
  if(!loadRoom(3,0x14,&entry)||owner->call(CabinR314Call(kCabinPlayer),out))return fail("Replaced room accepted a stale native host");
  owner=_cabinNative;
  if(!owner->queue(101))return fail("Concrete source task101 did not queue");
  owner->advance(33);if(owner->tasks()!=1||owner->callback(1))return fail("Task101 advanced without the accepted Crank");
  const auto&a=_events[6];Math::Vector3d center;for(const auto&v:a.polygon)center+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);
  bool reachable=false;
  for(int x=-100;x<=100&&!reachable;x+=10)for(int z=-100;z<=100&&!reachable;z+=10){float y;const float px=center.x()+x,pz=center.z()+z;if(!floorHeight(_collisionMesh,px,pz,a.floor*50.f,30,30,y))continue;_playerPosition=Math::Vector3d(px,y,pz);_playerYaw=atan2f(-float(x),-float(z));reachable=currentInteraction()==6;}
  if(!reachable)return fail("Native task exercise could not reach actual Crank pickup");
  interact();finish(false);owner->advance(33);if(_progress.campaign.get(3,96)||owner->tasks()!=1||owner->callback(1))return fail("Cancelled pickup fired the source task");
  interact();finish(true);if(!_progress.campaign.get(3,96)||_progress.inventory.count(60)!=1)return fail("Normal pickup did not earn actual Crank flag");
  _focusPaused=true;owner->advance(100);_focusPaused=false;owner->advance(0);
  if(owner->tasks()!=1||owner->callback(1))return fail("Paused/zero-time source task advanced");
  if(!owner->advance(33)||owner->tasks()!=2||owner->callback(1)!=100||!_events[5].enabled||_events[4].enabled||_cameraRegions[3].enabled||_progress.campaign.get(1,45))return fail("Source101 did not bind actual AEV/camera/callback/deferred task owners");
  const uint afterCut=_cameraIndex;
  _playerPosition=Math::Vector3d(-100,100,-300);
  if(!owner->encounterAreaEntered()||owner->queue(100)||owner->tasks()!=2||_cameraIndex!=afterCut||_progress.campaign.get(1,45))return fail("Automatic scene admission bypassed unbound encounter owners");
  _events[5].enabled=false;if(owner->encounterAreaEntered())return fail("Disabled actual AEV still admitted the scene");
  const uint32 retained34=_nativeControl.word34^0x80000000U;_nativeControl.word34=retained34;
  _cabinNative.reset();
  const auto exit=_doors[0];if(!loadRoom(exit.stage,exit.room,&exit.destination,exit.cut,exit.yaw))return fail("Native host teardown prevented normal room return");
  if(_nativeControl.word34!=retained34)return fail("Room replacement reconstructed the shared game control owner");_nativeControl=controlsBefore;
  debug("HD Cabin native: character%u actual task101 after normal Crank acceptance, native AEV/camera/player/control owners, pause, deferred removal and incomplete-encounter conservation PASS",character);
 }
 debug("HD Cabin native: PASS two actual Engine profiles; room host core services only. Full retail initializer/ABI remains guarded; the separate native Cabin encounter has its own gameplay proof");_status.clear();return true;
}
} }
