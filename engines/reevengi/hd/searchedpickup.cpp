/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/system.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
// Original uEventSce3/event0x3c (0x668d50). The high word written by
// 0x481830 selects a static open-container close-up. It is not a drawer
// animation or a Small Key requirement. The item actor is hidden outside
// this task, then revealed while the ordinary take/cancel transaction runs.
bool ProbeEngine::beginSearchedPickup(uint index) {
	if (_searchedPickup>=0 || index>=_pickups.size()) return false;
	const RoomPickup &pickup=_pickups[index];
	if (pickup.searchCut<0 || uint(pickup.searchCut)>=_cameras.size() ||
	    !pickupAvailable(pickup,_progress) || pickup.event>=_events.size() ||
	    !canReachEvent(_events[pickup.event],_playerPosition,_playerYaw) || !itemMessage(pickup.item)) return false;
	if (!_sound || !_sound->prepareRoomCue(0x3a,_status)) return false;
	const uint previous=_cameraIndex;
	if (!loadBackground(pickup.searchCut)) return false;
	_searchedPickup=index; _searchedReturnCut=previous; _searchedTimer=0;
	memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false; _running=false;
	_sound->roomCue(0x3a);
	debug("HD searched pickup: area%u, close-up%d, bank1 cue3a, wait20",pickup.event,pickup.searchCut);
	return true;
}
bool ProbeEngine::updateSearchedPickup(uint32 elapsed) {
	if (_searchedPickup<0 || !elapsed || _paused || _focusPaused || _gameMenuOpen) return false;
	if (_searchedTimer<0) return _dialogPages.empty() && finishSearchedPickup();
	_searchedTimer+=MIN<uint32>(elapsed,100)*0.03f;
	if (_searchedTimer<20) return false;
	if (uint(_searchedPickup)>=_pickups.size()) return finishSearchedPickup();
	const RoomPickup &pickup=_pickups[_searchedPickup];
	const GameMessage *name=itemMessage(pickup.item);
	if (!name || !showMessage(Common::String::format("Take %u x ",pickup.quantity)+name->text+"?")) return finishSearchedPickup();
	_pendingPickup=true; _pendingWorldPickup=_searchedPickup; _pendingUseItem=0;
	_searchedTimer=-1;
	return true;
}
bool ProbeEngine::finishSearchedPickup() {
	if (_searchedPickup<0) return true;
	// Keep the task active on a failed background restore; retry without
// granting another reward or leaving the player visible in the close-up.
	if (_searchedReturnCut<0 || !loadBackground(_searchedReturnCut)) return false;
	_searchedPickup=_searchedReturnCut=-1; _searchedTimer=0;
	return true;
}
} }
