/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/util.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/events.h"
#include "common/system.h"
#include "common/debug.h"
#include "common/endian.h"
#include "math/quat.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::loadTransitionData() {
	if (!_transitionRules.empty()) return true;
	Common::File file; ArcIndex arc;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/ingamecommon.arc"))) || !arc.load(file,_status)) return false;
	Common::Array<RetailDoorTransition> rules; Common::Array<MotionClip> motions; Common::Array<CameraMotion> cameras;
	for (uint i=0;i<arc.entries().size();++i) {
		const Common::String &name=arc.entries()[i].path;
		if (name!="door\\doorinfo" && name!="motion\\dm\\dm" && name!="camera\\dc\\dc") continue;
		Common::Array<byte> data; if (!arc.readEntry(file,i,data,_status)) return false;
		if (name=="door\\doorinfo" && !decodeDoorTransitions(data,rules,_status)) return false;
		if (name=="motion\\dm\\dm" && !decodeMotions(data,motions,_status)) return false;
		if (name=="camera\\dc\\dc" && !decodeCameraMotions(data,cameras,_status)) return false;
	}
	if (rules.empty() || motions.empty() || cameras.empty()) { _status="Door transition resources are absent"; return false; }
	_transitionRules=rules; _doorMotions=motions; _doorCameras=cameras; return true;
}
bool ProbeEngine::loadTransitionModel(const Common::String &name) {
	for (uint i=0;i<_transitionModels.size();++i) if (_transitionModels[i].name==name) return true;
	Common::File file; ArcIndex arc;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/model/do/"+name+".arc"))) || !arc.load(file,_status)) return false;
	TransitionModel model; model.name=name;
	const Common::String resource="model\\do\\"+name+"\\"+name;
	for (uint i=0;i<arc.entries().size();++i) if (arc.entries()[i].path==resource && arc.entries()[i].type==0x58a15856) {
		Common::Array<byte> data;
		if (!arc.readEntry(file,i,data,_status) || !decodePlayerMesh(data,model.mesh,_status) || !decodeSkeleton(data,model.bones,_status)) return false;
	}
	if (model.mesh.vertices.empty() || !loadModelMaterials(file,arc,resource,model.mesh.materialNames,model.materials,model.textures,_status)) return false;
	if (_transitionModels.size()>=8) _transitionModels.remove_at(0);
	_transitionModels.push_back(model); return true;
}
bool ProbeEngine::renderDoorFrame(Graphics::Surface &screen, const RetailDoorTransition &door, float frame) {
	const uint motion=door.motion+((door.kind==3 || door.kind==4) ? 0 : door.view);
	if (motion>=_doorMotions.size() || !_doorMotions[motion].frames || door.camera>=_doorCameras.size() || !_doorCameras[door.camera].frames) {
		_status="Door motion/camera selection is unsupported"; return false;
	}
	const TransitionModel *model=nullptr;
	for (uint i=0;i<_transitionModels.size();++i) if (_transitionModels[i].name==door.model) model=&_transitionModels[i];
	if (!model) { _status="Door model is not loaded"; return false; }
	const CameraMotion &track=_doorCameras[door.camera];
	RoomCamera camera={};
	if (!sampleMotionCamera(track,frame,camera)) { _status="Door camera pose or field of view is unsupported"; return false; }
	Common::Array<Math::Vector3d> pose;
	if (!posePlayer(model->mesh,model->bones,&_doorMotions[motion],frame,pose,_status)) return false;
	screen.fillRect(screen.getRect(),screen.format.RGBToColor(0,0,0));
	Common::Array<float> depth; depth.resize(screen.w*screen.h); for (uint i=0;i<depth.size();++i) depth[i]=1;
	// Original door-camera setup 0x47ce4a sets near 5 and far 3000.
	RoomProjection projection(camera,screen.w,screen.h,5,3000);
	projection.setLinearSampling(true);
	drawPlayer(screen,model->mesh,projection,Math::Vector3d(),door.angle*float(M_PI/180),depth,&model->materials,&model->textures,&pose);
	return true;
}
bool ProbeEngine::playDoorTransition(uint stage,uint room,uint nextStage,uint nextRoom,DoorPlaybackReport *report){
	if(report)*report=DoorPlaybackReport();
	if(!loadTransitionData())return false;
	const RetailDoorTransition *door=nullptr;
	for(const auto &candidate:_transitionRules)if(candidate.stage==stage && candidate.room==room && candidate.destinationStage==nextStage && candidate.destinationRoom==nextRoom){door=&candidate;break;}
	if(!door || door->model.empty())return true;
	if(!loadTransitionModel(door->model))return false;
	const uint motion=door->motion+((door->kind==3 || door->kind==4) ? 0 : door->view);
	if(motion>=_doorMotions.size() || !_doorMotions[motion].frames)return false;
	const uint duration=MAX(_doorMotions[motion].frames,door->camera<_doorCameras.size() ? _doorCameras[door->camera].frames : 0U);
	DoorPlaybackClock clock;if(!clock.start(duration))return false;
	// Decode both original cue samples before the shared clock starts. Cold
	// archive/WAVE decoding must not delay the sound after its visual marker.
	if(_sound && !_sound->prepareDoorAudio(*door,_status))return false;
	Graphics::Surface scene;scene.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	DoorAudioState audio;bool skip=false;
	const auto present=[&]()->bool{
		if(!renderDoorFrame(scene,*door,clock.frame()))return false;
		Graphics::Surface *screen=_system->lockScreen();cropScene(scene,*screen,_wide ? kWidePanCenter : 0);_system->unlockScreen();_system->updateScreen();
		if(report)++report->presented;
		Common::Array<uint> cues;if(!doorAudioCues(*door,clock.frame(),_doorMotions[motion].frames-1,clock.finished(),audio,cues)){_status="Invalid original door audio clock";return false;}
		for(uint cue:cues){
			if(_sound && !_sound->doorCue(cue)){_status="Original door sound could not start";return false;}
			if(report){report->cues.push_back(cue);report->cueFrames.push_back(clock.frame());}
			debug("HD door audio: %s cue%u at presented motion frame%.3f",door->model.c_str(),cue,clock.frame());
		}
		return true;
	};
	memset(_keys,0,sizeof(_keys));_running=false;
	if(!present()){scene.free();if(_sound)_sound->stopDoorAudio();return false;}
	if(_sound)_sound->transitionMusic(true);
	const uint32 started=_system->getMillis();uint32 last=started;bool stalled=false,skipSent=false,completed=clock.finished();
	const bool verification=ConfMan.getBool("hd_probe_headless");
	const auto advance=[&](){const uint32 now=_system->getMillis();clock.advance(now-last,_focusPaused && !verification);last=now;};
	const auto finish=[&](bool success)->bool{
		if(_sound){_sound->transitionMusic(false);if(!success || skip || shouldQuit())_sound->stopDoorAudio();}
		if(report){report->elapsed=clock.elapsedMs();report->wall=_system->getMillis()-started;report->skipped=skip;}
		scene.free();return success && !shouldQuit();
	};
	while(!shouldQuit() && !skip && !completed){
		Common::Event event;
		while(pollInputEvent(event,true)){
			advance(); // Account for elapsed time using the prior focus state.
			if(event.type==Common::EVENT_QUIT)quitGame();
			if(!verification && event.type==Common::EVENT_FOCUS_LOST){_focusPaused=true;if(_sound)_sound->pause(true);}
			if(!verification && event.type==Common::EVENT_FOCUS_GAINED){_focusPaused=false;if(_sound)_sound->pause(false);}
			if(event.type==Common::EVENT_KEYDOWN && !event.kbdRepeat && (event.kbd.keycode==Common::KEYCODE_ESCAPE || event.kbd.keycode==Common::KEYCODE_SPACE || event.kbd.keycode==Common::KEYCODE_RETURN || event.kbd.keycode==Common::KEYCODE_KP_ENTER))skip=true;
		}
		if(skip || shouldQuit())break;
		// A focus event can arrive exactly as the clock crosses a marker or
		// the final frame. Keep the pending visual/audio update until resume.
		if(_focusPaused && !verification){_system->delayMillis(16);advance();continue;}
		if(verification && ConfMan.getBool("hd_verify_door_audio_stall") && !stalled && clock.elapsedMs()>=500){_system->delayMillis(250);stalled=true;}
		advance();if(!present())return finish(false);completed=clock.finished();
		if(verification && report && !skipSent && ConfMan.getInt("hd_verify_door_audio_skip_frame")>=0 && clock.frame()>=ConfMan.getInt("hd_verify_door_audio_skip_frame")){
			Common::Event key;key.type=Common::EVENT_KEYDOWN;key.kbd.keycode=Common::KEYCODE_RETURN;_eventMan->pushEvent(key);skipSent=true;
		}
		if(!clock.finished())_system->delayMillis(16);
	}
	return finish(true);
}
bool ProbeEngine::verifyDoorTransitions() {
	if (!loadTransitionData()) return false;
	Graphics::Surface scene; scene.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	uint sampled=0;
	// Double door, single door, stairs, lift: use their actual table rows.
	const char *models[]={"do117","do100","do119","do306","do307","do125"};
	for (uint m=0;m<ARRAYSIZE(models);++m) {
		const RetailDoorTransition *door=nullptr;
		for (uint i=0;i<_transitionRules.size();++i) if (_transitionRules[i].model==models[m]) { door=&_transitionRules[i]; break; }
		if (!door || !loadTransitionModel(door->model)) { scene.free(); return false; }
		uint visible=0; uint32 hashes[3]={};
		for (uint sample=0;sample<3;++sample) {
			if (!renderDoorFrame(scene,*door,sample*75.0f)) { scene.free(); return false; }
			for (uint y=0;y<kSceneHeight;++y) for (uint x=0;x<kSceneWidth;++x) {
				const uint32 pixel=READ_UINT32(scene.getBasePtr(x,y));
				hashes[sample]=hashes[sample]*33+pixel;
				byte r,g,b; scene.format.colorToRGB(pixel,r,g,b); if (r || g || b) ++visible;
			}
			if (ConfMan.hasKey("hd_transition_capture")) {
				Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("%s-%u.png",models[m],sample))).createWriteStream());
				if (!out || !Image::writePNG(*out,scene)) { _status="Cannot write transition verification capture"; scene.free(); return false; }
			}
		}
		if (!visible || (hashes[0]==hashes[1] && hashes[1]==hashes[2])) { _status="Door/stair/lift sequence is invisible or static"; scene.free(); return false; }
		debug("HD transition: %s: %u visible sampled pixels; authored motion/camera changes",models[m],visible); ++sampled;
	}
	Common::Array<Common::String> checked;
	for (uint i=0;i<_transitionRules.size();++i) {
		const RetailDoorTransition &d=_transitionRules[i]; if (d.model.empty()) continue;
		const Common::String key=Common::String::format("%s/%u/%u/%u/%.0f",d.model.c_str(),d.motion,d.view,d.camera,d.angle);
		bool seen=false; for (uint j=0;j<checked.size();++j) if (checked[j]==key) seen=true;
		if (seen) continue;
		if (!loadTransitionModel(d.model) || !renderDoorFrame(scene,d,90)) {
			warning("HD transition: %s: %s",key.c_str(),_status.c_str()); scene.free(); return false;
		}
		checked.push_back(key);
	}
	scene.free();
	if (ConfMan.hasKey("hd_verify_transition_playback") && ConfMan.getBool("hd_verify_transition_playback")) {
		const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32(); initGraphics(kWideWidth,kWideHeight,&format);
		if (!playDoorTransition(1,6,1,5)) return false;
		debug("HD transition: PASS: native timed playback and screen presentation loop");
	}
	debug("HD transition: PASS: %u door/stair/lift pixel sequences and %u unique source model/motion/camera combinations render",sampled,checked.size()); return true;
}
} // namespace HD
} // namespace Reevengi

