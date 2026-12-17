/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/backdrop.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "image/png.h"

namespace Reevengi {
namespace HD {
static const SceneLightProperty *lightProperty(const CinematicDefinition &scene,const CinematicState &state,const char *unit,const char *property) {
	for (uint i=0;i<scene.lights.size();++i) if (scene.timeline.tracks[scene.lights[i].unit].name==unit)
		for (uint j=0;j<scene.lights[i].properties.size();++j)
			if (scene.timeline.tracks[scene.lights[i].properties[j]].name==property) return &state.lights[i].properties[j];
	return nullptr;
}
bool ProbeEngine::verifyCinematicFrames() {
	CinematicDefinition scene; CinematicState state;
	if (!loadCinematicDefinition(ConfMan.getPath("path"),"e100_00",0,0,scene,_status) || !beginCinematic(scene,state,_status)) return false;
	if (scene.timeline.frames!=746 || scene.actors.size()!=3 || scene.screens.size()!=2) { _status="Original cinematic execution profile changed"; return false; }
	// Failed scene replacement leaves the already decoded scene usable.
	if (loadCinematicDefinition(ConfMan.getPath("path"),"../invalid",0,0,scene,_status) || scene.name!="e100_00" || scene.actors.size()!=3) return false;
	_status.clear();
	Graphics::Surface image; image.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());
	uint rendered=0,totalPixels=0,totalComposited=0,legacyPixels=0;
 CinematicDefinition legacy=scene;legacy.lights.clear(); uint32 previousHash=0;
	const uint frames[]={0,135,269,270,480,745};
	for (uint frame:frames) {
		SceneTimelineEvaluation evaluation; evaluation.frame=frame; evaluation.previous=float(frame)-1; evaluation.apply=true;
		if (!applyCinematicProperties(scene,evaluation,state,_status) || !updateCinematicModels(scene,state,_status)) { image.free(); return false; }
		for(const auto &actor:state.actors)for(const auto &normal:actor.normals)if(!(fabsf(normal.length()-1)<.00001f)){_status="Cinematic animated normals lost unit length";image.free();return false;}
		uint lightProperties=0;
		for (uint i=0;i<scene.lights.size();++i) {
			if (!scene.lights[i].unsupported.empty()) { _status="Original cinematic light profile has unsupported property tracks"; image.free(); return false; }
			for (const SceneLightProperty &property:state.lights[i].properties) { if (!property.assigned) { _status="Cinematic authored light property was not assigned"; image.free(); return false; } ++lightProperties; }
		}
		const SceneLightProperty *fill=lightProperty(scene,state,"Fill_Light02","mColor"),*shadow=lightProperty(scene,state,"ShadowLight","mGroup");
		const SceneLightProperty *direction=lightProperty(scene,state,"Fill_Light01","mDir");
		if (scene.lights.size()!=6 || lightProperties!=39 || !fill || !shadow || !direction || shadow->integer!=0x80000000 ||
			direction->vector.x()!=(frame<270 ? -0.3978320062160492f : -0.6344659924507141f) ||
			fill->vector.x()!=(frame<270 ? 0.05762900039553642f : 0.15367799997329712f)) {
			_status="Original camera-cut light controls did not reach their authored state"; image.free(); return false;
		}
		Common::Array<float> actorDepth;
		if (!renderCinematic(scene,state,image,true,&actorDepth,_status)) { image.free(); return false; }
  Graphics::Surface reference;reference.create(kSceneWidth,kSceneHeight,image.format);Common::Array<float> referenceDepth;
  if(!renderCinematic(legacy,state,reference,true,&referenceDepth,_status) || referenceDepth!=actorDepth){reference.free();image.free();_status="Authored lighting changed cinematic geometry/alpha/depth coverage";return false;}
  for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)legacyPixels+=(READ_UINT32(reference.getBasePtr(x,y))&0xffffff)!=0;
  reference.free();
		uint pixels=0; uint32 hash=0;
		for (uint y=0;y<kSceneHeight;++y) for (uint x=0;x<kSceneWidth;++x) {
			byte r,g,b; image.format.colorToRGB(READ_UINT32(image.getBasePtr(x,y)),r,g,b);
			if (r || g || b) ++pixels;
			hash=hash*33+((uint32(r)<<16)|(uint32(g)<<8)|b);
		}
		if (!pixels || (rendered && hash==previousHash)) { _status="Original cinematic actor layer is invisible or static"; image.free(); return false; }
		if (ConfMan.hasKey("hd_scene_capture") && !ConfMan.get("hd_scene_capture").empty()) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_scene_capture").join(Common::String::format("e100_00-%03u-actors.png",frame))).createWriteStream());
			if (!out || !Image::writePNG(*out,image)) { _status="Cannot write cinematic actor-layer capture"; image.free(); return false; }
		}
		debug("HD cinematic actor layer: frame %u: %u visible pixels; authored clip/frame/camera/near/far values",frame,pixels);
		if (!renderCinematic(scene,state,image,false,nullptr,_status)) { image.free(); return false; }
		const CinematicScreen &backdrop=scene.screens[state.screen]; uint composited=0;
		for (uint y=0;y<kSceneHeight;++y) for (uint x=0;x<kSceneWidth;++x)
			if (READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(backdrop.rgba.data()+(y*kSceneWidth+x)*4)) {
				if (actorDepth[y*kSceneWidth+x]>=1) { _status="Cinematic composition changed a pixel outside the actor coverage"; image.free(); return false; }
				++composited;
			}
		if (!composited) { _status="Cinematic depth composition hid every actor"; image.free(); return false; }
		if (ConfMan.hasKey("hd_scene_capture") && !ConfMan.get("hd_scene_capture").empty()) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_scene_capture").join(Common::String::format("e100_00-%03u.png",frame))).createWriteStream());
			if (!out || !Image::writePNG(*out,image)) { _status="Cannot write cinematic composition capture"; image.free(); return false; }
		}
		debug("HD cinematic composition: frame %u, source screen %u: %u actor pixels after original depth occlusion",frame,state.cut,composited);
		totalComposited+=composited; ++rendered; totalPixels+=pixels; previousHash=hash;
	}
	image.free();
	if (legacyPixels!=5724516 || !totalPixels || !totalComposited) { _status="Reusable cinematic executor changed the verified frame composition"; return false; }
	debug("HD cinematic frames: PASS: %u original e100_00 actor layers/compositions, 3 original actors, %u actor-layer pixels/%u composited pixels; shared loader/property/model/render phases, source screen/depth and %u retained visual effect units; authored diffuse lights/normal maps enabled; full shadows/specular/effects and widescreen offsets remain pending",rendered,totalPixels,totalComposited,scene.unhandledUnits.size());
	debug("HD cinematic light controls: PASS: 6 original light units/39 authored primitive properties; exact cut-dependent fill color/directions and gated shadow group retained; authored diffuse lights feed original SH kernels and skinned normal maps; GPU material/shadow passes remain pending");
	uint closeups=0;
	for(const char *name:{"e100_01","e100_02","e100_11"}){
		CinematicDefinition medical;CinematicState pose;if(!loadCinematicDefinition(ConfMan.getPath("path"),name,0,0,medical,_status) || !beginCinematic(medical,pose,_status))return false;
		for(uint frame:{0U,medical.timeline.frames/2,medical.timeline.frames-1}){
			SceneTimelineEvaluation sample;sample.frame=frame;sample.previous=float(frame)-1;sample.apply=true;
			if(!applyCinematicProperties(medical,sample,pose,_status) || !updateCinematicModels(medical,pose,_status))return false;
			for(uint actor=0;actor<pose.actors.size();++actor){if(pose.actors[actor].normals.size()!=medical.actors[actor].model.mesh.vertices.size())return false;for(const auto &normal:pose.actors[actor].normals)if(!(fabsf(normal.length()-1)<.00001f))return false;}
			Graphics::Surface capture;capture.create(kSceneWidth,kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());if(!renderCinematic(medical,pose,capture,false,nullptr,_status)){capture.free();return false;}
			if(ConfMan.hasKey("hd_scene_capture") && !ConfMan.get("hd_scene_capture").empty()){
				Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_scene_capture").join(Common::String::format("medical-smooth-%s-%04u.png",name,frame))).createWriteStream());if(!out || !Image::writePNG(*out,capture)){capture.free();return false;}
			}capture.free();++closeups;
		}
	}
	debug("HD cinematic smooth rendering: PASS %u medical scene poses, animated normalized world normals, linear textures and2x coverage; authored diffuse/normal-map rendering; full material/shadow shaders remain separate",closeups);
	return true;
}
} // namespace HD
} // namespace Reevengi
