/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/texture.h"
#include "common/config-manager.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/debug.h"
#include "engines/util.h"
#include "image/png.h"

namespace Reevengi { namespace HD {
bool ProbeEngine::openGameMenu(){
	if(_gameMenuOpen)return true;
	if(_doorTransition.active())return false;
	if(!loadGameFonts() || !loadCharacterArt())return false;
	if(_gameMenuAtlas.pixels.empty()){
		Common::File file;ArcIndex archive;Common::Array<byte> data;Graphics::Surface image;
		if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/id/e_rom/title/title_eng.arc"))) || !archive.load(file,_status))return false;
		for(uint i=0;i<archive.entries().size();++i){const auto &entry=archive.entries()[i];
			if(entry.path=="id\\e_rom\\common\\tex\\eng\\title\\title01_ID_HQ" && entry.type==0x241f5deb){if(!archive.readEntry(file,i,data,_status))return false;break;}}
		if(data.size()<20 || ((READ_LE_UINT32(data.data()+12)>>8)&255)!=43 || !decodeTexture(data,image,_status))return false;
		if(image.w!=2048 || image.h!=1024){image.free();_status="Original title artwork has different dimensions";return false;}
		SceneTexture atlas;atlas.width=image.w;atlas.height=image.h;atlas.pixels.resize(image.w*image.h);
		for(uint y=0;y<atlas.height;++y)for(uint x=0;x<atlas.width;++x){byte yy,cr,a,cb;image.format.colorToARGB(READ_UINT32(image.getBasePtr(x,y)),yy,cr,a,cb);
			const float r=cr/255.f-.482353003f,b=cb/255.f-.482353003f;
			atlas.pixels[y*atlas.width+x]=(uint32(a)<<24)|(uint32(byte(CLIP(yy+255*1.40199995f*r,0.f,255.f)))<<16)|(uint32(byte(CLIP(yy-255*(.344139992f*b+.714139997f*r),0.f,255.f)))<<8)|byte(CLIP(yy+255*1.771999952f*b,0.f,255.f));}
		image.free();_gameMenuAtlas=atlas;
	}
	_gameMenuWasPaused=_paused;_paused=true;_gameMenuOpen=true;_gameMenuSelection=0;_gameMenuConfirm=0;_gameMenuYes=false;_gameMenuNotice.clear();
	memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;
	if(_sound)_sound->pause(true);return true;
}
void ProbeEngine::closeGameMenu(){
	if(!_gameMenuOpen)return;
	endTitleScreen();_gameMenuOpen=false;_gameMenuConfirm=0;_gameMenuNotice.clear();_paused=_gameMenuWasPaused;
	memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;
	if(_sound)_sound->pause(_focusPaused || _gameOver.active);
}
void ProbeEngine::gameMenuKey(Common::KeyCode key){
	if(!_gameMenuOpen || _focusPaused)return;
	// A skip advances only the current startup stage. It must never also
	// confirm New Game when the menu becomes visible on that same key press.
	if(_titleScreen && _titleStage!=kTitleMenu){
		if(key==Common::KEYCODE_ESCAPE || key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER)advanceTitleStage();
		return;
	}
	if(_gameMenuConfirm){
		if(key==Common::KEYCODE_ESCAPE || key==Common::KEYCODE_n){_gameMenuConfirm=0;_gameMenuNotice.clear();return;}
		if(_gameMenuConfirm==1){
			if(key==Common::KEYCODE_UP || key==Common::KEYCODE_DOWN){_newGameField=(_newGameField+(key==Common::KEYCODE_UP ? 2:1))%3;return;}
			if(key==Common::KEYCODE_LEFT || key==Common::KEYCODE_RIGHT){if(_newGameField==0)_newGameCharacter^=1;else if(_newGameField==1)_gameMenuDifficulty=nextSupplyDifficulty(_gameMenuDifficulty,key==Common::KEYCODE_LEFT ? -1:1);else _gameMenuYes=!_gameMenuYes;return;}
			if((key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER) && _newGameField<2){++_newGameField;return;}
		}
		if(key==Common::KEYCODE_LEFT || key==Common::KEYCODE_RIGHT || key==Common::KEYCODE_UP || key==Common::KEYCODE_DOWN){_gameMenuYes=!_gameMenuYes;return;}
		if(key!=Common::KEYCODE_RETURN && key!=Common::KEYCODE_KP_ENTER && key!=Common::KEYCODE_y)return;
		if(key==Common::KEYCODE_y)_gameMenuYes=true;
		if(!_gameMenuYes){_gameMenuConfirm=0;return;}
		if(_gameMenuConfirm==2){quitGame();return;}
		if(!startNewGame(ConfMan.getBool("hd_verify_frontend_only"))){_paused=true;_gameMenuNotice="Could not start a new game: "+_status;return;}
		return;
	}
	if(key==Common::KEYCODE_ESCAPE){if(!_titleScreen)closeGameMenu();return;}
	if(key==Common::KEYCODE_UP || key==Common::KEYCODE_DOWN){if(_titleScreen){const uint choices[]={1,2,4};uint at=0;while(at<3 && choices[at]!=_gameMenuSelection)++at;_gameMenuSelection=choices[(at+(key==Common::KEYCODE_UP ? 2:1))%3];}else _gameMenuSelection=(_gameMenuSelection+(key==Common::KEYCODE_UP ? 4 : 1))%5;_gameMenuNotice.clear();return;}
	if(key!=Common::KEYCODE_RETURN && key!=Common::KEYCODE_KP_ENTER)return;
	if(_gameMenuSelection==0)closeGameMenu();
	else if(_gameMenuSelection==1 || _gameMenuSelection==4){_gameMenuConfirm=_gameMenuSelection==1 ? 1 : 2;_gameMenuYes=_titleScreen;_newGameCharacter=_progress.character;_newGameField=0;_gameMenuDifficulty=_progress.supplyDifficulty==kSupplyHard ? kSupplyEasy : _progress.supplyDifficulty;}
	else {openSaveMenu(_gameMenuSelection==2 ? kSaveMenuLoad : kSaveMenuWrite);
		if(_saveMenuMode==kSaveMenuNone)_gameMenuNotice=_gameMenuSelection==3 ? "Save at a typewriter with an Ink Ribbon." : "Loading is not available here.";}
}
void ProbeEngine::drawGameMenu(Graphics::Surface &screen){
	if(!_gameMenuOpen || _gameMenuAtlas.pixels.empty())return;
	const float uiScale = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
	const auto sprite=[&](const Common::Rect &source,const Common::Rect &target){
		if(source.isEmpty() || target.isEmpty())return;
		const float du = float(source.width()) / MAX(1, int(target.width()));
		const float dv = float(source.height()) / MAX(1, int(target.height()));
		for(int y=MAX<int>(0,target.top);y<MIN<int>(screen.h,target.bottom);++y){
			const float v = source.top + (y - target.top + 0.5f) * dv - 0.5f;
			const int y0 = CLIP<int>(int(floorf(v)), source.top, source.bottom - 1), y1 = MIN<int>(y0 + 1, source.bottom - 1);
			const uint fy = uint(CLIP<int>(int((v - floorf(v)) * 256.0f), 0, 256));
			uint32 *dstRow = static_cast<uint32 *>(screen.getBasePtr(0, y));
			for(int x=MAX<int>(0,target.left);x<MIN<int>(screen.w,target.right);++x){
				const float u = source.left + (x - target.left + 0.5f) * du - 0.5f;
				const int x0 = CLIP<int>(int(floorf(u)), source.left, source.right - 1), x1 = MIN<int>(x0 + 1, source.right - 1);
				const uint fx = uint(CLIP<int>(int((u - floorf(u)) * 256.0f), 0, 256));
				const uint w00=(256-fx)*(256-fy), w10=fx*(256-fy), w01=(256-fx)*fy, w11=fx*fy;
				const uint32 p00=_gameMenuAtlas.pixels[y0*_gameMenuAtlas.width+x0], p10=_gameMenuAtlas.pixels[y0*_gameMenuAtlas.width+x1];
				const uint32 p01=_gameMenuAtlas.pixels[y1*_gameMenuAtlas.width+x0], p11=_gameMenuAtlas.pixels[y1*_gameMenuAtlas.width+x1];
				const uint a=(((p00>>24)&255)*w00+((p10>>24)&255)*w10+((p01>>24)&255)*w01+((p11>>24)&255)*w11+32768)>>16;
				if(!a)continue;
				const uint pr=(((p00>>16)&255)*w00+((p10>>16)&255)*w10+((p01>>16)&255)*w01+((p11>>16)&255)*w11+32768)>>16;
				const uint pg=(((p00>>8)&255)*w00+((p10>>8)&255)*w10+((p01>>8)&255)*w01+((p11>>8)&255)*w11+32768)>>16;
				const uint pb=((p00&255)*w00+(p10&255)*w10+(p01&255)*w01+(p11&255)*w11+32768)>>16;
				byte r,g,b;screen.format.colorToRGB(dstRow[x],r,g,b);
				dstRow[x]=screen.format.RGBToColor((pr*a+r*(255-a))/255,(pg*a+g*(255-a))/255,(pb*a+b*(255-a))/255);
			}
		}
	};
	screen.fillRect(screen.getRect(),screen.format.RGBToColor(0,0,0));
	if(_titleScreen && _titleStage!=kTitleMenu){
		if(_titleStage==kTitleAnimation && !_titleImage.pixels.empty()){
			const int w = MIN<int>(screen.w, _titleImage.width), h = MIN<int>(screen.h, _titleImage.height);
			const int top = (screen.h - h) / 2, left = (screen.w - w) / 2;
			for(int y=0;y<h;++y){
				uint32 *dstRow = static_cast<uint32 *>(screen.getBasePtr(left, y + top));
				const uint32 *srcRow = _titleImage.pixels.data() + y * _titleImage.width;
				for(int x=0;x<w;++x){const uint32 p=srcRow[x];dstRow[x]=screen.format.RGBToColor((p>>16)&255,(p>>8)&255,p&255);}
			}
		}else if(_titleStage==kTitleLogo){
			const int w=sc(720),h=sc(140),left=(screen.w-w)/2,top=(screen.h-h)/2;
			sprite(Common::Rect(225,780,1090,948),Common::Rect(left,top,left+w,top+h));
		}
		return;
	}
	sprite(Common::Rect(0,0,1280,720),screen.getRect());
	if(_saveMenuMode!=kSaveMenuNone)return; // The slot screen draws its own controls.
	const int shift=(screen.h-sc(450))/2;const uint32 text=screen.format.RGBToColor(185,180,166),selected=screen.format.RGBToColor(245,225,185),shadow=screen.format.RGBToColor(0,0,0);
	if(_gameMenuConfirm!=1)sprite(Common::Rect(225,780,1090,948),Common::Rect(sc(185),sc(24)+shift,sc(615),sc(108)+shift));
	const Graphics::Font &font=_subtitleFont;
	const auto line=[&](const Common::String &label,int y,uint32 color){font.drawString(&screen,label,sc(122),y+sc(2),sc(560),shadow,Graphics::kTextAlignCenter);font.drawString(&screen,label,sc(120),y,sc(560),color,Graphics::kTextAlignCenter);};
	if(_gameMenuConfirm){
		if(_gameMenuConfirm==1){
			const int pSize = sc(330);
			const auto portrait=[&](uint character,int leftBase){const auto &art=_characterArt[character];
				const int left = sc(leftBase), topY = sc(45) + shift;
				const uint dim = character==_newGameCharacter ? 255 : 100;
				for(int y=0;y<pSize;++y){
					if(topY+y<0 || topY+y>=screen.h)continue;
					const float sv = (y + 0.5f) * 1024.0f / pSize - 0.5f;
					const int y0 = CLIP<int>(int(floorf(sv)), 0, 1023), y1 = MIN(y0 + 1, 1023);
					const uint fy = uint(CLIP<int>(int((sv - floorf(sv)) * 256.0f), 0, 256));
					uint32 *dstRow = static_cast<uint32 *>(screen.getBasePtr(0, topY + y));
					for(int x=0;x<pSize;++x){
						if(left+x<0 || left+x>=screen.w)continue;
						const float su = (x + 0.5f) * 1024.0f / pSize - 0.5f;
						const int x0 = CLIP<int>(int(floorf(su)), 0, 1023), x1 = MIN(x0 + 1, 1023);
						const uint fx = uint(CLIP<int>(int((su - floorf(su)) * 256.0f), 0, 256));
						const uint w00=(256-fx)*(256-fy), w10=fx*(256-fy), w01=(256-fx)*fy, w11=fx*fy;
						const uint32 p00=art.pixels[y0*1024+x0], p10=art.pixels[y0*1024+x1], p01=art.pixels[y1*1024+x0], p11=art.pixels[y1*1024+x1];
						const uint r=(((p00>>16)&255)*w00+((p10>>16)&255)*w10+((p01>>16)&255)*w01+((p11>>16)&255)*w11+32768)>>16;
						const uint g=(((p00>>8)&255)*w00+((p10>>8)&255)*w10+((p01>>8)&255)*w01+((p11>>8)&255)*w11+32768)>>16;
						const uint b=((p00&255)*w00+(p10&255)*w10+(p01&255)*w01+(p11&255)*w11+32768)>>16;
						dstRow[left+x]=screen.format.RGBToColor(r*dim/255,g*dim/255,b*dim/255);
					}
				}
				font.drawString(&screen,character ? "Jill Valentine":"Chris Redfield",left,sc(292)+shift,pSize,character==_newGameCharacter ? selected:text,Graphics::kTextAlignCenter);
				if(_newGameField==0 && character==_newGameCharacter)screen.frameRect(Common::Rect(left,sc(48)+shift,left+pSize,sc(320)+shift),selected);
			};
			line("Select character",sc(8)+shift,selected);portrait(0,55);portrait(1,415);
			if(_newGameCharacter)_dialogFont.drawString(&screen,"Jill's story route is still in development.",sc(100),sc(323)+shift,sc(600),text,Graphics::kTextAlignCenter);
			line(Common::String::format("%s<  Difficulty: %s  >",_newGameField==1 ? "> ":"",supplyDifficultyName(_gameMenuDifficulty)),sc(352)+shift,selected);
			line(_newGameField==2 ? (_gameMenuYes ? "> Start                 Cancel":"Start                 > Cancel") : "Start                 Cancel",sc(386)+shift,selected);
		}else{line("Quit the game?",sc(176)+shift,selected);line("Unsaved progress will be lost.",sc(216)+shift,text);line(_gameMenuYes ? "> Yes                 No":"Yes                 > No",sc(310)+shift,selected);}
	}else{const char *labels[]={"Resume","New Game","Load Game","Save Game","Quit"};for(uint i=0;i<5;++i){if(_titleScreen && (i==0 || i==3))continue;const int y=sc(142)+shift+int(_titleScreen ? (i==4 ? 2:i-1):i)*sc(40);
		if(i==_gameMenuSelection)screen.frameRect(Common::Rect(sc(260),y-sc(5),sc(540),y+sc(31)),screen.format.RGBToColor(122,105,76));line(labels[i],y,i==_gameMenuSelection ? selected : text);}}
	if(!_gameMenuNotice.empty())_dialogFont.drawString(&screen,_gameMenuNotice,sc(45),screen.h-sc(66),sc(710),selected,Graphics::kTextAlignCenter);
	const char *controls=_gameMenuConfirm==1 ? (_gamepad.used() ? "Left/Right: change   Up/Down: select   A: confirm   B: back" : "Left/Right: change   Up/Down: select   Enter: confirm   Esc: back") : _gamepad.used() ? "Stick / D-pad: select    A: confirm    B / Start: back" : "Up / Down: select    Enter: confirm    Esc: back";
	_dialogFont.drawString(&screen,controls,sc(70),screen.h-sc(32),sc(660),text,Graphics::kTextAlignCenter);
}

bool ProbeEngine::verifyGameMenu(){
	_frontEndTesting=true;
	const ProgressState previous=_progress;const CampaignRandom random=_campaignRandom;const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;const Common::String family=_saveFamily,legacy=_legacySavePrefix;
	_saveFamily="openre-hd-menu-verify";_legacySavePrefix="openre-hd-menu-legacy-verify";
	const auto cleanup=[&](){for(uint slot=1;slot<=8;++slot)for(char generation:{'a','b'})_system->getSavefileManager()->removeSavefile(Common::String::format("%s-%u-%c.sav",_saveFamily.c_str(),slot,generation));for(char generation:{'a','b'})_system->getSavefileManager()->removeSavefile(_legacySavePrefix+Common::String::format("-%c.sav",generation));};cleanup();
	const auto fail=[&](const char *message)->bool{_status=message;warning("HD game menu failure: %s",message);return false;};
	const auto capture=[&](const char *name)->bool{if(!ConfMan.hasKey("hd_transition_capture"))return true;draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());const bool ok=out && Image::writePNG(*out,image);image.free();return ok;};
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,screenHeight(_wide),&format);
	_progress.startChris();if(!loadRoom() || !openGameMenu() || !_paused || !capture("game-main-menu.png"))return fail("Cannot open original-artwork game menu");
	const Math::Vector3d before=_playerPosition;const CampaignRandom beforeRandom=_campaignRandom;_keys[0]=true;updatePlayer(100);updateEnemies(100);_keys[0]=false;
	if(_playerPosition!=before || memcmp(&beforeRandom,&_campaignRandom,sizeof(beforeRandom)))return fail("Game menu did not freeze movement/combat/randomness");
	gameMenuKey(Common::KEYCODE_ESCAPE);if(_gameMenuOpen || _paused)return fail("Escape did not resume the paused game");
	if(!openGameMenu())return false;gameMenuKey(Common::KEYCODE_UP);if(_gameMenuSelection!=4)return fail("Menu upward wrap failed");gameMenuKey(Common::KEYCODE_RETURN);gameMenuKey(Common::KEYCODE_ESCAPE);
	if(!_gameMenuOpen || _gameMenuConfirm)return fail("Quit cancellation did not return to the menu");
	const auto key=[&](Common::KeyCode code){Common::Event event;event.type=Common::EVENT_KEYDOWN;event.kbd.keycode=code;uint32 last=_system->getMillis();handleInputEvent(event,last);};
	_gameMenuSelection=3;gameMenuKey(Common::KEYCODE_RETURN);
	if(_saveMenuMode!=kSaveMenuNone || _gameMenuNotice.empty() || _progress.saveCount)return fail("Escape Save bypassed the typewriter/ribbon requirement");
	closeGameMenu();key(Common::KEYCODE_F5);
	if(_saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || _progress.saveCount)return fail("F5 saved away from a typewriter");
	_progress.inventory.add(68,3);key(Common::KEYCODE_F5);
	if(_saveMenuMode!=kSaveMenuNone || _progress.inventory.count(68)!=3)return fail("Held ribbons allowed saving away from a typewriter");
	// Explicit supported typewriter fixture; acquisition/travel is covered by
	// the existing dining-route replay, not claimed by this menu regression.
	Math::Vector3d writer(528,0,250);if(!loadRoom(1,5,&writer,0,0) || currentTypewriter()!=18)return fail("Cannot prepare dining typewriter fixture");
	const Inventory ribbons=_progress.inventory;
	for(uint i=0;i<_progress.inventory.capacity;++i)if(_progress.inventory.slots[i].item==68)_progress.inventory.remove(i,_progress.inventory.slots[i].quantity);
	if(!openGameMenu())return false;_gameMenuSelection=3;gameMenuKey(Common::KEYCODE_RETURN);
	if(_saveMenuMode!=kSaveMenuNone || _progress.saveCount)return fail("Menu saved without an Ink Ribbon at the typewriter");
	closeGameMenu();key(Common::KEYCODE_F5);if(_pendingTypewriter || _dialogPages.empty())return fail("F5 did not explain the missing ribbon");closeDialog(false);_progress.inventory=ribbons;
	if(!openGameMenu())return false;_gameMenuSelection=3;gameMenuKey(Common::KEYCODE_RETURN);
	if(_saveMenuMode!=kSaveMenuWrite || !capture("game-menu-save-slots.png"))return fail("Typewriter menu did not open the shared slot screen");
	// A serialization failure must retain the ribbon and the previous state.
	_progress.health=1401;saveMenuKey(Common::KEYCODE_RETURN);
	if(_saveMenuMode!=kSaveMenuWrite || _saveMenuNotice.empty() || _progress.inventory.count(68)!=3 || _progress.saveCount)return fail("Failed write consumed a ribbon or closed the slot screen");
	_progress.health=1400;saveMenuKey(Common::KEYCODE_KP_ENTER);
	if(_gameMenuOpen || _saveMenuMode!=kSaveMenuNone || _progress.saveCount!=1 || _progress.inventory.count(68)!=2)return fail("Menu save did not commit exactly one ribbon and resume");
	_progress.health=777;key(Common::KEYCODE_F5);while(!_dialogPages.empty())closeDialog(true);saveMenuKey(Common::KEYCODE_RETURN);closeDialog(false);
	if(_saveMenuMode!=kSaveMenuWrite || _progress.saveCount!=1 || _progress.inventory.count(68)!=2)return fail("Cancelling F5 overwrite changed saved progress");saveMenuKey(Common::KEYCODE_ESCAPE);
	key(Common::KEYCODE_F9);key(Common::KEYCODE_RETURN);
	if(!_pendingSlotAction || _dialogPages.empty() || dialogRevealing())return fail("Load confirmation is hidden behind animated text");
	key(Common::KEYCODE_n);if(!_dialogPages.empty() || _pendingSlotAction || _progress.health!=777 || _saveMenuMode!=kSaveMenuLoad)return fail("No did not cancel load without changing live progress");
	key(Common::KEYCODE_RETURN);
	Common::Event repeated;repeated.type=Common::EVENT_KEYDOWN;repeated.kbd.keycode=Common::KEYCODE_RETURN;repeated.kbdRepeat=true;uint32 last=_system->getMillis();handleInputEvent(repeated,last);
	if(!_pendingSlotAction || _progress.health!=777)return fail("Repeated confirm loaded a slot without a fresh press");
	const Common::Path game=ConfMan.getPath("path");ConfMan.setPath("path",game.join("missing-menu-load"));key(Common::KEYCODE_RETURN);ConfMan.setPath("path",game);
	if(_saveMenuMode!=kSaveMenuLoad || _progress.health!=777 || _progress.inventory.count(68)!=2 || _saveMenuNotice.empty())return fail("Failed load replaced live progress or closed the slot screen");
	key(Common::KEYCODE_RETURN);key(Common::KEYCODE_RETURN);
	if(_saveMenuMode!=kSaveMenuNone || _progress.health!=1400 || _progress.saveCount!=1 || _progress.inventory.count(68)!=2 || _room!=5 || (_playerPosition-writer).length()>.01f)return fail("F9 did not restore the exact slot written from the Escape menu");
	// Older F5 quicksaves remain available as a read-only ninth load entry.
	if(!saveProgress(_legacySavePrefix.c_str()))return false;_progress.health=888;key(Common::KEYCODE_F6);saveMenuKey(Common::KEYCODE_UP);saveMenuKey(Common::KEYCODE_RETURN);closeDialog(true);
	if(_saveMenuMode!=kSaveMenuNone || _progress.health!=1400 || _saveSelection!=8)return fail("Previous quicksave was lost or F6 used a different load namespace");
	// A prior unrestricted quicksave may be inside the crypt. Load it through
	// the real UI, preserving the book, opened entrance, health and source view.
	_progress.campaign.set(1,49);_progress.campaign.set(3,106);_progress.inventory.add(22);_progress.health=731;
	Math::Vector3d cryptFeet(320,0,-4035);if(!loadRoom(1,0x0b,&cryptFeet,12,float(M_PI)) || !saveProgress(_legacySavePrefix.c_str()))return false;
	key(Common::KEYCODE_F5);if(_saveMenuMode!=kSaveMenuNone || !_dialogPages.empty())return fail("Crypt still allows gameplay saving without a typewriter");
	_progress.health=400;key(Common::KEYCODE_F9);saveMenuKey(Common::KEYCODE_UP);saveMenuKey(Common::KEYCODE_RETURN);closeDialog(true);
	if(_saveMenuMode!=kSaveMenuNone || _stage!=1 || _room!=0x0b || _cameraIndex!=12 || _progress.health!=731 || !_progress.inventory.count(22) || !_graveyard.tomb.opened || (_playerPosition-cryptFeet).length()>.01f)return fail("UI load of a crypt quicksave lost room, camera, Book or health");
	if(!capture("crypt-altar-save-restored.png"))return false;
	uint prelit=0;for(const auto &object:_roomGeometry.objects)for(const auto &material:object.materials)prelit+=material.bakedVertexLight;
	uint readable=0;for(uint y=240;y<1200;++y)for(uint x=960;x<1824;++x){byte r,g,b;_background.format.colorToRGB(READ_UINT32(_background.getBasePtr(x,y)),r,g,b);readable+=r>=20 && g>=10;}
	if(prelit<5 || readable<100000)return fail("Crypt original baked-light materials or readable altar walls are missing");
	debug("HD crypt prelit: %u authored material bindings; %u readable altar-wall samples",prelit,readable);
	Math::Vector3d hall=previous.position;ProgressState fresh;fresh.startChris();hall=fresh.position;
	if(!loadRoom(1,6,&hall,0,fresh.yaw))return false;

