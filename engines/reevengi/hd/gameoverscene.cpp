/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::updateGameOver(uint32 elapsed){
	if(_progress.health){const bool was=_gameOver.active;_gameOver=GameOverState();return was;}
	if(_focusPaused || _paused || _gameMenuOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || !_roomMode || !elapsed)return false;
	if(_gameOver.active){const uint32 before=_gameOver.milliseconds;_gameOver.milliseconds=MIN<uint32>(12000,before+MIN<uint32>(elapsed,100));return before!=_gameOver.milliseconds;}
	// Allow the original ordinary, paired-capture or trap death pose to finish.
	if(_motionIndex>=_motions.size() || !_motions[_motionIndex].frames || _motionFrame<_motions[_motionIndex].frames-1 || (_capture.active() && _capture.phase!=9))return false;
	if(_system->getMillis()<_gameOverRetryAfter)return false;
	if(_gameOverArt.title.pixels.empty() && !loadGameOverArt(ConfMan.getPath("path"),_gameOverArt,_status)){
		warning("HD death presentation: %s",_status.c_str());_gameOverRetryAfter=_system->getMillis()+5000;return false;
	}
	_gameOver.active=true;_gameOver.milliseconds=0;memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;
	_sound->pause(true);
	debug("HD death presentation: original dead.arc, %u animated blood textures, SDL effect starts %u/%u/title %u, duration %u frames",_gameOverArt.blood.size(),_gameOverArt.first,_gameOverArt.loop,_gameOverArt.titleStart,_gameOverArt.timeline.frames);
	return true;
}
} }
