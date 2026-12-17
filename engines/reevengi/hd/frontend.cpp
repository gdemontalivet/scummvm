/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/texture.h"
#include "audio/decoders/wave.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/fs.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"

namespace Reevengi { namespace HD {
static bool cachedMovie(Video::AVIDecoder &movie,const Common::Path &path){auto *stream=Common::FSNode(path).createReadStream();return stream && movie.loadStream(stream);}

static bool loadLogo(const Common::Path &game,Graphics::Surface &logo,Common::String &error) {
	Common::File file;ArcIndex archive;
	if(!file.open(Common::FSNode(game.join("nativePC/arc/id/e_rom/logo/logo.arc"))) || !archive.load(file,error))return false;
	for(uint i=0;i<archive.entries().size();++i){const auto &entry=archive.entries()[i];
		if(entry.path!="id\\e_rom\\common\\tex\\common\\init\\logo_capcom_ID" || entry.type!=0x241f5deb)continue;
		Common::Array<byte> data;return archive.readEntry(file,i,data,error) && decodeTexture(data,logo,error);
	}
	error="Original Capcom logo is absent";return false;
}
bool ProbeEngine::loadCharacterArt(){
	if(!_characterArt[0].pixels.empty() && !_characterArt[1].pixels.empty())return true;
	Common::File file;ArcIndex archive;if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/id/e_rom/introduction/introduction.arc"))) || !archive.load(file,_status))return false;
	SceneTexture art[2];
	for(uint character=0;character<2;++character){
		const Common::String name=Common::String("id\\e_rom\\common\\tex\\common\\setup\\cs_")+(character ? "jill":"chris")+"01_ID_RAW";Common::Array<byte> data;
		for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==name && archive.entries()[i].type==0x241f5deb){if(!archive.readEntry(file,i,data,_status))return false;break;}
		if(data.size()!=4194324 || READ_BE_UINT32(data.data())!=MKTAG('T','E','X',0) || READ_LE_UINT32(data.data()+8)!=0x20010001 || READ_LE_UINT32(data.data()+12)!=0x12801 || READ_LE_UINT32(data.data()+16)!=20){_status="Original character portrait layout differs";return false;}
		art[character].width=art[character].height=1024;art[character].pixels.resize(1024*1024);
		for(uint i=0;i<1024*1024;++i){const byte *p=data.data()+20+i*4;art[character].pixels[i]=(uint(p[3])<<24)|(uint(p[0])<<16)|(uint(p[1])<<8)|p[2];}
	}
	_characterArt[0]=art[0];_characterArt[1]=art[1];return true;
}

bool ProbeEngine::playCapcomIntro(bool verification,bool verifySkip) {
	Graphics::Surface logo;if(!loadLogo(ConfMan.getPath("path"),logo,_status))return false;
	if(logo.w!=2048 || logo.h!=1024){logo.free();_status="Original Capcom logo dimensions differ";return false;}
	const auto format=Graphics::PixelFormat::createFormatRGBA32();Graphics::Surface image;image.create(kWideWidth,kWideHeight,format);
	uint32 last=_system->getMillis(),time=0;bool skip=false,injected=false;
	while(!shouldQuit() && !skip && time<3000){
		Common::Event event;
		if(verification && verifySkip && time>=200 && !injected){event.type=Common::EVENT_KEYDOWN;event.kbd.keycode=Common::KEYCODE_RETURN;_eventMan->pushEvent(event);injected=true;}
		while(pollInputEvent(event,true)){
			if(event.type==Common::EVENT_QUIT)quitGame();
			if(event.type==Common::EVENT_FOCUS_LOST){_focusPaused=true;_sound->pause(true);}
			if(event.type==Common::EVENT_FOCUS_GAINED){_focusPaused=false;_sound->pause(false);last=_system->getMillis();}
			if(!_focusPaused && event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && (event.kbd.keycode==Common::KEYCODE_ESCAPE || event.kbd.keycode==Common::KEYCODE_RETURN || event.kbd.keycode==Common::KEYCODE_KP_ENTER))skip=true;
		}
		const uint32 now=_system->getMillis();if(!_focusPaused)time+=verification ? 100 : now-last;last=now;
		image.fillRect(image.getRect(),0);
		const uint alpha=MIN<uint>(255,MIN<uint>(time*255/400,(3000-MIN<uint>(time,3000))*255/400));
		// Original542680 draws the top-left1280x720 canvas from the
		// padded2048x1024 texture. Keep the original logo colours and alpha.
		if (alpha) {
			for(uint y=0;y<kWideHeight;++y){
				const float sv = (y + 0.5f) * 720.0f / kWideHeight - 0.5f;
				const int y0 = CLIP<int>(int(floorf(sv)), 0, 719), y1 = MIN(y0 + 1, 719);
				const uint fy = uint(CLIP<int>(int((sv - floorf(sv)) * 256.0f), 0, 256));
				uint32 *dstRow = static_cast<uint32 *>(image.getBasePtr(0, y));
				for(uint x=0;x<kWideWidth;++x){
					const float su = (x + 0.5f) * 1280.0f / kWideWidth - 0.5f;
					const int x0 = CLIP<int>(int(floorf(su)), 0, 1279), x1 = MIN(x0 + 1, 1279);
					const uint fx = uint(CLIP<int>(int((su - floorf(su)) * 256.0f), 0, 256));
					byte a00,r00,g00,b00,a10,r10,g10,b10,a01,r01,g01,b01,a11,r11,g11,b11;
					logo.format.colorToARGB(READ_UINT32(logo.getBasePtr(x0,y0)),a00,r00,g00,b00);
					logo.format.colorToARGB(READ_UINT32(logo.getBasePtr(x1,y0)),a10,r10,g10,b10);
					logo.format.colorToARGB(READ_UINT32(logo.getBasePtr(x0,y1)),a01,r01,g01,b01);
					logo.format.colorToARGB(READ_UINT32(logo.getBasePtr(x1,y1)),a11,r11,g11,b11);
					const uint w00=(256-fx)*(256-fy), w10=fx*(256-fy), w01=(256-fx)*fy, w11=fx*fy;
					const uint a=(a00*w00+a10*w10+a01*w01+a11*w11+32768)>>16;
					if(!a)continue;
					const uint r=(r00*w00+r10*w10+r01*w01+r11*w11+32768)>>16;
					const uint g=(g00*w00+g10*w10+g01*w01+g11*w11+32768)>>16;
					const uint b=(b00*w00+b10*w10+b01*w01+b11*w11+32768)>>16;
					dstRow[x]=format.RGBToColor(r*a*alpha/65025,g*a*alpha/65025,b*a*alpha/65025);
				}
			}
		}
		_system->fillScreen(0);_system->copyRectToScreen(image.getPixels(),image.pitch,0,_wide ? 0:kWidePanCenter,kWideWidth,kWideHeight);_system->updateScreen();
		if(verification && time==1000 && ConfMan.hasKey("hd_transition_capture")){
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("startup-capcom.png")).createWriteStream());
			if(!out || !Image::writePNG(*out,image)){image.free();logo.free();return false;}
		}
		_system->delayMillis(verification ? 1:10);
	}
	image.free();logo.free();debug("HD startup Capcom: original logo %s",skip ? "skipped":"finished");return !shouldQuit();
}
void ProbeEngine::endTitleScreen(){
	_titleMovie.reset();_titleImage=SceneTexture();_mixer->stopHandle(_titleAudio);_titleScreen=false;_titlePaused=false;
	_titleStage=kTitleMenu;_titleLogoElapsed=_titleLastUpdate=0;
}
void ProbeEngine::advanceTitleStage(){
	if(!_titleScreen)return;
	if(_titleStage==kTitleAnimation){
		_titleMovie.reset();_titleImage=SceneTexture();_titleStage=kTitleLogo;
		_titleLogoElapsed=0;_titleLastUpdate=_system->getMillis();
		debug("HD startup: animation -> large title");
	}else if(_titleStage==kTitleLogo){
		_titleStage=kTitleMenu;_gameMenuSelection=1;
		debug("HD startup: large title -> menu");
	}
}
bool ProbeEngine::beginTitleScreen(bool verification){
	Common::ScopedPtr<Video::AVIDecoder> movie(new Video::AVIDecoder());
	if(!cachedMovie(*movie,ConfMan.getPath("hd_movie_cache").join("title.avi")) || movie->getWidth()!=int(kWideWidth) || movie->getHeight()!=int(kWideHeight) || movie->getFrameCount()!=529){_status="Original title movie cache is absent or invalid";return false;}
	auto *audioSource=Common::FSNode(ConfMan.getPath("hd_movie_cache").join("title-audio.wav")).createReadStream();
	Audio::SeekableAudioStream *audio=audioSource ? Audio::makeWAVStream(audioSource,DisposeAfterUse::YES):nullptr;
	if(!audio){_status="Original title soundtrack cache is absent or invalid";return false;}
	if(!openGameMenu()){delete audio;return false;}
	endTitleScreen();_titleMovie.reset(movie.release());_titleScreen=true;_gameMenuSelection=1;
	_titleStage=kTitleAnimation;_titleLastUpdate=_system->getMillis();
	_mixer->playStream(Audio::Mixer::kMusicSoundType,&_titleAudio,audio,-1,255);_titleMovie->start();
	if(verification)_frontEndTesting=true;
	updateTitleScreen();return true;
}
bool ProbeEngine::updateTitleScreen(){
	if(!_titleScreen)return false;
	const uint32 now=_system->getMillis();const bool focusChanged=_titlePaused!=_focusPaused;
	const uint32 elapsed=focusChanged ? 0:now-_titleLastUpdate;_titleLastUpdate=now;
	if(focusChanged){_titlePaused=_focusPaused;if(_titleMovie)_titleMovie->pauseVideo(_titlePaused);_mixer->pauseHandle(_titleAudio,_titlePaused);}
	if(_focusPaused)return false;
	if(_titleStage==kTitleMenu)return false;
	if(_titleStage==kTitleLogo){
		_titleLogoElapsed+=MIN<uint32>(elapsed,2000-_titleLogoElapsed);
		if(_titleLogoElapsed>=2000){advanceTitleStage();return true;}
		return false;
	}
	if(!_titleMovie)return false;
	if(_titleMovie->endOfVideo()){advanceTitleStage();return true;}
	if(!_titleMovie->needsUpdate())return false;
	const auto *frame=_titleMovie->decodeNextFrame();if(!frame)return false;
	_titleImage.width=kWideWidth;_titleImage.height=kWideHeight;_titleImage.pixels.resize(kWideWidth*kWideHeight);
	for(uint y=0;y<kWideHeight;++y){
		uint32 *dst = _titleImage.pixels.data() + y * kWideWidth;
		for(uint x=0;x<kWideWidth;++x){
			byte r,g,b;frame->format.colorToRGB(frame->getPixel(x,y),r,g,b);
			dst[x]=0xff000000U|(uint(r)<<16)|(uint(g)<<8)|b;
		}
	}
	return true;
}
bool ProbeEngine::playNewGameMovie(bool verification,bool verifySkip){
	Video::AVIDecoder movie;
	if(!cachedMovie(movie,ConfMan.getPath("hd_movie_cache").join("new-game.avi")) || movie.getWidth()!=int(kWideWidth) || movie.getHeight()!=int(kWideHeight) || movie.getFrameCount()!=5791){_status="Original new-game movie cache is absent or invalid";return false;}
	_sound->transitionMusic(true);movie.start();uint frames=0;bool skip=false,pauseInjected=false,resumed=false;uint32 pausedAt=0;int pausedFrame=-1;
	const auto format=Graphics::PixelFormat::createFormatRGBA32();
	while(!shouldQuit() && !skip && (verification ? movie.getCurFrame()<int(movie.getFrameCount())-1 : !movie.endOfVideo())){
		Common::Event event;
		if(verification && frames==4 && !pauseInjected){event.type=Common::EVENT_FOCUS_LOST;_eventMan->pushEvent(event);pauseInjected=true;}
		if(verification && _focusPaused && _system->getMillis()-pausedAt>=100){
			if(movie.getCurFrame()!=pausedFrame){_status="New-game movie advanced during focus pause";movie.close();return false;}
			event.type=Common::EVENT_FOCUS_GAINED;_eventMan->pushEvent(event);resumed=true;
		}
		if(verification && verifySkip && resumed && frames>=8){event.type=Common::EVENT_KEYDOWN;event.kbd.keycode=Common::KEYCODE_RETURN;_eventMan->pushEvent(event);}
		while(pollInputEvent(event,true)){
			if(event.type==Common::EVENT_QUIT)quitGame();
			if(event.type==Common::EVENT_FOCUS_LOST && !_focusPaused){_focusPaused=true;movie.pauseVideo(true);_sound->pause(true);pausedAt=_system->getMillis();pausedFrame=movie.getCurFrame();}
			if(event.type==Common::EVENT_FOCUS_GAINED && _focusPaused){_focusPaused=false;movie.pauseVideo(false);_sound->pause(false);}
			if(!_focusPaused && event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && (event.kbd.keycode==Common::KEYCODE_ESCAPE || event.kbd.keycode==Common::KEYCODE_RETURN || event.kbd.keycode==Common::KEYCODE_KP_ENTER))skip=true;
		}
		if(skip || shouldQuit())break;
		if(!_focusPaused && (verification || movie.needsUpdate())){
			const auto *frame=movie.decodeNextFrame();if(frame){
				Common::ScopedPtr<Graphics::Surface> rgba(frame->convertTo(format));if(!rgba){_status="Cannot convert opening movie frame";return false;}
				_system->fillScreen(0);_system->copyRectToScreen(rgba->getPixels(),rgba->pitch,0,_wide ? 0:kWidePanCenter,kWideWidth,kWideHeight);_system->updateScreen();++frames;
				if(verification && frames%1000==0)debug("HD startup forest verification: %u frames decoded",frames);
				if(verification && frames==2700 && ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("startup-forest.png")).createWriteStream());if(out)Image::writePNG(*out,*rgba);}
				rgba->free();
			}
		}else _system->delayMillis(5);
	}
	movie.close();_sound->transitionMusic(false);memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();
	if(verification && (!pauseInjected || !resumed || (verifySkip ? !skip : frames!=5791))){_status="New-game movie completion/skip/focus checks failed";return false;}
	debug("HD startup forest: %u frames, original synchronized PCM soundtrack, %s",frames,skip ? "skipped":"finished");return !shouldQuit();
}
bool ProbeEngine::startNewGame(bool verification){
	ProgressState fresh;if(_newGameCharacter)fresh.startJill(_gameMenuDifficulty);else fresh.startChris(_gameMenuDifficulty);
	// Preflight before replacing progress, including both original arrival
	// scenes. A missing movie/scene must leave the current run recoverable.
	Video::AVIDecoder movie;
	if(!cachedMovie(movie,ConfMan.getPath("hd_movie_cache").join("new-game.avi")) || movie.getWidth()!=int(kWideWidth) || movie.getHeight()!=int(kWideHeight) || movie.getFrameCount()!=5791){_status="New-game movie cache is missing or invalid";return false;}movie.close();
	if(!_frontEndTesting || verification){
		const char *names[2]={fresh.character ? "e106_04":"e106_00",fresh.character ? "e106_05":"e106_01"};
		for(const char *scene:names){
			CinematicDefinition definition;CinematicState state;
			if(!loadCinematicDefinition(ConfMan.getPath("path"),scene,fresh.character,0,definition,_status) || !beginCinematic(definition,state,_status))return false;
		}
	}
	const CampaignRandom before=_campaignRandom;_campaignRandom=CampaignRandom();
	if(!loadRoom(fresh.stage,fresh.room,&fresh.position,fresh.camera,fresh.yaw,&fresh)){_campaignRandom=before;return false;}
	_progress=fresh;_mapRoomContext=MapRoomContext();_mapData.visit(_progress.campaign,_stage,_room,_playerPosition.y(),&_mapRoomContext,true);_automaticCamera=_automaticMotion=_showPlayer=_animate=true;
	_gameMenuWasPaused=false;closeGameMenu();
	if(!_frontEndTesting || verification){
		if(!playNewGameMovie(verification,verification))return false;
		const char *first=fresh.character ? "e106_04":"e106_00",*second=fresh.character ? "e106_05":"e106_01";
		if(!playCinematicScene(first,verification,verification) || !playCinematicScene(second,verification,verification))return false;
	}
	_richardPlayed=true; // Main loop discards time spent in movies/scenes.
	return true;
}
} }
