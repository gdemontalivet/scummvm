/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/opening.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/events.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "image/png.h"
#include "video/avi_decoder.h"
namespace Reevengi {
namespace HD {
void ProbeEngine::drawHealth(Graphics::Surface &screen, int x, int y) {
	const HealthCondition condition=healthCondition(_progress.health,_progress.maxHealth,_progress.poisonFlags);
	const uint32 color=condition==kHealthPoison ? screen.format.RGBToColor(190,100,225) : condition==kHealthFine ? screen.format.RGBToColor(100,220,145) :
		condition==kHealthCaution ? screen.format.RGBToColor(245,195,65) : screen.format.RGBToColor(240,75,65);
	const float s = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * s)); };
	screen.fillRect(Common::Rect(x-sc(6),y-sc(4),x+sc(224),y+sc(26)),screen.format.RGBToColor(12,14,17));
	const Graphics::Font *font = (screen.w >= 1200 && _hudFont.loaded()) ? (const Graphics::Font *)&_hudFont : FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
	font->drawString(&screen,Common::String::format("%s   %u / %u",healthConditionName(condition),_progress.health,_progress.maxHealth),x,y,sc(220),color);
	const int barW = sc(216), barTop = y + sc(16), barBottom = y + sc(22);
	screen.fillRect(Common::Rect(x,barTop,x+barW,barBottom),screen.format.RGBToColor(65,65,65));
	const uint width=_progress.maxHealth ? uint64(MIN(_progress.health,_progress.maxHealth))*barW/_progress.maxHealth : 0;
	if (width) screen.fillRect(Common::Rect(x,barTop,x+width,barBottom),color);
}
bool ProbeEngine::playOpeningMovie(bool verification, bool verifySkip) {
	if (!ConfMan.hasKey("hd_movie_cache")) { _status="Prepare the opening movie with scripts/prepare-opening.py"; return false; }
	Video::AVIDecoder movie;
	Common::SeekableReadStream *input=Common::FSNode(ConfMan.getPath("hd_movie_cache").join("first-zombie.avi")).createReadStream();
	if (!input || !movie.loadStream(input) || movie.getWidth()!=int(kWideWidth) || movie.getHeight()!=int(kWideHeight)) {
		_status="Opening movie cache is missing or invalid; run scripts/prepare-opening.py"; return false;
	}
	if (verification) movie.setVolume(0);
	_sound->transitionMusic(true); movie.start(); uint frames=0; bool skipped=false,ok=true;
	bool injectedPause=false,resumed=false,injectedSkip=false;
	uint32 pausedAt=0; uint pausedFrames=0;
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();
	while (!shouldQuit() && !skipped && (verification ? movie.getCurFrame()<int(movie.getFrameCount())-1 : !movie.endOfVideo())) {
		if (verification && frames && !injectedPause) {
			Common::Event event; event.type=Common::EVENT_FOCUS_LOST; _eventMan->pushEvent(event); injectedPause=true;
		}
		if (verification && _focusPaused && pausedAt && _system->getMillis()-pausedAt>=250 && !resumed) {
			if (frames!=pausedFrames) { ok=false; break; }
			Common::Event event; event.type=Common::EVENT_FOCUS_GAINED; _eventMan->pushEvent(event); resumed=true;
		}
		if (verification && verifySkip && resumed && frames>=4 && !injectedSkip) {
			Common::Event event;
			if (ConfMan.getBool("hd_verify_gamepad_only")) { event.type=Common::EVENT_CUSTOM_ENGINE_ACTION_START; event.customType=kGamepadActionBase+kPadConfirm; }
			else { event.type=Common::EVENT_KEYDOWN; event.kbd.keycode=Common::KEYCODE_RETURN; }
			_eventMan->pushEvent(event); injectedSkip=true;
		}
		Common::Event event;
		while (pollInputEvent(event,true)) {
			if (event.type==Common::EVENT_QUIT) quitGame();
			if (event.type==Common::EVENT_FOCUS_LOST && !_focusPaused) {
				_focusPaused=true; movie.pauseVideo(true); _sound->pause(true); pausedAt=_system->getMillis(); pausedFrames=frames;
			}
			if (event.type==Common::EVENT_FOCUS_GAINED && _focusPaused) { _focusPaused=false; movie.pauseVideo(false); _sound->pause(false); }
			if (event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused &&
			    (event.kbd.keycode==Common::KEYCODE_ESCAPE || event.kbd.keycode==Common::KEYCODE_RETURN || event.kbd.keycode==Common::KEYCODE_KP_ENTER)) skipped=true;
		}
		if (skipped || shouldQuit()) break;
		if (!_focusPaused && (verification || movie.needsUpdate())) {
			const Graphics::Surface *frame=movie.decodeNextFrame();
			if (frame) {
				Common::ScopedPtr<Graphics::Surface> rgba(frame->convertTo(format));
				if (!rgba) { ok=false; break; }
				_system->fillScreen(0);
				_system->copyRectToScreen(rgba->getPixels(),rgba->pitch,0,_wide ? 0 : kWidePanCenter,kWideWidth,kWideHeight); _system->updateScreen(); ++frames;
				if (verification && frames==240 && ConfMan.hasKey("hd_transition_capture")) {
					Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("opening-reveal.png")).createWriteStream());
					if (!out || !Image::writePNG(*out,*rgba)) ok=false;
				}
				rgba->free(); if (!ok) break;
			}
		} else _system->delayMillis(10);
	}
	if (verification && (!injectedPause || !resumed || (verifySkip ? !injectedSkip || !skipped : skipped || frames!=479))) ok=false;
	movie.close(); _sound->transitionMusic(false);
	memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _knife=KnifeState(); _running=false;
	if (!ok || (!frames && !skipped)) { _status="Opening movie decoding failed"; return false; }
	debug("HD opening movie: %u frames decoded, %s",frames,skipped ? "skipped" : "finished");
	return !shouldQuit();
}
bool ProbeEngine::beginOpeningEncounter(bool verification) {
	if (_stage!=1 || _room!=3 || _customRoom || _progress.campaign.get(1,3) || _cameraIndex!=8) return false;
	// Event 0x70 at 0x5fa4c0 selects EMS 7 after movie request 6
	// (mv_r103: installed 17_b), then repositions Chris using c452b0.
	EnemyScene scene; CampaignRandom random=_campaignRandom;
	if (!prepareEnemies(1,3,_enemySpawns,_progress,scene,random,7)) { warning("HD opening preparation: %s",_status.c_str()); return false; }
	if (scene.actors.size()!=1 || scene.actors[0].persistentId!=18) { _status="Opening pattern did not create the original global actor 18"; return false; }
	Math::Vector3d position(-1029.4f,400,129.6f); float ground;
	if (!floorHeight(_collisionMesh,position.x(),position.z(),position.y(),40,40,ground)) { _status="Opening handoff has no floor"; return false; }
	position.y()=ground;
	const uint cut=selectCamera(_cameraRegions,position,8);
	if (!loadBackground(cut)) return false;
	if (!playOpeningMovie(verification)) { const Common::String error=_status; loadBackground(8); _status=error; return false; }
	_enemies=scene; _campaignRandom=random; _progress.campaign.set(1,3);
	_playerPosition=position; _playerYaw=float(M_PI); _motionIndex=0; _motionFrame=0;
	_playerDamage=PlayerDamageState(); _knifePose.clear(); updatePose();
	_notice="I: equip Survival knife. Hold Ctrl, then Space to attack. H: help"; _noticeUntil=_system->getMillis()+10000;
	debug("HD opening: event 0x70, pattern 7, local 2 -> persistent 18, eating 28 -> rise 29; original Chris handoff");
	return true;
}
} // namespace HD
} // namespace Reevengi
