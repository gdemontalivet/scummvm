/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/subtitle.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyRichardScenes() {
	// cRoom20d's character-zero callback uses event101..104 / scenes00..03;
	// character one uses 105..109 / scenes04..08. This verifies presentation,
	// not the still-unconnected campaign timer, NPCs or serum acquisition.
	const uint frames[]={1566,331,1004,366,1200,241,741,286,333};
	const uint actors[]={3,3,4,2,2,2,3,2,2};
	Common::Array<byte> before;
	if (!encodeProgress(_progress,before,_status)) return false;
	uint samples=0,rendered=0,dialogues=0,paired=0;
	for (uint n=0;n<9;++n) {
		const Common::String name=Common::String::format("e20d_%02u",n);
		CinematicDefinition scene; CinematicState state;
		if (!loadCinematicDefinition(ConfMan.getPath("path"),name,n>=4 ? 1 : 0,0,scene,_status)) { const Common::String detail=_status; _status=name+": definition: "+detail; return false; }
		if (!beginCinematic(scene,state,_status)) { const Common::String detail=_status; _status=name+": initial pose: "+detail; return false; }
		if (scene.timeline.frames!=frames[n] || scene.actors.size()!=actors[n]) { _status=name+": original actor/frame profile changed"; return false; }
		uint richards=0;
		for (const CinematicActorAsset &actor:scene.actors) if (actor.model.resource=="model\\pl\\pl07\\ep07") {
			++richards;
			if (!actor.model.mesh.streams || actor.model.mesh.triangles.size()!=13373) { _status=name+": wounded Richard body is incomplete"; return false; }
			uint body=0,wound=0;
			for (const ModelStreamBatch &batch:actor.model.mesh.streams->batches) {
				if (batch.group==0) ++body;
				else if (batch.group==1) ++wound;
				else { _status=name+": alternate Richard body was made visible"; return false; }
			}
			if (!body || !wound) { _status=name+": source part batches are absent"; return false; }
		}
		if (richards!=1) { _status=name+": Richard actor is absent or duplicated"; return false; }
		for (const CinematicScreen &screen:scene.screens) {
			if (screen.params.layers==2) {
				if (screen.alternateRgba.size()!=kScenePixels*4 || screen.alternateRgba==screen.rgba) { _status=name+": paired baked screen was discarded or duplicated"; return false; }
				++paired;
			} else if (screen.params.layers!=1 || !screen.alternateRgba.empty()) return false;
		}
		for (const EventMessageCue &cue:scene.cues) {
			const GameMessage *message=findMessageById(scene.messages,cue.message); SubtitleProgram program;
			if (!message || !compileSubtitle(message->text,program,_status)) return false;
			++dialogues;
		}
		// Evaluate every authored key boundary in order, plus the final frame.
		// This also exercises all clip rebindings, hidden actors and item props.
		Common::Array<bool> boundaries; boundaries.resize(scene.timeline.frames);
		for (uint f=0;f<boundaries.size();++f) boundaries[f]=false;
		boundaries[0]=boundaries[frames[n]/2]=boundaries[frames[n]-1]=true;
		for (const SceneTimelineTrack &track:scene.timeline.tracks) for (const SceneTimelineKey &key:track.keys)
			if (key.frame<boundaries.size()) boundaries[key.frame]=true;
		Graphics::Surface image; image.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
		float previous=-1;
		for (uint f=0;f<boundaries.size();++f) if (boundaries[f]) {
			SceneTimelineEvaluation evaluation; evaluation.frame=f; evaluation.previous=previous; evaluation.apply=true;
			evaluation.quantized=(scene.timeline.frameMode&1)!=0;
			if (!applyCinematicProperties(scene,evaluation,state,_status)) { image.free(); const Common::String detail=_status; _status=Common::String::format("%s frame%u properties: %s",name.c_str(),f,detail.c_str()); return false; }
			if (!updateCinematicModels(scene,state,_status)) { image.free(); const Common::String detail=_status; _status=Common::String::format("%s frame%u model/camera: %s",name.c_str(),f,detail.c_str()); return false; }
			previous=f; ++samples;
			if (f!=0 && f!=frames[n]/2 && f!=frames[n]-1) continue;
			if (!renderCinematic(scene,state,image,false,nullptr,_status)) { image.free(); return false; }
			const Common::Array<byte> &backdrop=scene.screens[state.screen].rgba; uint pixels=0;
			for (uint y=0;y<kSceneHeight;++y) for (uint x=0;x<kSceneWidth;++x)
				if (READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(backdrop.data()+(y*kSceneWidth+x)*4)) ++pixels;
			if (!pixels) { image.free(); _status=name+": every actor was hidden by the backdrop"; return false; }
			if (!ConfMan.get("hd_scene_capture").empty()) {
				Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_scene_capture").join(Common::String::format("%s-%04u.png",name.c_str(),f))).createWriteStream());
				if (!out || !Image::writePNG(*out,image)) { image.free(); return false; }
			}
			++rendered;
		}
		image.free();
		debug("HD Richard scene: %s: %u frames, %u actors, source body groups0/1, %u messages",name.c_str(),frames[n],actors[n],scene.cues.size());
	}
	if (!playCinematicScene("e20d_00",true) || !playCinematicScene("e20d_02",true,true)) return false;
	Common::Array<byte> after;
	if (!encodeProgress(_progress,after,_status) || before!=after) { _status="Richard scene diagnostics changed campaign progress"; return false; }
	debug("HD Richard scenes: PASS: nine original Chris/Jill scenes, %u authored boundaries, %u composed frames, %u subtitle requests, %u paired screens at source initial zero blend, source wounded body without alternate body, full Chris encounter/skip rescue/focus pause/voice cleanup; no quest flags or inventory granted; campaign activation remains pending",samples,rendered,dialogues,paired);
	return true;
}
} // namespace HD
} // namespace Reevengi
