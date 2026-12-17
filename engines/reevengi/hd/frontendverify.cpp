/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "image/png.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyFrontEnd(){
	const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const auto previous=_progress;_frontEndTesting=true;
	const auto fail=[&](const Common::String &what){_status=what;warning("HD frontend failure: %s",what.c_str());return false;};
	const auto capture=[&](const char *name){draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
	for(uint character=0;character<2;++character){
		const char *names[2]={character ? "e106_04":"e106_00",character ? "e106_05":"e106_01"};
		for(const char *name:names){CinematicDefinition scene;CinematicState pose;if(!loadCinematicDefinition(ConfMan.getPath("path"),name,character,0,scene,_status) || !beginCinematic(scene,pose,_status))return fail(Common::String(name)+": "+_status);debug("HD startup preflight: %s: %u frames/%u actors/%u cuts",name,scene.timeline.frames,scene.actors.size(),scene.screens.size());
			Graphics::Surface image;image.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());Common::Array<uint> samples;samples.push_back(0);samples.push_back(scene.timeline.frames/2);samples.push_back(scene.timeline.frames-1);for(const auto &key:scene.timeline.tracks[scene.cutTrack].keys)samples.push_back(key.frame);
			for(uint frame:samples){SceneTimelineEvaluation eval;eval.frame=frame;eval.previous=float(frame)-1;eval.apply=true;if(!applyCinematicProperties(scene,eval,pose,_status) || !updateCinematicModels(scene,pose,_status) || !renderCinematic(scene,pose,image,false,nullptr,_status)){image.free();return fail(Common::String(name)+" frame: "+_status);}
				if(frame==scene.timeline.frames/2){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("startup-%s-middle.png",name))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return fail("Could not capture arrival scene");}}
			}image.free();}
	}
	if(!playCapcomIntro(true) || !playCapcomIntro(true,true) || !beginTitleScreen(true))return false;
	if(!_titleScreen || !_gameMenuOpen || _titleStage!=kTitleAnimation || !_mixer->isSoundHandleActive(_titleAudio))return fail("Startup animation or soundtrack missing");
	gameMenuKey(Common::KEYCODE_DOWN);if(_gameMenuSelection!=1 || _gameMenuConfirm)return fail("Menu accepted input before the startup animation finished");
	const auto frame=_titleMovie->getCurFrame();_focusPaused=true;for(uint i=0;i<20;++i)updateTitleScreen();_system->delayMillis(50);if(updateTitleScreen() || _titleMovie->getCurFrame()!=frame)return fail("Title advanced out of focus");_focusPaused=false;updateTitleScreen();
	// Exercise the real playback clock and natural end, not a rewind or a
	// direct phase assignment. No menu controls may appear over this movie.
	const uint32 movieStart=_system->getMillis();int lastFrame=-1;bool animationCaptured=false;
	while(_titleStage==kTitleAnimation && _system->getMillis()-movieStart<23000){
		updateTitleScreen();if(_titleMovie)lastFrame=_titleMovie->getCurFrame();
		if(lastFrame>=100 && !animationCaptured){if(!capture("startup-animation.png"))return false;animationCaptured=true;}
		_system->delayMillis(2);
	}
	if(_titleStage!=kTitleLogo || _titleMovie || lastFrame!=528 || !animationCaptured || _gameMenuConfirm || !capture("startup-large-title.png"))return fail("Complete animation did not hand off to the large title");
	_focusPaused=true;updateTitleScreen();const uint32 logoAge=_titleLogoElapsed;_system->delayMillis(70);updateTitleScreen();_focusPaused=false;updateTitleScreen();
	if(_titleLogoElapsed!=logoAge || _titleStage!=kTitleLogo)return fail("Large-title hold advanced during focus pause");
	const uint32 logoStart=_system->getMillis();
	while(_titleStage==kTitleLogo && _system->getMillis()-logoStart<3000){updateTitleScreen();_system->delayMillis(2);}
	if(_titleStage!=kTitleMenu || _titleLogoElapsed!=2000 || _gameMenuConfirm || !capture("startup-title-menu.png"))return fail("Large title did not hand off automatically to the menu");
	gameMenuKey(Common::KEYCODE_DOWN);if(_gameMenuSelection!=2)return fail("Title Load navigation failed");gameMenuKey(Common::KEYCODE_UP);gameMenuKey(Common::KEYCODE_RETURN);
	gameMenuKey(Common::KEYCODE_RIGHT);if(_newGameCharacter!=1)return fail("Jill selector failed");if(!capture("startup-character-jill.png"))return false;
	gameMenuKey(Common::KEYCODE_ESCAPE);if(!_titleScreen || _gameMenuConfirm || _progress.character!=previous.character)return fail("Character cancellation changed progress");
	closeGameMenu();if(_titleScreen || _titleMovie || _mixer->isSoundHandleActive(_titleAudio))return fail("Title soundtrack survived cleanup");
	if(!beginTitleScreen(true))return false;
	gameMenuKey(Common::KEYCODE_RETURN);if(_titleStage!=kTitleLogo || _gameMenuConfirm)return fail("Skipping animation bypassed the large title or confirmed New Game");
	gameMenuKey(Common::KEYCODE_DOWN);if(_gameMenuSelection!=1 || _gameMenuConfirm)return fail("Large title accepted menu navigation");
	gameMenuKey(Common::KEYCODE_ESCAPE);if(_titleStage!=kTitleMenu || _gameMenuConfirm)return fail("Skipping the title also activated a menu choice");
	gameMenuKey(Common::KEYCODE_RETURN);if(_gameMenuConfirm!=1)return fail("Menu did not accept a fresh confirmation after startup");
	gameMenuKey(Common::KEYCODE_ESCAPE);closeGameMenu();
	if((!ConfMan.getBool("hd_verify_frontend_fast") && !playNewGameMovie(true)) || !playNewGameMovie(true,true))return false;
	for(uint character=0;character<2;++character){
		ProgressState fresh;if(character)fresh.startJill();else fresh.startChris();
		if(!loadRoom(1,6,&fresh.position,fresh.camera,fresh.yaw,&fresh))return fail("Player assets: "+_status);_progress=fresh;
		if(!_audioStatus.empty())return fail("Character audio: "+_audioStatus);
		if(_playerCharacter!=character || !updatePose() || _handgunMotions.size()!=(character ? 84U:82U) || _knifeMotions.size()!=(character ? 83U:82U) || !loadShotgun(character))return fail("Original player/weapon banks did not bind: "+_status);
		if(!capture(character ? "startup-jill-hall.png":"startup-chris-hall.png"))return false;
		const auto feet=_playerPosition;const uint footsteps=_sound->stepsPlayed();_keys[0]=true;for(uint i=0;i<30;++i)updatePlayer(33);_keys[0]=false;updatePlayer(33);
		if((_playerPosition-feet).length()<1 || _sound->stepsPlayed()<=footsteps)return fail("Selected character could not walk with original synchronized footsteps");
		if(character){_knifeInput.ready=true;for(uint i=0;i<30;++i)updatePlayer(33);_knifeInput.attack=true;for(uint i=0;i<30 && _progress.handgunRounds()==15;++i)updatePlayer(33);_knifeInput.attack=false;_knifeInput.ready=false;for(uint i=0;i<30;++i)updatePlayer(33);if(_progress.handgunRounds()!=14)return fail("Jill handgun animation did not fire exactly one owned round");}
		const char *prefix="openre-hd-frontend-character-verify";auto *saves=_system->getSavefileManager();const auto cleanup=[&](){for(char generation:{'a','b'})saves->removeSavefile(Common::String(prefix)+Common::String::format("-%c.sav",generation));};cleanup();
		if(!saveProgress(prefix))return fail("Character disk save failed");const auto saved=_progress;_progress.startChris();if(!loadProgress(prefix)){cleanup();return fail("Character disk restore failed");}cleanup();if(_progress.character!=character || _playerCharacter!=character || _progress.handgunRounds()!=saved.handgunRounds())return fail("Character disk restore lost model or ammunition");
		const char *names[2]={character ? "e106_04":"e106_00",character ? "e106_05":"e106_01"};
		for(const char *name:names)if(!playCinematicScene(name,true,true))return fail(Common::String(name)+" playback: "+_status);
		Common::Array<byte> bytes;ProgressState decoded;if(!encodeProgress(_progress,bytes,_status) || !decodeProgress(bytes,decoded,_status) || decoded.character!=character || decoded.inventory.capacity!=fresh.inventory.capacity || decoded.health!=fresh.health)return fail("Character save identity/equipment failed");
	}
	// Exercise the actual New Game menu callback, not only its components.
	for(uint character=0;character<2;++character){
		if(!openGameMenu())return false;_gameMenuSelection=1;gameMenuKey(Common::KEYCODE_RETURN);
		if(_newGameCharacter!=character)gameMenuKey(Common::KEYCODE_RIGHT);
		gameMenuKey(Common::KEYCODE_y);
		if(_gameMenuOpen || _progress.character!=character || _playerCharacter!=character || _progress.saveCount || _stage!=1 || _room!=6 || _paused || _progress.handgunRounds()!=(character ? 15U:0U))return fail("New Game callback did not hand the selected character to entrance-hall gameplay: "+_status);
	}
	if(!loadRoom(previous.stage,previous.room,&previous.position,previous.camera,previous.yaw,&previous))return false;_progress=previous;
	debug("HD frontend: PASS: original Capcom fade/skip, complete529-frame animation -> large title for2seconds -> menu, focus pause and one-stage skips without accidental confirmation, character selection/cancellation, forest movie/skip/focus, both original player and weapon banks, entrance-hall scenes, character save identity");return true;
}
} }
