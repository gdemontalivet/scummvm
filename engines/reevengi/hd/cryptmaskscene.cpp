/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactCryptMask() {
 if(_customRoom || !_graveyard.loaded || !_graveyard.tomb.opened || graveyardOpening() || _events.size()<14)return false;
 for(uint item:{126U,127U,128U,125U}){
  const auto *mask=cryptMaskProfile(item);if(!canReachEvent(_events[mask->inspectArea],_playerPosition,_playerYaw))continue;
  const auto *message=findMessageById(_roomMessages,mask->message+(_progress.campaign.get(1,mask->bit) ? 1:0));
  const uint previous=_cameraIndex;if(!message || !loadBackground(mask->cut))return true;
  if(showMessage(message->text))_graveyard.mask.inspectReturn=previous;else loadBackground(previous);
  return true;
 }
 return false;
}
bool ProbeEngine::useCryptMask(uint item) {
 const auto *mask=cryptMaskProfile(item);
 if(!mask || _customRoom || !_graveyard.loaded || !_graveyard.tomb.opened || graveyardOpening() || _events.size()<14 || !canReachEvent(_events[mask->useArea],_playerPosition,_playerYaw))return false;
 auto next=_progress;if(!placeCryptMask(next,_inventorySelection))return true;
 const auto *name=itemMessage(item);
 if(name && showMessage("Place the "+name->text+"?")){
  _graveyard.mask.pending=item;_inventoryOpen=false;_pendingUseItem=item;_pendingPickup=false;_pendingWorldPickup=-1;
 }
 return true;
}
bool ProbeEngine::cryptMaskDialog(bool accept) {
 auto &s=_graveyard.mask;
 if(!s.pending && s.inspectReturn<0)return false;
 if(accept && _dialogPage+1<_dialogPages.size())return false;
 const uint item=s.pending;const int inspection=s.inspectReturn;
 s.pending=0;s.inspectReturn=-1;_dialogPages.clear();_dialogPage=0;_pendingUseItem=0;_pendingPickup=false;_pendingWorldPickup=-1;
 if(inspection>=0){loadBackground(inspection);return true;}
 if(!accept)return true;
 const auto *mask=cryptMaskProfile(item);
 if(!mask || !_graveyard.loaded || graveyardOpening() || _events.size()<14 || !canReachEvent(_events[mask->useArea],_playerPosition,_playerYaw))return true;
 auto next=_progress;if(!placeCryptMask(next,_inventorySelection))return true;
 const uint previous=_cameraIndex;
 // Check both cinematic views before committing ownership. Saving and room
 // changes are blocked throughout; the flag and item form one transaction.
 if(!loadBackground(20) || !loadBackground(mask->cut)){const auto error=_status;loadBackground(previous);_status=error;return true;}
 _progress=next;s.item=item;s.stage=cryptMaskCount(_progress);s.phase=1;s.time=0;s.frame=0;s.returnCut=previous;
 configureCryptMaskEvents(_events,_progress,_status);_cameraPan.reset();memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_running=false;
 debug("HD crypt mask: item%u placed, source bank1/%u; coffin stage%u",item,mask->bit,s.stage);return true;
}
bool ProbeEngine::updateCryptMask(uint32 elapsed) {
 auto &s=_graveyard.mask;
 if(!s.active() || !_roomMode || _customRoom || !elapsed || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 float units=MIN<uint32>(elapsed,100)*.03f;
 while(units>.00001f && s.phase<4){
  const float duration=s.phase==3 ? 5.f:30.f;
  const float used=MIN(units,duration-s.time);units-=used;s.time+=used;
  if(s.time<duration-.00001f)break;
  s.time=0;++s.phase;
  if(s.phase==2 && _sound)_sound->roomCue(0x14);
  if(s.phase==3 && !loadBackground(20))return false;
  if(s.phase==4){
   const uint cue[]={0x18,0x1f,0x18,0x1e},second[]={0x22,0x23,0x24};
   if(_sound){_sound->roomCue(cue[s.stage-1]);if(s.stage<4)_sound->roomCue(second[s.stage-1]);}
  }
 }
 if(s.phase==4){
  const float old=s.time;s.time+=units;
  if(s.stage==4){
   if(old<20 && s.time>=20 && _sound)_sound->roomCue(0x21);
   if(old<35 && s.time>=35)loadBackground(10);
   if(old<60 && s.time>=60 && _sound)_sound->roomCue(0x17);
  }
  // Source606170 changes motion speed to1.5 at elapsed35. Earlier
  // stages use their authored60/210/50-frame motions at normal speed.
  s.frame=s.stage==4 && s.time>35 ? 35+(s.time-35)*1.5f:s.time;
  if(!poseCryptCoffin(_graveyard,s.stage,s.frame,_status))return false;
  const float duration=s.stage==1 ? 60.f:s.stage==2 ? 210.f:s.stage==3 ? 60.f:165.f;
  if(s.time>=duration){
   if(!poseCryptCoffin(_graveyard,s.stage,_graveyard.coffinMotions[s.stage-1].frames-1,_status))return false;
   const uint previous=s.returnCut;s=CryptMaskSequence();_staticRaster.clear();configureCryptMaskEvents(_events,_progress,_status);loadBackground(previous);_cameraPan.reset();
   // The original event0x72 boss and reward callback are separate. Placing
   // masks never invents a defeated enemy or grants the Stone & Metal Object.
   debug("HD crypt mask: source coffin stage%u settled; encounter/reward unchanged",cryptMaskCount(_progress));
  }
 }
 return true;
}
void ProbeEngine::skipCryptMask() {
 if(!_graveyard.mask.active())return;
 // Run the same bounded transitions and cue markers as ordinary playback.
 // No synthetic story completion or reward flags are introduced by skipping.
 for(uint i=0;i<120 && _graveyard.mask.active();++i)updateCryptMask(100);
}
} }
