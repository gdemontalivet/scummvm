/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::updateRoomAmbience(uint32 elapsed){
	if(_searchedPickup>=0 || !elapsed || _customRoom || !_roomMode || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || _inventoryOpen || _boxOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || _doorTransition.active())return false;
	const uint tick=MIN<uint32>(elapsed,100);bool changed=false;
 _sound->updateCryptEnvironment(_cameraIndex,tick);
 _sound->updateOutdoorEnvironment(tick);
 _sound->updateForestEnvironment(tick,_playerPosition);
 for(const auto &pickup:_pickups)if(pickupGlintVariant(pickup,_progress)>=0){_pickupGlints.advance(tick);changed=true;break;}
	if(!_roomFlames.placements.empty()){
		_roomFlames.frame+=tick*.03f;changed=!_roomFlames.placements.empty();
	}
	if(roomHasThunder(_stage,_room) && yawnWeatherActive() && !yawnWeatherSuppressed()){
		// Source66a470 releases room-bank thunder after30/100 units.
		// Use flash age, rather than a separately clamped simulation timer.
		const byte cues=lightningThunderCues(_lightningClock,_thunderSerial,_thunderSoundMs);
		if(cues&1)_sound->thunderCue(0x30);
		if(cues&2)_sound->thunderCue(0x31);
	}
	if(!_progress.health)return changed;
	for(uint i=0;i<_enemies.actors.size() && i<8;++i){const auto &actor=_enemies.actors[i];const auto &model=_enemies.models[actor.model];
		if((!ordinaryZombieModel(model.name) && !crimsonZombieModel(model.name)) || !actor.health || actor.combatPhase || actor.frozen || actor.waking)continue;
		_enemyVocalMs[i]=_enemyVocalMs[i]>tick ? _enemyVocalMs[i]-tick : 0;
		// Source5e84f0 identifies Crimson profiles;4e0e20 adds0x80 to their requests.
		if(!_enemyVocalMs[i] && actor.controller<=3 && _sound->zombieCue(i,crimsonZombieModel(model.name) ? 0xac : 0x2c,(actor.position-_playerPosition).length()))
			_enemyVocalMs[i]=(10+_ambientRandom.nextByte()%10)*1000;
	}
	return changed;
}
} }