namespace Reevengi { namespace HD {
bool ProbeEngine::verifyDoorAudio(){
	if(!loadTransitionData() || !_sound || !_sound->verifyEffectCache(_status) || !_sound->verifyDoorAudio(_status))return false;
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kWideWidth,kWideHeight,&format);
	// The two directions of the hall/dining door use the same source cue pair.
	// Exercise the real timed renderer/mixer, including a 250ms render stall.
	const bool stall=ConfMan.getBool("hd_verify_door_audio_stall");ConfMan.setBool("hd_verify_door_audio_stall",true);
	for(bool reverse:{false,true}){
		DoorPlaybackReport report;
		if(!playDoorTransition(1,reverse ? 5 : 6,1,reverse ? 6 : 5,&report)){ConfMan.setBool("hd_verify_door_audio_stall",stall);return false;}
		if(report.skipped || report.cues.size()!=2 || report.cues[0]!=115 || report.cues[1]!=114 || report.cueFrames[0]<88 || report.cueFrames[0]>92 || report.cueFrames[1]!=180 || report.wall>report.elapsed+400 || report.elapsed!=6000){
			ConfMan.setBool("hd_verify_door_audio_stall",stall);_status="Door sound markers drifted from the presented source motion";return false;
		}
		debug("HD door audio replay: %u frames, open at%.3f/close at%.3f, clock%u/wall%u ms with250ms stall",report.presented,report.cueFrames[0],report.cueFrames[1],report.elapsed,report.wall);
	}
	ConfMan.setBool("hd_verify_door_audio_stall",stall);
	Common::Event skip;skip.type=Common::EVENT_KEYDOWN;skip.kbd.keycode=Common::KEYCODE_RETURN;_eventMan->pushEvent(skip);
	const uint cues=_sound->doorCuesPlayed();DoorPlaybackReport report;
	if(!playDoorTransition(1,6,1,5,&report) || !report.skipped || report.elapsed>100 || _sound->doorAudioActive() || cues!=_sound->doorCuesPlayed()){_status="Skipping a door left audio playing or released a future cue";return false;}
	const int skipFrame=ConfMan.getInt("hd_verify_door_audio_skip_frame");ConfMan.setInt("hd_verify_door_audio_skip_frame",90);
	const bool played=playDoorTransition(1,6,1,5,&report);ConfMan.setInt("hd_verify_door_audio_skip_frame",skipFrame);
	if(!played || !report.skipped || report.cues.size()!=1 || report.cues[0]!=115 || report.elapsed<3000 || report.elapsed>3500 || _sound->doorAudioActive()){
		_status="Skipping an opening door left a sound playing or released its closing cue";return false;
	}
	DoorPlaybackReport piano;
	if(!playDoorTransition(1,3,1,15,&piano) || piano.skipped || piano.cues.size()!=2 || piano.cues[0]!=175 || piano.cues[1]!=174){
		_status="Piano room door transition failed after sound cache pressure";return false;
	}
	// Fixture models a previously unlocked Armor door, not campaign key earning.
	_progress.startChris();_progress.campaign.set(4,6);
	const Math::Vector3d corridor(714.549255f,400.240417f,171.824707f);
	if(!loadRoom(1,3,&corridor,9,.261799f))return false;
	int entry=-1;for(uint i=0;i<_doors.size();++i)if(_doors[i].stage==1 && _doors[i].room==15){entry=i;break;}
	if(entry<0){_status="Original piano doorway is missing";return false;}
	const RoomDoor doorway=_doors[entry];Math::Vector3d center;
	for(const auto &point:doorway.polygon)center+=Math::Vector3d(point.getX()/doorway.polygon.size(),0,point.getY()/doorway.polygon.size());
	bool facing=false;
	for(float x=center.x()-100;x<=center.x()+100 && !facing;x+=10)for(float z=center.z()-100;z<=center.z()+100 && !facing;z+=10){
		float y;if(!floorHeight(_collisionMesh,x,z,400,40,40,y))continue;
		for(uint angle=0;angle<16;++angle){const float yaw=angle*float(M_PI/8);const Math::Vector3d point(x,y,z);
			if(facingDoor(_doors,point,yaw)==entry){_playerPosition=point;_playerYaw=yaw;facing=true;break;}
		}
	}
	if(!facing){_status="Piano door cannot be reached from the original floor";return false;}
	const bool headless=ConfMan.getBool("hd_probe_headless");ConfMan.setBool("hd_probe_headless",false);
	Common::Event enter;enter.type=Common::EVENT_KEYDOWN;enter.kbd.keycode=Common::KEYCODE_RETURN;_eventMan->pushEvent(enter);
	useDoor();ConfMan.setBool("hd_probe_headless",headless);
	if(_stage!=1 || _room!=15 || !_piano.loaded || _notice.hasPrefix("Transition could not")){
		_status="Ordinary piano door action did not commit entry after cache pressure";return false;
	}
	debug("HD piano entry: PASS: original do130/cues175,174 after cache pressure, full timed playback and ordinary unlocked-door action enter r10f");
	debug("HD door audio: PASS: source opening/closing pair at original motion markers, preload/native mixer/focus pause, full wall-clock advancement across stalls, both hall/dining directions, Enter skip and voice cleanup");return true;
}
} }
