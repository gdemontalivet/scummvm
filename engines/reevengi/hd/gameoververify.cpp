/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/savefile.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyGameOver(){
	const ProgressState saved=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
	const char *prefix="openre-hd-death-verify";
	const auto fail=[&](const char *text)->bool{_status=text;return false;};
	const auto capture=[&](const char *name)->bool{if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
	_progress.startChris();if(!loadRoom() || !saveProgress(prefix))return false;
	_progress.health=1;if(!applyZombieHandHit(_progress,_playerDamage,0,_campaignRandom) || _progress.health)return fail("Lethal contact fixture did not kill Chris");
	if(updateGameOver(100) || _gameOver.active)return fail("Death artwork interrupted the unfinished original death pose");
	for(uint i=0;i<100 && !_gameOver.active;++i){updatePlayer(100);updateGameOver(100);}
	if(!_gameOver.active || _gameOverArt.first!=30 || _gameOverArt.loop!=78 || _gameOverArt.titleStart!=50 || _gameOverArt.blood.size()!=84)return fail("Original death pose did not hand off to installed death artwork");
	const Math::Vector3d dead=_playerPosition;const CampaignRandom stopped=_campaignRandom;const float motionFrame=_motionFrame;_keys[0]=true;updatePlayer(100);updateEnemies(100);_keys[0]=false;
	if(_playerPosition!=dead || _motionFrame!=motionFrame || memcmp(stopped.words,_campaignRandom.words,sizeof(stopped.words)))return fail("Gameplay continued under the death overlay");
	_gameOver.milliseconds=1000;_focusPaused=true;updateGameOver(100);_focusPaused=false;
	if(_gameOver.milliseconds!=1000)return fail("Death animation advanced without focus");
	updateGameOver(100);if(_gameOver.milliseconds!=1100)return fail("Death animation clock did not resume after focus");
	_gameOver.milliseconds=1000;
	if(!openGameMenu())return false;updateGameOver(100);if(_gameOver.milliseconds!=1000)return fail("Game menu did not pause death animation");closeGameMenu();
	for(uint ms : {0U,1100U,1800U,3000U,12000U}){_gameOver.milliseconds=ms;if(!capture(Common::String::format("game-over-%u.png",ms).c_str()))return false;}
	uint32 last=_system->getMillis();Common::Event event;event.type=Common::EVENT_KEYDOWN;event.kbd.keycode=Common::KEYCODE_w;handleInputEvent(event,last);
	if(_keys[0])return fail("Death overlay accepted gameplay movement");
	event.kbd.keycode=Common::KEYCODE_RETURN;_gameOver.milliseconds=2000;handleInputEvent(event,last);
	if(_gameOver.milliseconds!=12000 || _gameMenuOpen)return fail("Enter did not finish the death animation before opening its menu");
	event.kbdRepeat=true;handleInputEvent(event,last);if(_gameMenuOpen)return fail("Repeated skip key also confirmed the game menu");event.kbdRepeat=false;handleInputEvent(event,last);
	if(!_gameMenuOpen || _gameMenuSelection!=2)return fail("Death completion did not offer Load Game");closeGameMenu();
	const auto pad=[&](bool down){Common::Event raw;raw.type=down ? Common::EVENT_CUSTOM_ENGINE_ACTION_START : Common::EVENT_CUSTOM_ENGINE_ACTION_END;raw.customType=kGamepadActionBase+kPadConfirm;_eventMan->pushEvent(raw);Common::Event translated;while(pollInputEvent(translated))handleInputEvent(translated,last);};
	_gameOver.milliseconds=2000;pad(true);pad(false);
	if(_gameOver.milliseconds!=12000 || _gameMenuOpen)return fail("Gamepad A did not skip the death animation");pad(true);pad(false);
	if(!_gameMenuOpen || _gameMenuSelection!=2)return fail("Gamepad A did not reach Load Game after death");closeGameMenu();
	if(!loadProgress(prefix) || _gameOver.active || !_progress.health || _playerDamage.reaction>=0)return fail("Living disk reload retained death presentation/control state");
	GameOverArt refused;const Common::Path game=ConfMan.getPath("path");Common::String error;
	if(loadGameOverArt(game.join("missing-death-assets"),refused,error) || !refused.title.pixels.empty())return fail("Missing death assets published partial artwork");
	// Also run the real trap and paired-capture terminal paths. Their focused
	// replays check the presentation handoff before loading a living checkpoint.
	if(!verifyArmorGameplay(false))return false;
	_progress.campaign.set(1,3);_progress.campaign.set(0,3);
	const Math::Vector3d arrival(-406.190002f,400.240112f,244.433f);
	if(!loadRoom(1,3,&arrival,0,0) || !verifyFrontCaptureGameplay())return false;
	for(char generation:{'a','b'})_system->getSavefileManager()->removeSavefile(Common::String::format("%s-%c.sav",prefix,generation));
	_progress=saved;if(!loadRoom(stage,room,&feet,cut,yaw,&saved))return false;_campaignRandom=random;
	debug("HD game over: PASS: original death lettering/84 animated blood textures/SDL timing, ordinary hit/trap/paired-capture handoffs, final pose, gameplay freeze, focus/menu pause, nonrepeated Enter skip then Load Game, living disk restoration and missing-asset conservation; effect geometry/death camera/audio remain incomplete");return true;
}
} }
