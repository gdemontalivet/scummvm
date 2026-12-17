/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/subtitle.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/events.h"
#include "common/system.h"
#include "engines/util.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::playMedicalTreatmentNotice(bool verification) {
	if (!loadGameFonts()) return false;
	const GameMessage *message=findMessageById(_roomMessages,8);SubtitleProgram program;SubtitleCaption caption;
	if (!message || !compileSubtitle(message->text,program,_status,true) || program.choice || !beginSubtitleCaption(program,caption)) return false;
	const Graphics::Font *font=&_subtitleFont;
	Graphics::Surface image;image.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	const Graphics::PixelFormat format=image.format;initGraphics(kSceneWidth,kSceneHeight,&format);
	_sound->transitionMusic(true);uint32 last=_system->getMillis();uint shown=0;
	while (!shouldQuit() && caption.visible) {
		Common::Event event;while (pollInputEvent(event,true)) {
			if(event.type==Common::EVENT_QUIT)quitGame();
			if(event.type==Common::EVENT_FOCUS_LOST){_focusPaused=true;_sound->pause(true);}
			if(event.type==Common::EVENT_FOCUS_GAINED){_focusPaused=false;_sound->pause(false);last=_system->getMillis();}
		}
		const uint32 now=_system->getMillis(),elapsed=now-last;last=now;
		if (_focusPaused) {_system->delayMillis(5);continue;}
		if (!advanceSubtitleCaption(program,MIN<uint32>(elapsed,100)*0.06f,caption)) {image.free();_sound->transitionMusic(false);initGraphics(kSceneWidth,screenHeight(_wide),&format);return false;}
		image.fillRect(Common::Rect(0,0,kSceneWidth,kSceneHeight),image.format.RGBToColor(0,0,0));
		const int mx = image.w * 40 / 800, mw = image.w - mx * 2, padY = MAX(4, image.h * 4 / 600), bottom = image.h * 570 / 600;
		const Common::U32String text=subtitleText(program,caption.text);Common::Array<Common::U32String> lines;font->wordWrapText(text,mw,lines);
		for(uint i=0;i<lines.size();++i)font->drawString(&image,lines[i],mx,bottom-int(lines.size()-i)*(font->getFontHeight()+padY),mw,image.format.RGBToColor(255,255,255),Graphics::kTextAlignCenter);
		if(!text.empty())++shown;
		_system->copyRectToScreen(image.getPixels(),image.pitch,0,0,kSceneWidth,kSceneHeight);_system->updateScreen();_system->delayMillis(10);
	}
	image.free();_sound->transitionMusic(false);initGraphics(kSceneWidth,screenHeight(_wide),&format);
	if(verification && !shown){_status="Treatment message was not presented";return false;}
	debug("HD medical notice: original RoomMes8, SPD0/TIME180, %u presented text frames",shown);
	return !shouldQuit();
}
int ProbeEngine::medicalActorContact() const {
	if (_customRoom || _stage!=1 || _room!=0 || _medicalAftermathPending || _medicalConversationPending) return -1;
	const MedicalEvent event=medicalEvent(_progress,false);
	if (event==kMedicalNone) return -1;
	for (uint i=0;i<_storyActors.size();++i) {
		const StoryActor &actor=_storyActors[i];
		if (event!=kMedicalSleeping && actor.npc!=3) continue;
		if (actor.pose.empty()) continue;
		Math::Vector3d low=actor.pose[0],high=low;
		for (const Math::Vector3d &v:actor.pose) {low=Math::Vector3d(MIN(low.x(),v.x()),MIN(low.y(),v.y()),MIN(low.z(),v.z()));high=Math::Vector3d(MAX(high.x(),v.x()),MAX(high.y(),v.y()),MAX(high.z(),v.z()));}
		RoomEvent area; area.enabled=true;area.areaType=17;
		area.floor=int(floorf(low.y()/50));area.height=MAX(1,int(ceilf((high.y()-low.y())/50)));
		for (const auto &p:{Math::Vector2d(low.x(),low.z()),Math::Vector2d(high.x(),low.z()),Math::Vector2d(high.x(),high.z()),Math::Vector2d(low.x(),high.z())}) area.polygon.push_back(p);
		// Source callback masks select NPCs. Native interaction currently uses
		// their posed bounds with the existing facing probe; retail NPC capsule
		// contact and collision are still to be recovered.
		if (canReachEvent(area,_playerPosition,_playerYaw)) return i;
	}
	return -1;
}
bool ProbeEngine::interactMedical() {
	if (medicalActorContact()<0) return false;
	if (!beginMedicalConversation(ConfMan.getBool("hd_probe_headless"))) { _notice=_status;_noticeUntil=_system->getMillis()+5000; }
	return true;
}
bool ProbeEngine::beginMedicalConversation(bool verification,bool verifySkip,bool verifyAccept) {
	if (_customRoom || _stage!=1 || _room!=0 || _focusPaused || _paused || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || !_progress.health) return false;
	MedicalEvent event=medicalEvent(_progress,true);
	if (event!=kMedicalIntroduction) {
		event=medicalEvent(_progress,false);
		if (event==kMedicalNone || medicalActorContact()<0) return false;
	}
	const ProgressState previous=_progress; const CampaignRandom random=_campaignRandom;
	const Math::Vector3d position=_playerPosition;const float yaw=_playerYaw;const uint cut=_cameraIndex;
	const bool introduction=event==kMedicalIntroduction,sleeping=event==kMedicalSleeping;
	const Common::String offer=sleeping ? "e100_03" : introduction ? "e100_01" : "e100_05";
	const GameMessage *fallback=findMessageById(_roomMessages,7);
	if (!sleeping && !fallback) { _status="Original medical treatment question is absent";return false; }
	if (!sleeping) {
		const GameMessage *notice=findMessageById(_roomMessages,8);SubtitleProgram program;
		if (!notice || !compileSubtitle(notice->text,program,_status,true) || program.choice) return false;
	}
	// Preflight every possible branch before asking for a choice. Asset failures
	// do not heal, spend a treatment or publish the per-visit story flag.
	Common::Array<Common::String> scenes;scenes.push_back(offer);
	if (introduction) scenes.push_back("e100_04");
	if (event==kMedicalIntroduction || event==kMedicalFirstTreatment) {scenes.push_back("e100_02");scenes.push_back("e100_11");}
	if (event==kMedicalLastTreatment) scenes.push_back("e100_06");
	for (const Common::String &name:scenes) {
		CinematicDefinition definition;CinematicState state;
		if (!loadCinematicDefinition(ConfMan.getPath("path"),name,0,0,definition,_status) || !beginCinematic(definition,state,_status)) return false;
		for (const EventMessageCue &cue:definition.cues) {
			const GameMessage *message=findMessageById(definition.messages,cue.message);SubtitleProgram program;
			if (!message || !compileSubtitle(message->text,program,_status,name==offer && !sleeping)) return false;
		}
	}
	CinematicChoice choice;choice.frame=introduction ? 225 : 135;choice.verifyAccept=verifyAccept;if(fallback)choice.fallback=fallback->text;
	ProgressState candidate=previous;
	const auto rollback=[&]()->bool {const Common::String error=_status;loadRoom(1,0,&position,cut,yaw,&previous);_progress=previous;_campaignRandom=random;_status=error;return false;};
	_richardPlayed=true;
	if (!playCinematicScene(offer,verification,verifySkip,sleeping ? nullptr : &choice) || shouldQuit()) return rollback();
	if (!sleeping) {
		if (!choice.answered || !finishMedicalTreatment(candidate,event,choice.accepted)) return rollback();
		if (choice.accepted && (event==kMedicalIntroduction || event==kMedicalFirstTreatment)) {
			if (!playCinematicScene("e100_02",verification,verifySkip) || !playMedicalTreatmentNotice(verification) || !playCinematicScene("e100_11",verification,verifySkip)) return rollback();
		} else if (choice.accepted && event==kMedicalSecondTreatment) {
			if (!playMedicalTreatmentNotice(verification)) return rollback();
		} else if (choice.accepted && event==kMedicalLastTreatment) {
			if (!playCinematicScene("e100_06",verification,verifySkip)) return rollback();
		} else if (!choice.accepted && introduction && !playCinematicScene("e100_04",verification,verifySkip)) return rollback();
	}
	// Event-end helper5f7d80 restores the same player at cd0b10/yawcd0b24.
	// Rebinding this room preflights its medical NPCs; retain the same actor's
	// unsaved poison counter rather than inventing a new exposure period.
	const Math::Vector3d handoff(-2,0,-30);
	if (!loadRoom(1,0,&handoff,cut,2.369999885559082f,&candidate)) return rollback();
	_progress=candidate;_medicalConversationPending=false;
	_notice=sleeping ? "Richard is resting." : choice.accepted ? "Rebecca has treated your wounds." : "Treatment declined.";
	_noticeUntil=_system->getMillis()+5000;
	debug("HD medical conversation: event%u, answer%s, health%u poison%u, treatments%u/%u/%u, visit%u",event,sleeping ? "none" : choice.accepted ? "yes" : "no",_progress.health,_progress.poisonFlags,_progress.campaign.get(0,67),_progress.campaign.get(0,68),_progress.campaign.get(0,69),_progress.campaign.get(0,77));
	return true;
}
} }
