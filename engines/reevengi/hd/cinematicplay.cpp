/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/timing.h"
#include "engines/reevengi/hd/subtitle.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/events.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "engines/util.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "image/png.h"

namespace Reevengi {
namespace HD {
static bool drawSubtitle(const SubtitleProgram &program,const SubtitleCaption &caption,Graphics::Surface &image,Common::U32String &text,const Graphics::Font *font) {
	text=caption.visible ? subtitleText(program,caption.text) : Common::U32String(); text.trim();
	if (text.empty()) return true;
	const int marginX = image.w * 40 / 800, wrapWidth = image.w - marginX * 2;
	Common::Array<Common::U32String> lines; font->wordWrapText(text,wrapWidth,lines);
	if (lines.size()>4) return false;
	const int padY = MAX(4, image.h * 4 / 600);
	const int lineHeight=font->getFontHeight()+padY,top=(image.h*568/600)-int(lines.size())*lineHeight;
	const int shadow = image.w >= 1200 ? 2 : 1;
	for (uint i=0;i<lines.size();++i) {
		const int y=top+i*lineHeight;
		for (int dy=-shadow;dy<=shadow;++dy) for (int dx=-shadow;dx<=shadow;++dx) if (dx || dy)
			font->drawString(&image,lines[i],marginX+dx,y+dy,wrapWidth,image.format.RGBToColor(0,0,0),Graphics::kTextAlignCenter);
		font->drawString(&image,lines[i],marginX,y,wrapWidth,image.format.RGBToColor(255,255,255),Graphics::kTextAlignCenter);
	}
	return true;
}
bool ProbeEngine::playCinematicScene(const Common::String &name,bool verification,bool verifySkip,CinematicChoice *choice) {
	if (!loadGameFonts()) return false;
	CinematicDefinition definition; CinematicState state;
	Common::ScopedPtr<Video::AVIDecoder> hallMovie;
	if (!loadCinematicDefinition(ConfMan.getPath("path"),name,_progress.character,0,definition,_status) || !beginCinematic(definition,state,_status)) return false;
	Common::Array<SubtitleProgram> subtitles; subtitles.resize(definition.messages.size());
	uint choicePrograms=0;
	for (const EventMessageCue &cue:definition.cues) {
		const GameMessage *text=findMessageById(definition.messages,cue.message);
		if (!text || cue.message<0 || uint(cue.message)>=subtitles.size() || !compileSubtitle(text->text,subtitles[cue.message],_status,choice!=nullptr)) return false;
		if (subtitles[cue.message].choice) ++choicePrograms;
	}
	if (choice && (!choice->frame || choice->frame>=definition.timeline.frames || choicePrograms!=1)) { _status="Invalid cinematic choice frame or question"; return false; }
	if (choice) {
		SubtitleProgram fallback;
		if (!compileSubtitle(choice->fallback,fallback,_status,true) || !fallback.choice) return false;
		subtitles.push_back(fallback); choice->answered=false;
	}
	for(const auto &screen:definition.screens)if(screen.params.movie){
		if(screen.stage!=1 || screen.room!=6 || screen.cut!=17){_status="Unsupported animated cinematic screen";return false;}
		hallMovie.reset(new Video::AVIDecoder());
		auto *stream=Common::FSNode(ConfMan.getPath("hd_movie_cache").join("r10617.avi")).createReadStream();
		if(!stream || !hallMovie->loadStream(stream) || hallMovie->getWidth()!=int(kSceneWidth) || hallMovie->getHeight()!=int(kSceneHeight)){_status="Animated entrance-hall movie cache is absent";return false;}
	}
	SubtitleCaption caption; caption.visible=false; uint subtitle=~0U,subtitleFrames=0,subtitleImages=0;
	Common::U32String lastSubtitle,pausedSubtitle;
	SubtitleCaption pausedCaption;
	SceneTimelineClock sceneClock; CinematicTime time;
	if (!beginSceneTimeline(definition.timeline,sceneClock) || !pauseSceneTimeline(sceneClock,false) || !beginCinematicTime(1000000,time)) {
		_status="Cannot start cinematic clocks"; return false;
	}
	EventMessageClock messages;
	if (!definition.cues.empty() && !beginEventMessages(definition.cues,messages)) { _status="Cannot start cinematic dialogue"; return false; }
	Common::Array<byte> progressBefore;
	if (!encodeProgress(_progress,progressBefore,_status)) return false;
	const uint32 owner=0x53434e31;
	EventAudioState audio; const uint voicesBefore=_sound->eventVoicesPlayed();
	if (!_sound->beginEventAudioPlayback(definition.audio,owner,audio,_status)) return false;
	Graphics::Surface image; image.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	const Graphics::PixelFormat format=image.format;
	initGraphics(kSceneWidth,kSceneHeight,&format); // Source camera/background framing; widescreen scene offsets are not yet recovered.
	memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _running=false;
	_sound->transitionMusic(true);
	bool ok=true,skip=false; uint frames=0,changes=0,requests=0; uint32 lastCut=~0U;
	bool injectedPause=false,resumed=false,injectedSkip=false;
	bool choiceFallback=false,choiceReady=false,choicePresented=false,injectedAnswer=false; uint32 choiceAt=0;
	uint32 pauseStart=0,pausedMillis=0; float pausedFrame=0; uint pausedFocus=0,pausedVoices=0; int64 pausedAvailable=0;
	const uint32 started=_system->getMillis(); uint32 last=started;
	debug("HD cinematic playback: %s, %u source frames, %u actors, %u retained effect units",name.c_str(),definition.timeline.frames,definition.actors.size(),definition.unhandledUnits.size());
	while (!shouldQuit() && !skip && (!choice || !choice->answered) && (choice || sceneClock.frame<float(definition.timeline.frames))) {
		// Exercise the same event handling and mixer suspension as interactive playback.
		if (verification && (requests || (definition.cues.empty() && frames>=3)) && !injectedPause) {
			Common::Event event; event.type=Common::EVENT_FOCUS_LOST; _eventMan->pushEvent(event); injectedPause=true;
		}
		if (verification && _focusPaused && pauseStart && !resumed && _system->getMillis()-pauseStart>=250) {
			if (sceneClock.frame!=pausedFrame || messages.focus!=pausedFocus || time.available!=pausedAvailable ||
				_sound->eventVoicesPlayed()!=pausedVoices || (name=="e100_00" && _sound->eventVoiceState(owner,0)!=2) ||
				caption.phase!=pausedCaption.phase || caption.text.phase!=pausedCaption.text.phase || caption.text.timer!=pausedCaption.text.timer ||
				(subtitle<subtitles.size() && subtitleText(subtitles[subtitle],caption.text)!=pausedSubtitle)) { _status="Cinematic advanced during focus pause"; ok=false; break; }
			Common::Event event; event.type=Common::EVENT_FOCUS_GAINED; _eventMan->pushEvent(event); resumed=true;
		}
		if (verification && verifySkip && resumed && frames>=3 && !injectedSkip) {
			Common::Event event;
			if (ConfMan.getBool("hd_verify_gamepad_only")) { event.type=Common::EVENT_CUSTOM_ENGINE_ACTION_START; event.customType=kGamepadActionBase+kPadConfirm; }
			else { event.type=Common::EVENT_KEYDOWN; event.kbd.keycode=Common::KEYCODE_RETURN; }
			_eventMan->pushEvent(event);
			// A verification tap must release its input too. Leaving Return (or
			// controller Confirm) held suppresses later confirmations through the
			// shared keyboard/controller ownership rules.
			event.type=event.type==Common::EVENT_KEYDOWN ? Common::EVENT_KEYUP : Common::EVENT_CUSTOM_ENGINE_ACTION_END;
			_eventMan->pushEvent(event); injectedSkip=true;
		}
		if (verification && choice && choicePresented && !injectedAnswer && _system->getMillis()-choiceAt>=250) {
			Common::Event event; event.type=Common::EVENT_KEYDOWN;
			event.kbd.keycode=choice->verifyAccept ? Common::KEYCODE_y : Common::KEYCODE_n;
			_eventMan->pushEvent(event); event.type=Common::EVENT_KEYUP;
			_eventMan->pushEvent(event); injectedAnswer=true;
		}
		Common::Event event;
		while (pollInputEvent(event,true)) {
			if (event.type==Common::EVENT_QUIT) quitGame();
			if (event.type==Common::EVENT_FOCUS_LOST && !_focusPaused) {
				_focusPaused=true; _sound->pause(true); pauseStart=_system->getMillis();
				pausedFrame=sceneClock.frame; pausedFocus=messages.focus; pausedVoices=_sound->eventVoicesPlayed(); pausedAvailable=time.available;
				if (subtitle<subtitles.size()) pausedSubtitle=subtitleText(subtitles[subtitle],caption.text);
				pausedCaption=caption;
			}
			if (event.type==Common::EVENT_FOCUS_GAINED && _focusPaused) {
				_focusPaused=false; _sound->pause(false); pausedMillis+=_system->getMillis()-pauseStart;
				last=_system->getMillis(); // No catch-up for time spent suspended.
			}
			if (event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && !_focusPaused) {
				const auto key=event.kbd.keycode;
				const bool enter=key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER;
				if (choice && choiceReady && (enter || key==Common::KEYCODE_y || key==Common::KEYCODE_n || key==Common::KEYCODE_ESCAPE)) {
					choice->accepted=enter || key==Common::KEYCODE_y; choice->answered=true;
				} else if (key==Common::KEYCODE_ESCAPE || enter) skip=true;
			}
		}
		if (skip && choice) {
			// A skipped spoken offer still asks the original room question. Skip
			// never silently means yes and never grants a treatment.
			choiceFallback=true; skip=false; sceneClock.frame=choice->frame;
			subtitle=subtitles.size()-1;
			if (!beginSubtitleCaption(subtitles[subtitle],caption)) { ok=false; break; }
		}
		if (skip || shouldQuit() || (choice && choice->answered)) break;
		const uint32 now=_system->getMillis(),elapsed=now-last; last=now;
		if (_focusPaused) { _system->delayMillis(5); continue; }
		CinematicTimeStep step;
		if (!advanceCinematicTime(uint64(elapsed)*1000,time,step)) { _status="Invalid cinematic frame time"; ok=false; break; }
		if (!step.ready) { _system->delayMillis(1); continue; }
		// Original480f60 stores a notification threshold, not a pause frame.
		// Let the final authored frames run while the caption owns its choice.
		const bool holding=choice && (choiceFallback || sceneClock.frame>=definition.timeline.frames);
		SceneTimelineEvaluation evaluation;
		if (!holding && (!advanceSceneTimeline(definition.timeline,step.scene,sceneClock,evaluation) || !applyCinematicProperties(definition,evaluation,state,_status))) { ok=false; break; }
		// Original 0x508100 runs scene properties/clock first, then 0x507840's
		// message/audio controller, then the actor and camera movement units.
		EventMessageAction message;
		if (!holding && !advanceEventMessages(definition.cues,state.cut,step.scene,0,messages,message)) { _status="Invalid cinematic message update"; ok=false; break; }
		if (message.requested) {
			const GameMessage *text=findMessageById(definition.messages,message.message);
			if (!text) { _status="Cinematic dialogue ID is missing"; ok=false; break; }
			subtitle=message.message;
			if (subtitle>=subtitles.size() || !beginSubtitleCaption(subtitles[subtitle],caption)) { _status="Cannot start cinematic subtitle"; ok=false; break; }
			++requests; debug("HD cinematic dialogue: cut %u, message %d: %s",state.cut,message.message,text->text.c_str());
		}
		if(definition.screens[state.screen].params.movie && hallMovie){
			const int wanted=MIN<int>(uint(sceneClock.frame),hallMovie->getFrameCount()-1);
			while(hallMovie->getCurFrame()<wanted){const auto *frame=hallMovie->decodeNextFrame();if(!frame){_status="Entrance-hall movie frame failed";ok=false;break;}
				Common::ScopedPtr<Graphics::Surface> rgba(frame->convertTo(format));if(!rgba){ok=false;break;}
				auto &pixels=definition.screens[state.screen].rgba;for(uint y=0;y<kSceneHeight;++y)memcpy(pixels.data()+y*kScenePitch,rgba->getBasePtr(0,y),kScenePitch);rgba->free();}
			if(!ok)break;
		}
  // Never accept a ready question on an image that has not been presented.
  const bool choiceWindow=choice && (choiceFallback || sceneClock.frame>=choice->frame) && subtitle<subtitles.size() && subtitles[subtitle].choice;
  const bool present=cinematicPresentationReady(time) || sceneClock.frame>=definition.timeline.frames || choiceWindow;
		if (!_sound->advanceEventAudioPlayback(definition.audio,owner,state.stage,state.room,state.cut,false,true,audio,_status) ||
			!updateCinematicModels(definition,state,_status) || (present && !renderCinematic(definition,state,image,false,nullptr,_status))) { ok=false; break; }
		if (subtitle<subtitles.size()) {
			// Original 0x8e5640 multiplies the GUI unit's own frame rate before
			// dividing by application FPS. Default GUI rate is 60 (0x781520),
			// independently of the scene's 30-unit normalization.
			volatile float guiProduct=60*step.delta; const float guiStep=guiProduct/time.fps;
			Common::U32String text;
			if (!advanceSubtitleCaption(subtitles[subtitle],guiStep,caption) || !drawSubtitle(subtitles[subtitle],caption,image,text,&_subtitleFont)) { _status="Unsupported cinematic subtitle state or layout"; ok=false; break; }
			if (present && !text.empty()) ++subtitleFrames;
			if (present && verification && !text.empty() && text!=lastSubtitle && !ConfMan.get("hd_scene_capture").empty()) {
				const Common::Path path=ConfMan.getPath("hd_scene_capture").join(Common::String::format("%s-subtitle-%02u.png",name.c_str(),subtitleImages++));
				Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(path).createWriteStream());
				if (!out || !Image::writePNG(*out,image)) { _status="Cannot write cinematic subtitle capture"; ok=false; break; }
			}
			if(present)lastSubtitle=text;
		}
		choiceReady=choice && (choiceFallback || sceneClock.frame>=choice->frame) && subtitle<subtitles.size() && subtitles[subtitle].choice && !caption.text.phase;
		if (choiceReady) {
			const int mx = image.w * 40 / 800, mw = image.w - mx * 2, cy = image.h - _dialogFont.getFontHeight() - MAX(4, image.h * 6 / 600);
			_dialogFont.drawString(&image,"Enter / Y: yes       Esc / N: no",mx,cy,mw,image.format.RGBToColor(255,255,255),Graphics::kTextAlignCenter);
			if (present && !choicePresented) {
				choicePresented=true; choiceAt=_system->getMillis();
				if (verification && !ConfMan.get("hd_scene_capture").empty()) {
					Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_scene_capture").join(name+(choiceFallback ? "-choice-skipped.png" : "-choice.png"))).createWriteStream());
					if (!out || !Image::writePNG(*out,image)) { _status="Cannot capture the cinematic choice"; ok=false; break; }
				}
			}
		}
		if (lastCut!=state.cut) { lastCut=state.cut; ++changes; debug("HD cinematic cut: %u at authored frame %.3f",state.cut,evaluation.frame); }
		if(present){_system->copyRectToScreen(image.getPixels(),image.pitch,0,0,kSceneWidth,kSceneHeight); _system->updateScreen(); ++frames;}
	}
	const uint32 wall=_system->getMillis()-started;
	for (const EventAudioRequest &request:definition.audio.requests) _sound->stopEventVoice(owner,request.id);
	_sound->transitionMusic(false); image.free();
	initGraphics(kSceneWidth,screenHeight(_wide),&format);
	Common::Array<byte> progressAfter; Common::String progressError;
	if (!encodeProgress(_progress,progressAfter,progressError) || progressAfter!=progressBefore) { _status="Cinematic changed campaign progress"; ok=false; }
	const uint voices=_sound->eventVoicesPlayed()-voicesBefore;
	if (verification && ok) {
		const bool completed=sceneClock.frame>=float(definition.timeline.frames);
		const bool ordinaryFailed=!choice && (verifySkip ? !skip || !injectedSkip || completed :
			skip || !completed || (name=="e100_00" && (changes!=2 || voices!=2)) || messages.focus!=definition.cues.size());
		// A ready authored question may be answered before the timeline ends.
		// Fast rendering exposes that valid path (e10f_00 at frame1699/1700);
		// requiring full completion made this diagnostic depend on frame cost.
		const bool choiceFailed=choice && (!choice->answered || !choicePresented || !injectedAnswer ||
			(verifySkip ? !choiceFallback || !injectedSkip : choiceFallback || sceneClock.frame<float(choice->frame)));
		if (!injectedPause || !resumed || pausedMillis<250 || !frames || (name=="e100_00" && !subtitleFrames) || ordinaryFailed || choiceFailed) {
			_status="Cinematic completion/pause/skip verification failed"; ok=false;
		}
		for (const EventAudioRequest &request:definition.audio.requests) if (_sound->eventVoiceState(owner,request.id)) { _status="Cinematic voice survived cleanup"; ok=false; }
		if (name=="e100_00" && !verifySkip && !ConfMan.get("hd_scene_capture").empty() && subtitleImages!=8) { _status="Cinematic subtitle pages were not all presented"; ok=false; }
	}
	debug("HD cinematic playback: %s: %s, %u presented frames, %.3f/%u authored frames, %u cut changes, %u voices, %u message requests, %u ms wall/%u ms paused; %s",
		name.c_str(),skip ? "skipped" : "finished",frames,sceneClock.frame,definition.timeline.frames,changes,voices,requests,wall,pausedMillis,ok ? "PASS" : _status.c_str());
	debug("HD cinematic subtitles: %u presented text frames, %u diagnostic captures; original TIME/PAGE state, default 60-unit GUI clock; original Latin GFD glyphs; precise original GUI layout pending",subtitleFrames,subtitleImages);
	return ok;
}
} // namespace HD
} // namespace Reevengi
