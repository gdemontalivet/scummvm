/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyFileCatalog(){
 const auto fail=[&](const char *m){warning("HD files detail: %s",_status.c_str());_status=m;return false;};
 const auto finish=[&](){for(uint i=0;i<128 && !_dialogPages.empty();++i)closeDialog(true);return _dialogPages.empty();};
 const auto capture=[&](const char *name){
  Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());image.fillRect(image.getRect(),0);drawFiles(image);
  bool ok=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out&&Image::writePNG(*out,image);}image.free();return ok;
 };
 if(_itemRules.fileMenu.size()!=25)return fail("Original four-group file menu is incomplete");
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();
  _inventoryOpen=_examineOpen=_filesOpen=_mapOpen=false;
  if(!loadRoom(1,6))return fail("File viewer fixture room failed to load");
  // Explicit collected-file fixture, NOT an earned world-pickup/room proof.
  // File211 must be readable without a bag slot and retain actual save flags.
  if(showCollectedFile(11,2))return fail("Uncollected Plant 42 report became readable");
  while(_progress.inventory.add(34)){}
  const auto bag=_progress.inventory;_progress.campaign.set(3,484);
  const auto only=collectedFiles();if(only.size()!=1 || only[0]!=11)return fail("File211 collection flag did not select FileMes11");
  if(!saveProgress("openre-hd-file-catalog-verify") || !loadProgress("openre-hd-file-catalog-verify") || !_progress.campaign.get(3,484))return fail("Report collection did not survive private disk reload");
  _inventoryOpen=true;openFiles();if(!_filesOpen)return fail("Report Files menu could not open");fileMenuKey(Common::KEYCODE_RETURN);
  if(_filesOpen || _dialogPages.size()!=13 || _dialogPages[0]!="PLANT 42 REPORT")return fail("Original Plant 42 report text/pages differ");
  if(!finish() || !_filesOpen || !_inventoryOpen || memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots)))return fail("Report changed full bag or failed return to Files");
  fileMenuKey(Common::KEYCODE_ESCAPE);_inventoryOpen=false;
  // Every authored catalog slot and actual alternate-letter/journal branch.
  for(const auto &entry:_itemRules.fileMenu)_progress.campaign.set(3,entry.collectedBit);
  if(collectedFiles().size()!=20)return fail("Alternate collection flags duplicated catalog rows");
  Common::String text;Common::Array<Common::String> pages;
  for(uint id=0;id<20;++id)if(!originalFileText(id,_progress.campaign,text) || !messagePages(text,pages))return fail("An authored catalog file could not resolve");
  for(uint bits=0;bits<8;++bits){
   auto flags=_progress.campaign;for(uint n=0;n<3;++n){flags.set(3,499+n,bits&(1<<n));flags.set(3,496+n,bits&(1<<n));}
   // With none of499/500/501 the diary has no collected sections and the
   // original GM chain is intentionally blank; it has no catalog entry.
   if((bits && !originalFileText(3,flags,text)) || !originalFileText(13,flags,text))return fail("Original diary/photo branch could not resolve");
  }
  _inventoryOpen=true;openFiles();if(!_filesOpen)return fail("Complete file catalog could not open");
  if(!character && !capture("files-catalog-first.png"))return fail("First catalog page capture failed");
  fileMenuKey(Common::KEYCODE_UP);if(_fileSelection!=19)return fail("File menu did not wrap to final row");
  if(!character && !capture("files-catalog-last.png"))return fail("Final catalog page capture failed");
  for(uint row=0;row<20;++row){
   const auto files=collectedFiles();const uint selected=_fileSelection,id=files[selected];
   fileMenuKey(Common::KEYCODE_RETURN);
   if(id==2)for(uint tick=0;tick<256 && _bookRead==2;++tick)updateBookReading(100);
   if(_filesOpen || _dialogPages.empty())return fail("Collected catalog file did not open through native menu input");
   if(!finish() || !_filesOpen || !_inventoryOpen || _fileSelection!=selected)return fail("File read lost menu selection/return owner");
   debug("HD files catalog: character%u row%u FileMes%u reread PASS",character,selected,id);
   fileMenuKey(Common::KEYCODE_DOWN);
  }
  if(memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots)))return fail("Complete catalog read changed full bag");
  fileMenuKey(Common::KEYCODE_ESCAPE);_inventoryOpen=false;
 }
 debug("HD files catalog: PASS actual25 PE rows/20 slots, all authored texts/variants, native menu wrap/scroll/read/return, File211 full-bag/private-save fixtures for Chris/Jill; no world acquisition or earned Residence route claimed");_status.clear();return true;
}
} }
