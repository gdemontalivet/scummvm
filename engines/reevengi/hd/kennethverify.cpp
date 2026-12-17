/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "common/savefile.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyKenneth(){
 const ProgressState previous=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const auto feet=_playerPosition;const float yaw=_playerYaw;
 const auto fail=[&](const char *text){warning("HD Kenneth detail: %s; contact%u pending%u actors%u position%.2f %.2f %.2f yaw%.2f",_status.c_str(),kennethContact(),_pendingKennethFilm,_storyActors.size(),_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),_playerYaw);_status=text;return false;};
 const auto finish=[&](bool accept){for(uint i=0;i<32 && !_dialogPages.empty();++i)closeDialog(accept);};
 const auto capture=[&](const char *name){if(!_dialogPages.empty())_dialogRevealAll=true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();bool ok=true;if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());ok=out && Image::writePNG(*out,image);}image.free();return ok;};
 const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
 _progress.startChris();const Math::Vector3d arrival(-1029.4f,400,129.6f);
 if(!loadRoom(1,3,&arrival,8,float(M_PI)) || _storyActors.size()!=1 || _storyActors[0].npc!=5 || kennethContact() || showCollectedFile(1,0))return fail("Kenneth body/pre-reveal/file gates differ");
 _progress.campaign.set(1,3);if(!loadRoom(1,3,&arrival,8,float(M_PI)))return false;
 for(uint i=0;i<30 && !kennethContact();++i){_keys[0]=true;updatePlayer(16);_keys[0]=false;}
 if(!kennethContact())return fail("Cannot walk from original reveal handoff to Kenneth's source area");
 const auto contact=_playerPosition;const float heading=_playerYaw;const auto pose=_storyActors[0].pose;
 if(_storyActors[0].normals.size()!=pose.size() || !loadBackground(8))return fail("Kenneth's original posed lighting normals are absent");
 Graphics::Surface layer;layer.copyFrom(_background);auto depth=_roomDepth;ActorFlash flash;flash.roomLights=&_roomGeometry;flash.roomCut=8;drawStoryActors(layer,RoomProjection(_cameras[8], kSceneWidth, kSceneHeight),depth,flash);
 uint pixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)pixels+=READ_UINT32(layer.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));layer.free();
 if(pixels<500 || !capture("kenneth-body.png"))return fail("Kenneth is invisible behind original room depth");
 _focusPaused=true;updateRichard(100);_focusPaused=false;if(_storyActors[0].pose!=pose)return fail("Stationary Kenneth changed pose");
 _playerYaw=heading+float(M_PI);interact();if(_pendingKennethFilm)return fail("Wrong-facing inspection granted a film request");finish(false);_playerYaw=heading;
 interact();if(!_pendingKennethFilm || _dialogPages.size()!=2 || !capture("kenneth-inspection.png"))return fail("Original holding-something inspection is absent");finish(false);
 if(_progress.campaign.get(3,483) || _pendingKennethFilm)return fail("Cancelled inspection acquired Kenneth's film");
 interact();_playerPosition.x()=0;finish(true);_playerPosition=contact;if(_progress.campaign.get(3,483))return fail("Stale inspection acquired the distant film");
 Common::String text;if(!collectedFileText(1,text))return false;const auto files=_fileMessages;
 interact();for(auto &m:_fileMessages)if(m.id==1)m.text="<UNSUPPORTED>";finish(true);_fileMessages=files;if(_progress.campaign.get(3,483))return fail("Failed file presentation published collection");
 const Inventory inventory=_progress.inventory;while(_progress.inventory.add(33)){}const Inventory full=_progress.inventory;
 const char *before="hd-kenneth-before",*after="hd-kenneth-after";
 const auto cleanup=[&](){for(const char *prefix:{before,after})for(const char *suffix:{"-a.sav","-b.sav"})_system->getSavefileManager()->removeSavefile(Common::String(prefix)+suffix);};cleanup();
 if(!saveProgress(before))return false;
 interact();closeDialog(true);closeDialog(true);
 if(!_progress.campaign.get(3,483) || _dialogPages.empty() || _bookRead!=3 || collectedFiles().size()!=1 || collectedFiles()[0]!=1 || !capture("kenneth-film.png"))return fail("Kenneth's film did not enter Files with a full inventory");
 for(uint i=0;i<Inventory::kMaxSlots;++i)if(_progress.inventory.slots[i].item!=full.slots[i].item || _progress.inventory.slots[i].quantity!=full.slots[i].quantity)return fail("Film consumed a normal inventory slot");finish(true);
 interact();if(_pendingKennethFilm || _dialogPages.size()!=2 || _dialogPages[1].contains("holding"))return fail("Collected film did not select original throat inspection");finish(true);
 _inventoryOpen=true;openFiles();if(!_filesOpen || !capture("kenneth-files-menu.png"))return fail("Collected film is absent from Files menu");fileMenuKey(Common::KEYCODE_RETURN);if(_filesOpen || _bookRead!=3 || _dialogPages.empty())return fail("Film cannot be reread from Files");finish(true);if(!_filesOpen || !_inventoryOpen)return fail("Film did not return to Files");_filesOpen=_inventoryOpen=false;
 if(!saveProgress(after) || !loadProgress(before) || _progress.campaign.get(3,483) || !loadProgress(after) || !_progress.campaign.get(3,483) || _storyActors.size()!=1 || !_dialogPages.empty() || _pendingKennethFilm)return fail("Body/film pre/post disk state failed");
 // Rebind the connected stair hall and return; the corpse/file identity
 // must persist independently of the first zombie. Door traversal has its
 // separate collision/input/transition replay.
 const Math::Vector3d stairArrival(0,0,40);
 if(!loadRoom(1,18,&stairArrival,0,0) || !_storyActors.empty())return fail("Kenneth leaked into the stair hall");
 if(!loadRoom(1,3,&contact,8,heading) || _storyActors.size()!=1 || !_progress.campaign.get(3,483) || !capture("kenneth-return.png"))return fail("Kenneth or his acquired film vanished on room return");
 _progress.inventory=inventory;cleanup();_progress=previous;_campaignRandom=random;if(!loadRoom(stage,room,&feet,cut,yaw))return false;
 debug("HD Kenneth: PASS original pl05 corpse/resting transform/posed room lighting, %u original-depth pixels; original AEV14/7 reveal gate, inspection5->0, file1/bit483, cancel/facing/stale/presentation failure, full bag, Files reread, pre/post disk and room return",pixels);return true;
}
} }
