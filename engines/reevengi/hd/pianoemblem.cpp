/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactPianoEmblem() {
	if(_customRoom || _stage!=1 || _room!=15 || !_piano.loaded || !_piano.passageOpen || pianoBusy() || _progress.campaign.get(1,64) || _events.size()!=16 || !canReachEvent(_events[0],_playerPosition,_playerYaw))return false;
	const uint item=pianoEmblem(_progress);if(!item)return false;
	const GameMessage *name=itemMessage(item);
	if(name && showMessage("Take the "+name->text+"?")){_pendingPickup=true;_pendingWorldPickup=-1;_pendingUseItem=0;_pendingPianoEmblem=item;}
	return true;
}
bool ProbeEngine::confirmPianoEmblem(uint item) {
	if(_customRoom || _stage!=1 || _room!=15 || pianoBusy() || _paused || _focusPaused || _events.size()!=16 || !canReachEvent(_events[0],_playerPosition,_playerYaw))return false;
	ProgressState candidate=_progress;if(!takePianoEmblem(candidate,item)){_status="There is no room in your inventory, or the emblem is absent";return false;}
	Common::Array<StoryActor> prepared;
	if(!preparePianoActors(candidate,prepared) || !_sound->prepareRoomCue(20,_status) || !_sound->prepareRoomCue(22,_status) || !loadInventoryIcon(item))return false;
	const uint camera=_cameraIndex;if(!loadBackground(5))return false;
	_progress=candidate;_notice.clear();_noticeUntil=0;_piano.gateReturnCut=camera;_piano.gateMotion.height=_piano.gatePosition.y();_piano.gateMotion.wait=0;_piano.gateMotion.direction=-1;
	_sound->pianoGateCue(20);memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();
	debug("HD piano emblem: original item%u taken, collected%u; gate lowering at1.5/unit",item,item==70 ? 135 : 134);return true;
}
bool ProbeEngine::usePianoEmblem(uint item) {
	if((item!=69 && item!=70) || _customRoom || _stage!=1 || _room!=15 || !_piano.loaded || !_inventoryOpen || pianoBusy() || _paused || _focusPaused ||
	   _inventorySelection>=_progress.inventory.capacity || _progress.inventory.slots[_inventorySelection].item!=item || _events.size()!=16 ||
	   !canReachEvent(_events[item==69 ? 6 : 7],_playerPosition,_playerYaw))return false;
	ProgressState candidate=_progress;if(!placePianoEmblem(candidate,_inventorySelection))return false;
	Common::Array<StoryActor> prepared;
	if(!preparePianoActors(candidate,prepared) || !_sound->prepareRoomCue(20,_status) || !_sound->prepareRoomCue(21,_status) || !_sound->prepareRoomCue(63,_status))return false;
	const uint camera=_cameraIndex;if(!loadBackground(5))return false;
	_progress=candidate;_notice.clear();_noticeUntil=0;_piano.gateReturnCut=camera;_piano.gateMotion.height=_piano.gatePosition.y();_piano.gateMotion.wait=40;_piano.gateMotion.direction=1;
	_inventoryOpen=false;_inventoryMenu=-1;_sound->roomCue(63);memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();
	debug("HD piano emblem: original item%u placed, collected%u cleared; source40-unit delay before gate raise",item,item==70 ? 135 : 134);return true;
}
bool ProbeEngine::updatePianoGate(uint32 elapsed) {
	if(_customRoom || _stage!=1 || _room!=15 || !_piano.gateMotion.direction || !elapsed || _paused || _focusPaused || !_roomMode ||
	   _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone)return false;
	PianoGate next=_piano.gateMotion;const bool opening=next.direction>0;bool finished=false;
	if(!advancePianoGate(next,MIN<uint32>(elapsed,100)*.03f,finished))return false;
	if(_piano.gateMotion.wait>0 && !next.wait)_sound->pianoGateCue(20);
	if(finished){
		PianoScene state=_piano;state.gateClosed=!opening;SceneMesh collision;
		if(!buildPianoCollision(state,collision))return false;
		_collisionMesh=collision;_piano.gateClosed=!opening;_sound->stopPianoGateCue();_sound->roomCue(opening ? 21 : 22);
	}
	_piano.gateMotion=next;_piano.gatePosition.y()=next.height;
	if(finished){loadBackground(_piano.gateReturnCut);debug("HD piano gate: %s, original auxiliary5 %s, player control restored",opening ? "raised" : "lowered",opening ? "removed" : "restored");}
	return true;
}
} }
