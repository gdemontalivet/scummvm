/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/cinematic.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/roomgeometry.h"
#include "engines/reevengi/hd/sourcebounds.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
static bool field(const SceneTimeline &scene,uint parent,const char *name,uint &index) {
	uint found=scene.tracks.size();
	for (uint i=0;i<scene.tracks.size();++i) if (i!=parent && scene.tracks[i].kind>=5 && scene.tracks[i].parentOrSlot==parent && scene.tracks[i].name==name) {
		if (found!=scene.tracks.size()) return false;
		found=i;
	}
	if (found==scene.tracks.size()) return false;
	index=found; return true;
}
static bool integerTrack(const SceneTimeline &scene,uint index) {
	if (index>=scene.tracks.size()) return false;
	const SceneTimelineTrack &track=scene.tracks[index];
	if (track.keys.empty() || track.keys[0].frame) return false;
	uint32 ignored=0; return sceneTimelineUInt(track,0,ignored);
}
static bool scalarTrack(const SceneTimeline &scene,uint index,bool zeroSpeed=false) {
	if (index>=scene.tracks.size()) return false;
	const SceneTimelineTrack &track=scene.tracks[index];
	if (track.kind!=9 || track.propertyType!=12 || track.keys.empty() || track.keys[0].frame) return false;
	for (const SceneTimelineKey &key:track.keys) if (key.value.size()!=4 ||
		(zeroSpeed && (key.mode==1 || key.mode==4 || READ_LE_FLOAT32(key.value.data())!=0))) return false;
	return true;
}
static bool resource(Common::SeekableReadStream &file,const ArcIndex &archive,const SceneTimeline &scene,uint fieldIndex,
		uint32 type,Common::Array<byte> &data,Common::String &error) {
	if (fieldIndex>=scene.tracks.size()) return false;
	const SceneTimelineTrack &track=scene.tracks[fieldIndex];
	if (track.kind!=13 || track.keys.size()!=1 || track.keys[0].frame || track.keys[0].mode || track.keys[0].resourceType!=type) return false;
	uint found=archive.entries().size();
	for (uint i=0;i<archive.entries().size();++i) if (archive.entries()[i].type==type && archive.entries()[i].path==track.keys[0].resource) {
		if (found!=archive.entries().size()) return false;
		found=i;
	}
	return found<archive.entries().size() && archive.readEntry(file,found,data,error);
}
static bool actorModel(const Common::Path &game,const Common::String &path,SceneActorModel &model,Common::String &error,const Common::Array<uint> &groups) {
	const char *name=strrchr(path.c_str(),'\\');
	if (!name || strlen(++name)!=4 || name[0]!='e' || name[1]!='p') return false;
	for (uint i=2;i<4;++i) if (!((name[i]>='0' && name[i]<='9') || (name[i]>='a' && name[i]<='f'))) return false;
	if (path!=Common::String::format("model\\pl\\pl%s\\%s",name+2,name)) return false;
	Common::File file; ArcIndex archive;
	return file.open(Common::FSNode(game.join(Common::String::format("nativePC/arc/pl/%s.arc",name)))) &&
		archive.load(file,error) && loadSceneActorModel(file,archive,path,model,error,&groups,true);
}
static bool loadDefinition(const Common::Path &game,const Common::String &name,uint character,uint costume,
		CinematicDefinition &scene,Common::String &error) {
	const auto refused=[&](uint line){error+=Common::String::format(" (scene validation %u)",line);return false;};
	error="Unsupported cinematic name or execution controls";
	if (name.size()!=7 || name[0]!='e' || name[4]!='_') return refused(__LINE__);
	for (uint i=1;i<7;++i) if (i!=4 && !((name[i]>='0' && name[i]<='9') || (name[i]>='a' && name[i]<='f'))) return refused(__LINE__);
	Common::File file; ArcIndex archive;
	if (!file.open(Common::FSNode(game.join("nativePC/arc/event/"+name+".arc"))) || !archive.load(file,error)) return refused(__LINE__);
	CinematicDefinition parsed; parsed.name=name; Common::Array<byte> data; uint scenes=0,audio=0,cues=0;
	for (uint i=0;i<archive.entries().size();++i) {
		const ArcEntry &entry=archive.entries()[i];
		if (entry.type==0x4c0db839) {
			if (++scenes>1 || !archive.readEntry(file,i,data,error) || !decodeSceneTimeline(data,parsed.timeline,error)) return refused(__LINE__);
		} else if (entry.type==0x167dbbff && entry.path.hasPrefix("sound\\event\\eng\\")) {
			if (++audio>1 || !archive.readEntry(file,i,data,error) || !decodeEventAudio(data,parsed.audio,error)) return refused(__LINE__);
		} else if (entry.type==0x001ad794) {
			if (++cues>1 || !archive.readEntry(file,i,data,error) || !decodeEventMessageCues(data,parsed.cues,error)) return refused(__LINE__);
		}
	}
	error="Cinematic uses unsupported resource, callback or actor controls: "+name;
	SceneTimeline &timeline=parsed.timeline;
	if (scenes!=1 || audio!=1 || !timeline.frames || !eventCutTrack(timeline,parsed.cutTrack) ||
		!field(timeline,timeline.tracks[parsed.cutTrack].parentOrSlot,"mEventStageNo",parsed.stageTrack) ||
		!field(timeline,timeline.tracks[parsed.cutTrack].parentOrSlot,"mEventRoomNo",parsed.roomTrack) ||
		!integerTrack(timeline,parsed.stageTrack) || !integerTrack(timeline,parsed.roomTrack) || !integerTrack(timeline,parsed.cutTrack)) return refused(__LINE__);
	for(uint i=0;i<timeline.tracks.size();++i){const auto &track=timeline.tracks[i];
		if(track.parentOrSlot!=timeline.tracks[parsed.cutTrack].parentOrSlot || track.name!="mBGBlendRate")continue;
		if(parsed.blendTrack!=~0U || track.kind!=8 || (track.propertyType!=20 && track.propertyType!=21) || track.keys.empty() || track.keys[0].frame)return refused(__LINE__);
		parsed.blendTrack=i;
	}
	uint camera=timeline.tracks.size();
	for (uint i=0;i<timeline.tracks.size();++i) {
		const SceneTimelineTrack &track=timeline.tracks[i];
		if (track.kind==15) {
			if (track.parentOrSlot>=timeline.tracks.size()) return refused(__LINE__);
			const SceneTimelineTrack &owner=timeline.tracks[track.parentOrSlot];
			const bool parts=owner.kind==2 && owner.hashOrIndex==0x33304d55 && track.name=="AllOff";
			// These callbacks belong to the retained visual-effect/haptic units,
			// not room/gameplay controllers. Keep their keys for the eventual FX
			// executor, just as their other authored properties are retained.
			// Gate geometry/motion is a separate, fully evaluated actor binding.
			const bool effect=owner.kind==2 && owner.hashOrIndex==0x0088144b && track.name=="Finish";
			const bool vibration=owner.kind==3 && owner.hashOrIndex==0x42bf83eb && (track.name=="Request" || track.name=="Stop");
			if (!parts) {
				if ((!effect && !vibration) || track.propertyType!=24 || track.hashOrIndex || track.keys.empty()) return refused(__LINE__);
				for (const SceneTimelineKey &key:track.keys) if (key.mode!=2 || key.value.size()!=4) return refused(__LINE__);
				parsed.unhandledUnits.push_back(owner.name+"."+track.name+" (retained callback)");
			}
		}
		if (track.kind!=2) continue;
		if (track.hashOrIndex==0x187a385c) { if (camera!=timeline.tracks.size()) return refused(__LINE__); camera=i; }
		else if (track.hashOrIndex!=0x33304d55) parsed.unhandledUnits.push_back(Common::String::format("%s (%08x)",track.name.c_str(),track.hashOrIndex));
	}
	uint cameraList;
	if (camera==timeline.tracks.size() || !field(timeline,camera,"mpCameraList",cameraList) ||
		!field(timeline,camera,"mCut",parsed.cameraClipTrack) || !integerTrack(timeline,parsed.cameraClipTrack) ||
		!field(timeline,camera,"mFrame",parsed.cameraFrameTrack) || !scalarTrack(timeline,parsed.cameraFrameTrack) ||
		!field(timeline,camera,"mSpeed",parsed.cameraSpeedTrack) || !scalarTrack(timeline,parsed.cameraSpeedTrack,true) ||
		!field(timeline,camera,"mNearPlane",parsed.nearTrack) || !scalarTrack(timeline,parsed.nearTrack) ||
		!field(timeline,camera,"mFarPlane",parsed.farTrack) || !scalarTrack(timeline,parsed.farTrack) ||
		!resource(file,archive,timeline,cameraList,0x39c52040,data,error) || !decodeCameraMotions(data,parsed.cameras,error)) return refused(__LINE__);
	uint views=0;
	for (uint i=0;i<timeline.tracks.size();++i) if (timeline.tracks[i].kind==3 && timeline.tracks[i].hashOrIndex==0x00ea1bfb) {
		uint viewport,reference;
		if (++views>1 || !field(timeline,i,"mViewport",viewport) || timeline.tracks[viewport].kind!=5 || timeline.tracks[viewport].hashOrIndex ||
			!field(timeline,viewport,"mpCamera",reference)) return refused(__LINE__);
		const SceneTimelineTrack &track=timeline.tracks[reference];
		if (track.kind!=12 || track.keys.size()!=1 || track.keys[0].frame || track.keys[0].mode || track.keys[0].value.size()!=4 || READ_LE_UINT32(track.keys[0].value.data())!=camera) return refused(__LINE__);
	}
	if (views!=1) return refused(__LINE__);
	uint cameraParent; if (field(timeline,camera,"mpParent",cameraParent)) return refused(__LINE__);
	Common::Array<SceneActorBinding> bindings;
	if (!sceneActorBindings(timeline,bindings,error) || bindings.empty()) return refused(__LINE__);
	for (const SceneActorBinding &binding:bindings) {
		CinematicActorAsset actor; Common::String path;
		Common::Array<uint> groups;
		if (!sceneActorInitialParts(timeline,binding.unit,groups,error)) return refused(__LINE__);
		if (binding.capModel!=~0U) {
			const SceneTimelineTrack &track=timeline.tracks[binding.capModel]; uint32 id;
			if (track.keys.size()!=1 || !sceneTimelineUInt(track,0,id)) return refused(__LINE__);
			const SceneActorModelSelection selected=selectSceneActorModel(id,character,costume,false);
			if (!selected.replace || selected.createChain) return refused(__LINE__);
			path=selected.model;
		} else if (binding.model!=~0U) {
			const SceneTimelineTrack &track=timeline.tracks[binding.model];
			if (track.keys.size()!=1 || track.keys[0].frame || track.keys[0].mode || track.keys[0].resourceType!=0x58a15856) return refused(__LINE__);
			path=track.keys[0].resource;
		}
		bool embedded=false;
		for (const ArcEntry &entry:archive.entries()) if (entry.path==path && entry.type==0x58a15856) embedded=true;
		if (!(embedded ? loadSceneActorModel(file,archive,path,actor.model,error,&groups,true) : actorModel(game,path,actor.model,error,groups)) ||
		    !resource(file,archive,timeline,binding.motions,0x76820d81,data,error) || !decodeMotions(data,actor.motions,error)) return refused(__LINE__);
		uint slot;
		if (!field(timeline,binding.unit,"mMotion",slot) || timeline.tracks[slot].kind!=5 || timeline.tracks[slot].hashOrIndex ||
			!field(timeline,slot,"mMotionNo",actor.clipTrack) || !integerTrack(timeline,actor.clipTrack) ||
			!field(timeline,slot,"mFrame",actor.frameTrack) || !scalarTrack(timeline,actor.frameTrack) ||
			!field(timeline,slot,"mSpeed",actor.speedTrack) || !scalarTrack(timeline,actor.speedTrack,true)) return refused(__LINE__);
		uint draw;
		if (field(timeline,binding.unit,"Draw",draw)) {
			const SceneTimelineTrack &track=timeline.tracks[draw];
			if (track.kind!=11 || track.propertyType!=3 || track.keys.empty() || track.keys[0].frame) return refused(__LINE__);
			actor.drawTrack=draw;
		}
		uint positionTrack;
  if(field(timeline,binding.unit,"mPos",positionTrack)){
   const auto &track=timeline.tracks[positionTrack];Math::Vector4d value;bool applied=false;
   if(track.kind!=8 || track.propertyType!=20 || track.keys.empty() || track.keys[0].frame || !sceneTimelineVector(track,0,-1,value,applied))return refused(__LINE__);
   actor.positionTrack=positionTrack;
  }
  for (const char *property:{"mAngle","mScale","mpParent"}) { uint unused; if (field(timeline,binding.unit,property,unused)) return refused(__LINE__); }
		parsed.actors.push_back(actor);
	}
	Common::Array<uint32> boundaries; boundaries.push_back(0);
	for (uint index:{parsed.stageTrack,parsed.roomTrack,parsed.cutTrack}) for (const SceneTimelineKey &key:timeline.tracks[index].keys) boundaries.push_back(key.frame);
	for (uint32 frame:boundaries) {
		CinematicScreen screen;
		if (!sceneTimelineUInt(timeline.tracks[parsed.stageTrack],frame,screen.stage) || !sceneTimelineUInt(timeline.tracks[parsed.roomTrack],frame,screen.room) ||
			!sceneTimelineUInt(timeline.tracks[parsed.cutTrack],frame,screen.cut)) return refused(__LINE__);
		bool found=false; for (const CinematicScreen &previous:parsed.screens) if (previous.stage==screen.stage && previous.room==screen.room && previous.cut==screen.cut) found=true;
		if (found) continue;
		Graphics::Surface image;
		if (!loadSceneBackdrop(game,screen.stage,screen.room,screen.cut,image,screen.depth,screen.params,error,&screen.alternateRgba)) return refused(__LINE__);
		screen.rgba.resize(kScenePixels*4); for (uint y=0;y<kSceneHeight;++y) memcpy(screen.rgba.data()+y*kScenePitch,image.getBasePtr(0,y),kScenePitch);
		image.free(); parsed.screens.push_back(screen);
	}
	if (!parsed.cues.empty()) {
		const Common::String family(name.c_str(),name.c_str()+4),room="r"+Common::String(name.c_str()+1,name.c_str()+4);
		Common::File messages; ArcIndex messageArchive;
		if (!messages.open(Common::FSNode(game.join("nativePC/arc/id/e_rom/text/eng/mes/mes_"+room+".arc"))) || !messageArchive.load(messages,error)) return refused(__LINE__);
		const Common::String path="id\\e_rom\\common\\text\\eng\\EventMes_"+family+"_eng"; uint count=0;
		for (uint i=0;i<messageArchive.entries().size();++i) if (messageArchive.entries()[i].path==path && messageArchive.entries()[i].type==0x242bb29a) {
			if (++count>1 || !messageArchive.readEntry(messages,i,data,error) || !decodeMessages(data,parsed.messages,error)) return refused(__LINE__);
		}
		if (count!=1) return refused(__LINE__);
		for (const EventMessageCue &cue:parsed.cues) if (cue.message<0 || !findMessageById(parsed.messages,uint(cue.message))) return refused(__LINE__);
	}
	if (!sceneLightBindings(timeline,parsed.lights)) return refused(__LINE__);
	scene=parsed; error.clear(); return true;
}
bool loadCinematicDefinition(const Common::Path &game,const Common::String &name,uint character,uint costume,
		CinematicDefinition &scene,Common::String &error) {
	if (loadDefinition(game,name,character,costume,scene,error)) return true;
	if (error.empty()) error="Unsupported cinematic resource or control: "+name;
	return false;
}
static bool scalar(const SceneTimeline &scene,uint index,const SceneTimelineEvaluation &evaluation,float &value) {
	if (index>=scene.tracks.size()) return false;
	if (!evaluation.apply) return true;
	bool applied=false; return sceneTimelineFloat(scene.tracks[index],evaluation.frame,evaluation.previous,value,applied);
}
bool applyCinematicProperties(const CinematicDefinition &scene,const SceneTimelineEvaluation &input,CinematicState &state,Common::String &error) {
	error="Unsupported cinematic property evaluation";
	if (scene.actors.empty() || state.name!=scene.name || state.actors.size()!=scene.actors.size() || !(input.frame>=0 && input.frame<=16777215) || !(input.previous>=-16777215 && input.previous<=16777215)) return false;
	for (uint index:{scene.stageTrack,scene.roomTrack,scene.cutTrack,scene.cameraClipTrack,scene.cameraFrameTrack,scene.cameraSpeedTrack,scene.nearTrack,scene.farTrack})
		if (index>=scene.timeline.tracks.size()) return false;
	for (const CinematicActorAsset &actor:scene.actors) for (uint index:{actor.clipTrack,actor.frameTrack,actor.speedTrack}) if (index>=scene.timeline.tracks.size()) return false;
	SceneTimelineEvaluation evaluation=input;
	if (input.quantized) { evaluation.frame=floorf(input.frame); evaluation.previous=floorf(input.previous); }
	CinematicState next=state;
	if(scene.blendTrack!=~0U && evaluation.apply){bool applied=false;if(!sceneTimelineVector(scene.timeline.tracks[scene.blendTrack],evaluation.frame,evaluation.previous,next.backgroundBlend,applied))return false;}

	if (evaluation.apply && (!sceneTimelineUInt(scene.timeline.tracks[scene.stageTrack],evaluation.frame,next.stage) ||
		!sceneTimelineUInt(scene.timeline.tracks[scene.roomTrack],evaluation.frame,next.room) ||
		!sceneTimelineUInt(scene.timeline.tracks[scene.cutTrack],evaluation.frame,next.cut) ||
		!sceneTimelineUInt(scene.timeline.tracks[scene.cameraClipTrack],evaluation.frame,next.cameraClip))) return false;
	if (!scalar(scene.timeline,scene.cameraFrameTrack,evaluation,next.cameraFrame) || !scalar(scene.timeline,scene.cameraSpeedTrack,evaluation,next.cameraSpeed) ||
		!scalar(scene.timeline,scene.nearTrack,evaluation,next.nearPlane) || !scalar(scene.timeline,scene.farTrack,evaluation,next.farPlane) || next.cameraSpeed ||
		!(next.nearPlane>0 && next.farPlane>next.nearPlane)) return false;
	next.screen=scene.screens.size();
	for (uint i=0;i<scene.screens.size();++i) if (scene.screens[i].stage==next.stage && scene.screens[i].room==next.room && scene.screens[i].cut==next.cut) next.screen=i;
	if (next.screen==scene.screens.size()) return false;
	for (uint i=0;i<scene.actors.size();++i) {
		const CinematicActorAsset &asset=scene.actors[i]; CinematicActorPose &actor=next.actors[i]; actor.rebind=false;
		if (evaluation.apply) { if (!sceneTimelineUInt(scene.timeline.tracks[asset.clipTrack],evaluation.frame,actor.clip)) return false; actor.rebind=true; }
		if (!scalar(scene.timeline,asset.frameTrack,evaluation,actor.frame) || !scalar(scene.timeline,asset.speedTrack,evaluation,actor.speed) || actor.speed) return false;
  if(evaluation.apply && asset.positionTrack!=~0U){
   Math::Vector4d value(actor.transform.position.x(),actor.transform.position.y(),actor.transform.position.z(),0);bool applied=false;
   if(asset.positionTrack>=scene.timeline.tracks.size() || !sceneTimelineVector(scene.timeline.tracks[asset.positionTrack],evaluation.frame,evaluation.previous,value,applied))return false;
   if(applied)actor.transform.position=Math::Vector3d(value.x(),value.y(),value.z());
  }
		if (evaluation.apply && asset.drawTrack!=~0U) {
			bool applied=false;
			if (asset.drawTrack>=scene.timeline.tracks.size() || !sceneTimelineBool(scene.timeline.tracks[asset.drawTrack],evaluation.frame,evaluation.previous,actor.visible,applied)) return false;
		}
	}
	if (!applySceneLightProperties(scene.timeline,scene.lights,evaluation,next.lights,error)) return false;
	state=next; error.clear(); return true;
}
bool updateCinematicModels(const CinematicDefinition &scene,CinematicState &state,Common::String &error) {
	error="Unsupported cinematic model/camera update";
	if (state.name!=scene.name || state.actors.size()!=scene.actors.size() || state.cameraClip>=scene.cameras.size()) return false;
	CinematicState next=state;

	if (!sampleMotionCamera(scene.cameras[next.cameraClip],next.cameraFrame,next.camera)) return false;
	for (uint i=0;i<scene.actors.size();++i) {
		const CinematicActorAsset &asset=scene.actors[i]; CinematicActorPose &actor=next.actors[i];
		if (actor.clip>255) { error="Cinematic actor requests an unsupported motion bank"; return false; }
		// Original rMotionList lookup 7ea280 returns null for an empty slot
		// or index beyond the stored table. It does not substitute clip zero.
		const MotionClip empty;
		const MotionClip &clip=actor.clip<asset.motions.size() ? asset.motions[actor.clip] : empty;
		if ((actor.rebind && !bindSceneActorRoot(clip,actor.frame,actor.root)) || !poseSceneActor(asset.model,clip,actor.frame,actor.root,actor.transform,actor.vertices,error,&actor.jointRows,&actor.normals,&actor.tangents)) return false;
		actor.rebind=false;
	}
	state=next; error.clear(); return true;
}
bool beginCinematic(const CinematicDefinition &scene,CinematicState &state,Common::String &error) {
	CinematicState next; next.name=scene.name; next.actors.resize(scene.actors.size());
	next.lights.resize(scene.lights.size());
	for (uint i=0;i<scene.lights.size();++i) next.lights[i].properties.resize(scene.lights[i].properties.size());
	SceneTimelineEvaluation evaluation; evaluation.frame=0; evaluation.previous=-1; evaluation.apply=true; evaluation.quantized=(scene.timeline.frameMode&1)!=0;
	if (!applyCinematicProperties(scene,evaluation,next,error) || !updateCinematicModels(scene,next,error)) return false;
	state=next; error.clear(); return true;
}
bool cinematicDiffuseLighting(const CinematicDefinition &scene,const CinematicState &state,RoomDiffuseLighting &lighting,Common::String &error){
 if(scene.lights.size()!=state.lights.size()){error="Invalid cinematic light binding coverage";return false;}
 RoomGeometryScene resolved;resolved.lights.resize(1);
 for(uint i=0;i<scene.lights.size();++i){const auto &b=scene.lights[i];
  if(b.unit>=scene.timeline.tracks.size() || b.properties.size()!=state.lights[i].properties.size()){error="Invalid cinematic light property coverage";return false;}
  RoomGeometryLight light;light.unit=b.unit;light.kind=scene.timeline.tracks[b.unit].hashOrIndex;
  for(uint j=0;j<b.properties.size();++j){const uint index=b.properties[j];if(index>=scene.timeline.tracks.size())return false;
   const auto &p=state.lights[i].properties[j];if(!p.assigned)continue;const auto &name=scene.timeline.tracks[index].name;const Math::Vector3d v(p.vector.x(),p.vector.y(),p.vector.z());
   if(name=="Draw")light.enabled=p.boolean;else if(name=="mGroup")light.group=p.integer;
   else if(name=="mColor")light.color=v;else if(name=="mRevColor")light.reverse=v;else if(name=="mDir")light.direction=v;else if(name=="mPos")light.position=v;
   else if(name=="mStart")light.start=p.scalar;else if(name=="mEnd")light.end=p.scalar;else if(name=="mCone")light.cone=p.scalar;else if(name=="mSpread")light.spread=p.scalar;
  }
  for(uint index:b.unsupported)if(index<scene.timeline.tracks.size() && scene.timeline.tracks[index].name=="mpParent"){error="Cinematic parented light requires its original attachment host";return false;}
  resolved.lights[0].push_back(light);
 }
 return prepareRoomDiffuseLighting(resolved,0,0x13,lighting,error);
}
bool cinematicActorLighting(const CinematicActorAsset &asset,const CinematicActorPose &pose,const RoomDiffuseLighting &sceneLight,RoomDiffuseLighting &lighting,Common::String &error){
 RoomDiffuseLighting result=sceneLight;
 if(!result.points.empty()){
  SourceModelBounds model;SourceActorWorldState world;
  if(!asset.model.mesh.streams || !decodeSourceModelBounds210(asset.model.mesh.streams->metadata,model,error))return false;
  for(uint i=0;i<3;++i){world.position[i]=pose.transform.position.getData()[i];world.scale[i]=pose.transform.scale.getData()[i];}
  for(uint i=0;i<4;++i)world.quaternion[i]=pose.transform.rotation.getData()[i];
  if(!sourceLocalMatrix78DFE0(world,error) || !sourceModelWorld7F41D0(world,nullptr,0,&model,error))return false;
  // Original897F30/8980B0 sample the actor's full resource sphere. The
  // ambient coefficients are draw constants, not work repeated per pixel.
  for(const auto &light:result.points){ShaderSHCoefficients sh;
   const bool valid=light.kind==0x6a2ec243 ? prepareSpotSH(light.position.getData(),light.direction.getData(),light.color.getData(),light.start,light.end,light.cone,light.spread,world.boundsCache,sh,error):
    preparePointSH(light.position.getData(),light.color.getData(),light.start,light.end,world.boundsCache,sh,error);
   if(!valid)return false;
   for(uint c=0;c<3;++c)for(uint k=0;k<9;++k)result.ambient.channel[c][k]+=sh.channel[c][k];
  }
  result.points.clear();
 }
 lighting=result;error.clear();return true;
}
bool renderCinematic(const CinematicDefinition &scene,const CinematicState &state,Graphics::Surface &image,
		bool actorsOnly,Common::Array<float> *publishedDepth,Common::String &error) {
	error="Invalid cinematic render state";
	if (image.w!=int(kSceneWidth) || image.h!=int(kSceneHeight) || image.format!=Graphics::PixelFormat::createFormatRGBA32() || !image.getPixels() ||
		state.name!=scene.name || state.screen>=scene.screens.size() || state.actors.size()!=scene.actors.size() ||
		!(state.nearPlane>0 && state.farPlane>state.nearPlane) || !(state.camera.fovY>0 && state.camera.fovY<180)) return false;
	const CinematicScreen &screen=scene.screens[state.screen];
	if (screen.rgba.size()!=kScenePixels*4 || screen.depth.size()!=kScenePixels) return false;
	for (uint i=0;i<scene.actors.size();++i) if (state.actors[i].visible && (state.actors[i].vertices.size()!=scene.actors[i].model.mesh.vertices.size() || state.actors[i].normals.size()!=state.actors[i].vertices.size())) return false;
	RoomDiffuseLighting lighting;if(!scene.lights.empty() && !cinematicDiffuseLighting(scene,state,lighting,error))return false;
	Common::Array<float> depth;
	if (actorsOnly) { image.fillRect(image.getRect(),image.format.RGBToColor(0,0,0)); depth.resize(kScenePixels); for (float &value:depth) value=1; }
	else {
		for (uint y=0;y<kSceneHeight;++y) memcpy(image.getBasePtr(0,y),screen.rgba.data()+y*kScenePitch,kScenePitch);
		depth=screen.depth;
		if(!screen.alternateRgba.empty()) {
			const float red=CLIP(state.backgroundBlend.x(),0.f,1.f),green=CLIP(state.backgroundBlend.y(),0.f,1.f),blue=CLIP(state.backgroundBlend.z(),0.f,1.f);
			if (red > 0.f || green > 0.f || blue > 0.f) {
				for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x){
					byte r,g,b,ar,ag,ab;
					image.format.colorToRGB(READ_UINT32(image.getBasePtr(x,y)),r,g,b);
					image.format.colorToRGB(READ_UINT32(screen.alternateRgba.data()+(y*kSceneWidth+x)*4),ar,ag,ab);
					WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor(byte(r+(ar-r)*red),byte(g+(ag-g)*green),byte(b+(ab-b)*blue)));
				}
			}
		}
	}
	// Render smooth animated normals and linear-filtered textures directly at
	// native 1920x1440 resolution.
	RoomProjection projection(state.camera,image.w,image.h,state.nearPlane,state.farPlane);projection.setLinearSampling(true);
	for (uint i=0;i<scene.actors.size();++i) if (state.actors[i].visible){
		RoomDiffuseLighting actorLighting;if(!scene.lights.empty() && !cinematicActorLighting(scene.actors[i],state.actors[i],lighting,actorLighting,error))return false;
		drawPlayer(image,scene.actors[i].model.mesh,projection,Math::Vector3d(),0,depth,
			&scene.actors[i].model.materials,&scene.actors[i].model.textures,&state.actors[i].vertices,nullptr,&state.actors[i].normals,nullptr,0,scene.lights.empty() ? nullptr:&actorLighting,&state.actors[i].tangents);
	}
	if (publishedDepth) *publishedDepth = depth;
	error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
