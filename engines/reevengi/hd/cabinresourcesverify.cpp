/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cabinassets.h"
#include "engines/reevengi/hd/cabinruntimeverify.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyCabinPrerequisites() {
 const auto fail=[&](const char *message){warning("HD Cabin prerequisite detail: %s",_status.c_str());_status=message;return false;};
 if(!verifyCabinAssets(ConfMan.getPath("path"),_status))return fail("Original Cabin asset decoder/pose preflight failed");
 CabinPipelineReport pipeline;
 if(!verifyCabinRuntimePipeline(ConfMan.getPath("path"),pipeline,_status))return fail("Original Cabin runtime component pipeline failed");
 if(!_sound || !_sound->verifyLisaAudio(_status))return fail("Original Lisa native audio ownership preflight failed");
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
 _wide=false;_roomMode=true;_paused=false;_gameMenuOpen=false;
 if(!loadGameFonts())return false;
 const auto capture=[&](const char *name,bool map){
  Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,format);image.fillRect(image.getRect(),format.RGBToColor(18,17,16));
  if(map)drawMap(image);else drawDialog(image);
  bool ok=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}
  image.free();return ok;
 };
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();
  _inventoryOpen=_examineOpen=_filesOpen=_mapOpen=false;
  Common::String text;Common::Array<Common::String> pages;
  if(!originalFileText(29,_progress.campaign,text) || !messagePages(text,pages) || pages.size()!=5 || pages[0]!="A family picture" || !text.contains("dadddy atached first"))return fail("Cabin item229 did not resolve the original FileMes29 journal");
  if(showCollectedFile(29,2) || !_dialogPages.empty())return fail("Uncollected Cabin journal appeared in the file menu");
  // An explicit presentation fixture, not a claimed world pickup: exercise
  // the acquired-file backing owner with a full bag for both characters.
  _progress.campaign.set(3,502);
  while(_progress.inventory.add(6,1,1)){}
  if(!_progress.inventory.valid())return fail("Full-bag file presentation fixture is invalid");
  const Inventory bag=_progress.inventory;
  _inventoryOpen=true;openFiles();const auto files=collectedFiles();
  if(!_filesOpen || files.size()!=1 || files[0]!=29)return fail("Collected Cabin journal is absent from Files");
  fileMenuKey(Common::KEYCODE_RETURN);
  if(_filesOpen || _inventoryOpen || _dialogPages.empty())return fail("Cabin journal did not open through the Files menu");
  _dialogRevealAll=true;
  if(!character && !capture("cabin-family-journal.png",false))return fail("Cabin journal UI capture failed");
  for(uint n=0;n<80 && !_dialogPages.empty();++n)closeDialog(true);
  if(!_filesOpen || !_inventoryOpen || !_dialogPages.empty() || memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots)))return fail("Cabin journal changed the full bag or failed to return to Files");
  fileMenuKey(Common::KEYCODE_ESCAPE);
  CampaignFlags reveal;reveal.set(3,502);
  if(!_mapData.revealCourtyard(reveal))return fail("Cabin map304 could not reveal the original courtyard table mask");
  uint count=0;for(const auto &room:_mapData.rooms){
   const bool expected=room.acquisitionMask&16;
   if(reveal.get(7,room.flag)!=expected || reveal.get(5,room.flag))return fail("Cabin courtyard map revealed another area or invented an explored room");
   if(expected){++count;if(room.stage!=3 || room.region!=1 || room.floor!=2 || !(room.room<=2 || room.room==4 || room.room==5 || (room.room>=17 && room.room<=20)))return fail("Original map304 courtyard room membership differs");}
  }
  if(count!=9 || reveal.get(3,468))return fail("Map reveal mixed the acquisition callback with the collection flag");
  // Display-only map UI fixture. No Cabin door, walking or acquisition is
  // implied by selecting its authored map record here.
  _progress.campaign=reveal;_progress.campaign.set(3,468);_stage=3;_room=20;_playerPosition=Math::Vector3d(-390,0,-180);
  if(!openMap() || _mapRegion!=1 || _mapFloor!=2 || _mapArtStage!=3)return fail("Cabin map UI did not open the original Courtyard1F atlas");
  if(!character && !capture("cabin-courtyard-map.png",true))return fail("Courtyard map UI capture failed");
  mapKey(Common::KEYCODE_ESCAPE);_inventoryOpen=false;
  Common::Array<byte> saved;ProgressState restored;
  if(!encodeProgress(_progress,saved,_status) || !decodeProgress(saved,restored,_status) || memcmp(restored.campaign.words,_progress.campaign.words,sizeof(restored.campaign.words)) || memcmp(restored.inventory.slots,bag.slots,sizeof(bag.slots)))return fail("Native save codec lost Cabin file/map backing flags or changed the bag");
 }
 debug("HD Cabin prerequisites: PASS original resource/pose preflight, FileMes29 five nonempty pages, full-bag Chris/Jill Files navigation, exact9-room Courtyard mask16 and original map UI, native save codec conservation. Presentation fixtures only; no Cabin pickup, Lisa actor/encounter, walking route or room-return proof claimed");
 _status.clear();return true;
}
} }
