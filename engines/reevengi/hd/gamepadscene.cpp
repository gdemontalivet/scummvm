/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
#include "common/system.h"
#include "common/config-manager.h"
#include "engines/util.h"

namespace Reevengi { namespace HD {
bool ProbeEngine::pollInputEvent(Common::Event &event,bool cinematic) {
	const bool menu=_gameOver.active || diningClockBusy() || _gameMenuOpen || _inventoryOpen || _boxOpen || _filesOpen || _examineOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || !_roomMode;
	_gamepad.context((cinematic || (_searchedPickup>=0 && !menu) || ((_specimenAction!=0 || armoryBusy() || galleryBusy() || crestTombsBusy() || windGateBusy() || tigerBusy() || greenhouseBusy() || diningStatueBusy() || _graveyard.mask.active() || _graveyard.bossBusy()) && !menu)) ? kPadCinematic : menu ? kPadMenuContext : kPadPlay);
	if (_gamepad.poll(event)) return true;
	Common::Event raw;
	while (_eventMan->pollEvent(raw)) {
		_gamepad.feed(raw,_knifeInput.ready || (_capture.active() && _capture.playerHeld),firearmItem(_progress.equippedWeapon),_system->getMillis());
		if (_gamepad.poll(event)) return true;
	}
	_gamepad.repeat(_system->getMillis());
	return _gamepad.poll(event);
}
void ProbeEngine::handleInputEvent(const Common::Event &event,uint32 &lastUpdate) {
	if (event.type == Common::EVENT_FOCUS_LOST) {
		memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false; _running = false;
		_specimenNormal.playerMashPressed=false;
		_focusPaused = true; _gameplayTime=GameplayTime();lastUpdate=_system->getMillis(); _sound->pause(true); return;
	}
	if (event.type == Common::EVENT_FOCUS_GAINED) { _focusPaused = false; _gameplayTime=GameplayTime();lastUpdate=_system->getMillis(); _sound->pause(_gameMenuOpen || _gameOver.active); return; }
	if (event.type == Common::EVENT_MAINMENU) {
		_gamepad.context(kPadCinematic);
		memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false; _running = false;
		openMainMenuDialog(); syncSoundSettings(); lastUpdate = _system->getMillis(); draw(); return;
	}
	if (event.type != Common::EVENT_KEYDOWN && event.type != Common::EVENT_KEYUP)
		return;
	const Common::KeyCode key = event.kbd.keycode;
	if (event.type==Common::EVENT_KEYUP) {
		// Device release edges remain valid while a scripted/player reaction
		// owns the controller; never retain a direction after its key is up.
		const Common::KeyCode released[] = { Common::KEYCODE_w, Common::KEYCODE_s, Common::KEYCODE_a, Common::KEYCODE_d, Common::KEYCODE_q, Common::KEYCODE_e };
		for (uint i=0;i<ARRAYSIZE(released);++i)if(key==released[i])_keys[i]=false;
		if(key==Common::KEYCODE_LSHIFT || key==Common::KEYCODE_RSHIFT)_running=false;
		if (key==Common::KEYCODE_r) _handgunReload=false;
		if (key==Common::KEYCODE_LCTRL || key==Common::KEYCODE_RCTRL) _knifeInput.ready=false;
		if (key==Common::KEYCODE_SPACE) _knifeInput.attack=false;
		if (key==Common::KEYCODE_UP || key==Common::KEYCODE_DOWN) _knifeInput.height=1;
	}
	if (_searchedPickup>=0 && _dialogPages.empty()) return;
	if (_doorTransition.active()) {
		if (event.type == Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused &&
		    (key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER)) _doorTransition.skip();
		return;
	}
	if(_gameMenuOpen && _saveMenuMode==kSaveMenuNone && _dialogPages.empty()){
		if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused){gameMenuKey(key);lastUpdate=_system->getMillis();draw();}return;
	}
	if(_gameOver.active && !_gameMenuOpen && _saveMenuMode==kSaveMenuNone && _dialogPages.empty()){
		if(event.type!=Common::EVENT_KEYDOWN || event.kbdRepeat || _focusPaused)return;
		if(key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER){
			if(_gameOver.milliseconds<12000)_gameOver.milliseconds=12000;
			else if(openGameMenu())_gameMenuSelection=2;
			lastUpdate=_system->getMillis();draw();return;
		}
		if(key!=Common::KEYCODE_ESCAPE && key!=Common::KEYCODE_F6 && key!=Common::KEYCODE_F9 && key!=Common::KEYCODE_F10)return;
	}
 if(_graveyard.bossBusy()){if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && !_paused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){skipCryptBoss();lastUpdate=_system->getMillis();draw();}return;}
 if(_graveyard.mask.active()){if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && !_paused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){skipCryptMask();lastUpdate=_system->getMillis();draw();}return;}
 if(armoryBusy()){if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && !_paused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){skipArmory();lastUpdate=_system->getMillis();draw();}return;}
 if(galleryBusy()){if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && !_paused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){skipGallery();lastUpdate=_system->getMillis();draw();}return;}
 if(_specimenAction!=0){if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && !_paused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){skipSpecimen();lastUpdate=_system->getMillis();draw();}return;}
 if(tigerBusy()){if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && !_paused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){_tiger.frame=272;updateTiger(1);lastUpdate=_system->getMillis();draw();}return;}
 if(greenhouseBusy()){if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && !_paused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){_greenhouse.frame=370;updateGreenhouse(1);lastUpdate=_system->getMillis();draw();}return;}
 if(_greenhouse.dialog==2){if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused){greenhouseKey(key);draw();}return;}
	if(diningClockBusy()){
		if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused){diningClockKey(key);lastUpdate=_system->getMillis();draw();}return;
	}
	if(specimenBeeCaptured()){specimenBeeKey(key,event.type==Common::EVENT_KEYDOWN,event.kbdRepeat);return;}
	if(residenceRoomsKey(key,event.type==Common::EVENT_KEYDOWN,event.kbdRepeat)){draw();return;}
	if(!_gameMenuOpen && !_boxOpen && !_inventoryOpen && _dialogPages.empty() && _saveMenuMode==kSaveMenuNone && event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && key==Common::KEYCODE_ESCAPE){
		if(!openGameMenu()){_notice=_status;_noticeUntil=_system->getMillis()+4000;}lastUpdate=_system->getMillis();draw();return;
	}
 if(kitchenBusy() && !_gameMenuOpen){
  if(_kitchen.phase && event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){finishKitchenAmbush();draw();}return;
 }
 if(corpseBurnBusy() && !_gameMenuOpen)return;
 if(residenceBathBusy() && _dialogPages.empty() && !_gameMenuOpen)return;
 if(keeperBusy())return;
 if(artRoomBusy()){
  if(_artRoom.encounter && event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && !_paused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){finishArtEncounter();lastUpdate=_system->getMillis();draw();}
  return;
 }
 if(diningStatueBusy()){
  if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused && !_paused && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)){
   _diningStatue.frame=_diningStatue.motions[0].frames-1;updateDiningStatue(1);lastUpdate=_system->getMillis();draw();
  }return;
 }
	if((yawnBusy() || roofedPassageBusy()) && _dialogPages.empty())return;
	if (crestTombsBusy() || windGateBusy() || graveyardOpening() || armorBusy() || specimenBusy() || armoryBusy() || galleryBusy() || crestTombsBusy() || windGateBusy() || tigerBusy() || greenhouseBusy() || shotgunBusy() || darkRoomBusy() || fireplaceBusy() || pianoBusy()) return;
	if (captureKey(key,event.type==Common::EVENT_KEYDOWN,event.kbdRepeat)) return;
	if (_boxOpen || _inventoryOpen || !_dialogPages.empty() || _saveMenuMode != kSaveMenuNone) {
		const bool navigationRepeat=(_boxOpen || (_inventoryOpen && !_examineOpen && !_mapOpen && !_filesOpen) ||
			(_bookRead == 3 && !_inventoryOpen && !_dialogPages.empty())) &&
			(key==Common::KEYCODE_UP || key==Common::KEYCODE_DOWN || key==Common::KEYCODE_LEFT || key==Common::KEYCODE_RIGHT || key==Common::KEYCODE_PAGEUP || key==Common::KEYCODE_PAGEDOWN);
		if (event.type == Common::EVENT_KEYDOWN && !_focusPaused && (!event.kbdRepeat || navigationRepeat)) {
			if(!_inventoryOpen && !_dialogPages.empty() && dialogRevealing() && (key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER || key==Common::KEYCODE_SPACE || key==Common::KEYCODE_y)){
				_dialogRevealAll=true;draw();return;
			}
			if (_mapOpen) { if(!_focusPaused)mapKey(key); }
			else if (_filesOpen) fileMenuKey(key);
			else if (_boxOpen) itemBoxKey(key);
			else if (_inventoryOpen && _examineOpen) examinationKey(key);
			else if (_saveMenuMode != kSaveMenuNone && _dialogPages.empty()) saveMenuKey(key);
			else if (_inventoryOpen) inventoryKey(key);
			else if (_bookRead == 3 && !_inventoryOpen && !_dialogPages.empty() && (key == Common::KEYCODE_LEFT || key == Common::KEYCODE_PAGEUP)) {
				if (_dialogPage > 0) { --_dialogPage; _dialogRevealAll = true; if (_sound) _sound->confirm(); }
			} else if (_bookRead == 3 && !_inventoryOpen && !_dialogPages.empty() && (key == Common::KEYCODE_RIGHT || key == Common::KEYCODE_PAGEDOWN)) {
				if (_dialogPage + 1 < _dialogPages.size()) { ++_dialogPage; _dialogRevealAll = true; if (_sound) _sound->confirm(); }
			} else if (!_inventoryOpen && (key == Common::KEYCODE_ESCAPE || (dialogChoice() && key == Common::KEYCODE_n))) closeDialog(false);
			else if (!_inventoryOpen && (key == Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER || (!dialogChoice() && key == Common::KEYCODE_SPACE) || (dialogChoice() && key == Common::KEYCODE_y))) closeDialog(true);
			draw();
		}
		return;
	}
 if(residencePushOwnerBusy()){
  const Common::KeyCode held[]={Common::KEYCODE_w,Common::KEYCODE_s,Common::KEYCODE_a,Common::KEYCODE_d,Common::KEYCODE_q,Common::KEYCODE_e};
  for(uint i=0;i<ARRAYSIZE(held);++i)if(key==held[i])_keys[i]=event.type==Common::EVENT_KEYDOWN;
  if(key==Common::KEYCODE_LSHIFT||key==Common::KEYCODE_RSHIFT)_running=event.type==Common::EVENT_KEYDOWN;
  if(event.type==Common::EVENT_KEYDOWN&&!event.kbdRepeat&&key==Common::KEYCODE_ESCAPE){openGameMenu();draw();}
  return;
 }
	if (key==Common::KEYCODE_LCTRL || key==Common::KEYCODE_RCTRL) {
		_knifeInput.ready=event.type==Common::EVENT_KEYDOWN; return;
	}
	if (_roomMode && (_knifeInput.ready || _knife.phase!=KnifeState::kLowered || _handgun.phase!=HandgunState::kLowered) &&
	    (key==Common::KEYCODE_SPACE || key==Common::KEYCODE_UP || key==Common::KEYCODE_DOWN)) {
		if (key==Common::KEYCODE_SPACE) _knifeInput.attack=event.type==Common::EVENT_KEYDOWN;
		else _knifeInput.height=event.type==Common::EVENT_KEYDOWN ? (key==Common::KEYCODE_UP ? 0 : 2) : 1;
		return;
	}
	if (_roomMode && firearmItem(_progress.equippedWeapon) && key==Common::KEYCODE_r) {
		_handgunReload=event.type==Common::EVENT_KEYDOWN; return;
	}
	if (key == Common::KEYCODE_LSHIFT || key == Common::KEYCODE_RSHIFT) _running = event.type == Common::EVENT_KEYDOWN;
	const Common::KeyCode movement[] = { Common::KEYCODE_w, Common::KEYCODE_s, Common::KEYCODE_a, Common::KEYCODE_d, Common::KEYCODE_q, Common::KEYCODE_e };
	for (uint i = 0; i < ARRAYSIZE(movement); ++i)
		if (key == movement[i]) _keys[i] = event.type == Common::EVENT_KEYDOWN;
	if (event.type != Common::EVENT_KEYDOWN || event.kbdRepeat)
		return;
	if(shotgunUnsafe() && (key==Common::KEYCODE_TAB || key==Common::KEYCODE_1 || key==Common::KEYCODE_2 || key==Common::KEYCODE_3 || key==Common::KEYCODE_LEFT || key==Common::KEYCODE_RIGHT || key==Common::KEYCODE_k))return;
	if (key == Common::KEYCODE_ESCAPE){if(!openGameMenu()){_notice=_status;_noticeUntil=_system->getMillis()+4000;}draw();return;}
	if (key == Common::KEYCODE_F10) {
		_gamepad.context(kPadCinematic);
		memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false; _running = false;
		openMainMenuDialog(); syncSoundSettings(); lastUpdate = _system->getMillis(); draw(); return;
	}
	if (key == Common::KEYCODE_TAB) {
		_roomMode = !_roomMode;
		memset(_keys, 0, sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false;
	} else if (key == Common::KEYCODE_h)
		_showInfo = !_showInfo;
	else if (key == Common::KEYCODE_u) {
		_wide = !_wide; _cameraPan.reset();
		ConfMan.setBool("hd_probe_widescreen",_wide); ConfMan.flushToDisk();
		const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();
		initGraphics(kSceneWidth,screenHeight(_wide),&format);
	}
	else if (key == Common::KEYCODE_l) { _holdLightning = false; _lightningClock.trigger(); }
	else if (key == Common::KEYCODE_j) _holdLightning = !_holdLightning;
	else if (key == Common::KEYCODE_o)
		_occlusion = !_occlusion;
	else if (key == Common::KEYCODE_v)
		_showDepth = !_showDepth;
	else if (key == Common::KEYCODE_c)
		_showCollision = !_showCollision;
	else if (key == Common::KEYCODE_p)
		_showPlayer = !_showPlayer;
	else if (key == Common::KEYCODE_t)
		_showTextures = !_showTextures;
	else if (key == Common::KEYCODE_n) { _automaticMotion = false; changeMotion(1); }
	else if (key == Common::KEYCODE_m) {
		if(_roomMode){if(!openMap()){_notice=_inventoryNotice;_noticeUntil=_system->getMillis()+4000;}}
		else {_automaticMotion=false;changeMotion(-1);}
	}
	else if (key == Common::KEYCODE_k)
		_automaticCamera = !_automaticCamera;
	else if (key == Common::KEYCODE_g)
		_automaticMotion = !_automaticMotion;
	else if (_roomMode && key == Common::KEYCODE_i && _progress.health && _playerDamage.reaction<0 && !(_capture.active() && _capture.playerHeld)) {
		resetInventoryPulse(_inventoryPulse,_inventoryPulseData,inventoryHealthRow(_progress.health,_progress.maxHealth));
		_inventoryOpen = true; _inventorySelection = 0; _combineSource = -1; _inventoryMenu = _inventoryHeader = -1; _inventoryNotice.clear(); _sound->confirm(); memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false; _running = false;
	} else if (_roomMode && (key == Common::KEYCODE_F6 || key == Common::KEYCODE_F9)) openSaveMenu(kSaveMenuLoad);
	else if (_roomMode && key == Common::KEYCODE_F5) {
		if (_progress.health && _playerDamage.reaction<0 && currentTypewriter()>=0) useTypewriter();
		else { _notice="Save at a typewriter with an Ink Ribbon."; _noticeUntil=_system->getMillis()+5000; }
	}
	else if (key == Common::KEYCODE_RETURN && _roomMode) {
		interact(); lastUpdate = _system->getMillis();
	}
	else if (key == Common::KEYCODE_SPACE && !_roomMode)
		_paused = !_paused;
	else if (key == Common::KEYCODE_b)
		_animate = !_animate;
	else if (key == Common::KEYCODE_PERIOD) {
		_paused = true;
		_animate = true;
		_motionFrame = playbackFrame(_motions[_motionIndex], _motionFrame + 1);
		updatePose();
	}
	else if (key == Common::KEYCODE_r && !armorUnsafe() && !shotgunUnsafe() && !shotgunBusy()) {
		_knife=KnifeState(); _knifeInput=KnifeInput(); _handgunReload=false; _knifePose.clear();
		_playerPosition = _spawnPosition;
		_playerYaw = _spawnYaw;
		if (_customRoom) loadBackground(0);
		if (_customRoom) resetCustomEnemy();
		_cameraPan.reset();
	}
	else if (key == Common::KEYCODE_1 && !armorUnsafe() && !shotgunUnsafe() && !shotgunBusy()) {
		_automaticCamera = true; _automaticMotion = true;
		if (_customRoom) loadCustomRoom(); else loadRoom();
	}
	else if (key >= Common::KEYCODE_2 && key <= Common::KEYCODE_3) {
		_roomMode = false;
		openArchive(key - Common::KEYCODE_1);
	} else if (_roomMode && (key == Common::KEYCODE_LEFT || key == Common::KEYCODE_RIGHT)) {
		_automaticCamera = false;
		const uint next = (_cameraIndex + _cameras.size() + (key == Common::KEYCODE_LEFT ? -1 : 1)) % _cameras.size();
		if (!loadBackground(next))
			_roomStatus = _status;
	} else if (!_roomMode && key == Common::KEYCODE_DOWN && _selected + 1 < _archive.entries().size())
		++_selected;
	else if (!_roomMode && key == Common::KEYCODE_UP && _selected > 0)
		--_selected;
	else if (!_roomMode && key == Common::KEYCODE_RETURN && !_archive.entries().empty())
		verifyEntry(_selected);
	draw();
}
} }