	_progress.health=777;if(!openGameMenu())return false;_gameMenuSelection=1;gameMenuKey(Common::KEYCODE_RETURN);if(!capture("game-menu-new-game-confirm.png"))return false;gameMenuKey(Common::KEYCODE_ESCAPE);
	if(_progress.health!=777 || _gameMenuConfirm)return fail("New Game cancellation reset live progress");gameMenuKey(Common::KEYCODE_RETURN);
	ConfMan.setPath("path",game.join("missing-menu-new-game"));gameMenuKey(Common::KEYCODE_y);ConfMan.setPath("path",game);
	if(!_gameMenuOpen || _progress.health!=777 || _stage!=1 || _room!=6)return fail("Failed New Game replaced current progress");gameMenuKey(Common::KEYCODE_y);
	if(_gameMenuOpen || _paused || _progress.health!=1400 || _progress.saveCount || _progress.openingZombie.present || _progress.inventory.count(2)!=1 || _progress.inventory.count(68) || _stage!=1 || _room!=6)return fail("Confirmed New Game did not reset the native Chris campaign");
	if(!openGameMenu())return false;_gameMenuSelection=2;key(Common::KEYCODE_RETURN);key(Common::KEYCODE_RETURN);
	if(!_gameMenuOpen || !_pendingSlotAction || dialogRevealing() || _progress.saveCount)return fail("Pause-menu load confirmation did not appear immediately");
	if(!capture("game-menu-load-confirm.png"))return false;
	key(Common::KEYCODE_ESCAPE);if(!_dialogPages.empty() || _saveMenuMode!=kSaveMenuLoad || _progress.saveCount)return fail("Escape did not cancel the pause-menu load");
	key(Common::KEYCODE_KP_ENTER);key(Common::KEYCODE_KP_ENTER);
	if(_gameMenuOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || _progress.saveCount!=1)return fail("One keypad confirmation did not load and resume from the pause menu");
	// Exercise translated controller input through the same menu and prompt.
	_progress.health=333;if(!openGameMenu())return false;_gameMenuSelection=2;
	const auto tap=[&](GamepadAction action){for(auto type:{Common::EVENT_CUSTOM_ENGINE_ACTION_START,Common::EVENT_CUSTOM_ENGINE_ACTION_END}){Common::Event event;event.type=type;event.customType=kGamepadActionBase+action;_eventMan->pushEvent(event);Common::Event translated;while(pollInputEvent(translated))handleInputEvent(translated,last);}};
	tap(kPadConfirm);tap(kPadConfirm);if(!_pendingSlotAction || dialogRevealing() || _progress.health!=333)return fail("Controller load confirmation did not appear immediately");
	tap(kPadConfirm);if(_gameMenuOpen || _saveMenuMode!=kSaveMenuNone || !_dialogPages.empty() || _progress.health!=1400)return fail("One controller confirmation did not load and resume");
	if(!showMessage("Inspection still reveals letter by letter.") || !dialogRevealing())return fail("Slot confirmation disabled inspection text animation");closeDialog(false);
	cleanup();_saveFamily=family;_legacySavePrefix=legacy;_progress=previous;if(!loadRoom(stage,room,&feet,cut,yaw,&previous))return false;_campaignRandom=random;
	debug("HD game menu: PASS: immediate slot confirmations, one-press keyboard/keypad/controller load, No/Escape cancellation, repeated-key rejection and inspection animation retained; original title artwork/font, Escape/resume, input/combat pause, selection wrap, quit/new-game cancellation, typewriter-only/ribbon-only saves from Escape and F5, transactional failed-write/failed-load and overwrite cancellation, shared F6/F9 slot loads, retained legacy quicksave, failed-new-game conservation, confirmed fresh Chris and retained older save");return true;
}
} }
