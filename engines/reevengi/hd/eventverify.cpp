/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/timeline.h"
#include "engines/reevengi/hd/subtitle.h"
#include "engines/reevengi/hd/scene.h"
#include "common/config-manager.h"
#include "common/endian.h"
#include "common/debug.h"
#include "common/fs.h"

namespace Reevengi {
namespace HD {

bool ProbeEngine::verifySceneActors() {
	const Common::Path game=ConfMan.getPath("path");
	// Verified original character archives. Archive resolution/precedence for
	// arbitrary event props remains separate; these are not filename guesses.
	const char *names[]={"00","01","02","03","04","06","07","08","09","0a","0b","0c","20","21"};
	Common::Array<SceneActorModel> models;
	uint vertices=0,materials=0,textures=0,nullAlbedos=0;
	for (const char *name:names) {
		Common::File file; ArcIndex archive; SceneActorModel model;
		const Common::String path=Common::String::format("nativePC/arc/pl/ep%s.arc",name);
		const Common::String resource=Common::String::format("model\\pl\\pl%s\\ep%s",name,name);
		if (!file.open(Common::FSNode(game.join(path))) || !archive.load(file,_status) || !loadSceneActorModel(file,archive,resource,model,_status)) return false;
		Common::Array<Math::Vector3d> pose;
		if (!posePlayer(model.mesh,model.bones,nullptr,0,pose,_status) || pose.size()!=model.mesh.vertices.size()) return false;
		vertices+=model.mesh.vertices.size(); materials+=model.materials.size(); textures+=model.textures.size();
		for (const SceneMaterial &material:model.materials) if (material.nullAlbedo) ++nullAlbedos;
		const uint before=model.mesh.vertices.size();
		// Missing dependencies cannot clear the live actor during a failed rebind.
		if (loadSceneActorModel(file,archive,"missing\\actor",model,_status) || model.resource!=resource || model.mesh.vertices.size()!=before) {
			_status="Failed cinematic model replacement changed the existing actor"; return false;
		}
		_status.clear(); model.textures.clear(); model.materials.clear(); models.push_back(model);
	}
	Common::FSList files;
	if (!Common::FSNode(game.join("nativePC/arc/event")).getChildren(files,Common::FSNode::kListFilesOnly)) return false;
	uint scenes=0,actors=0,capModels=0,explicitModels=0,bound=0,clips=0,samples=0,jointRows=0;
	for (const Common::FSNode &node:files) {
		if (!node.getName().hasSuffix(".arc")) continue;
		Common::File file; ArcIndex archive;
		if (!file.open(node) || !archive.load(file,_status)) return false;
		for (uint i=0;i<archive.entries().size();++i) {
			if (archive.entries()[i].type!=0x4c0db839) continue;
			Common::Array<byte> data; SceneTimeline scene; Common::Array<SceneActorBinding> bindings;
			if (!archive.readEntry(file,i,data,_status) || !decodeSceneTimeline(data,scene,_status) || !sceneActorBindings(scene,bindings,_status)) return false;
			++scenes; actors+=bindings.size();
			for (const SceneActorBinding &binding:bindings) {
				Common::String resource;
				if (binding.capModel!=~0U) {
					++capModels; uint32 id=0;
					if (!sceneTimelineUInt(scene.tracks[binding.capModel],0,id)) return false;
					resource=selectSceneActorModel(id,0,0,false).model;
				} else if (binding.model!=~0U) {
					++explicitModels; const SceneTimelineTrack &track=scene.tracks[binding.model]; uint key;
					if (!sceneTimelineKey(track,0,key)) return false;
					resource=track.keys[key].resource;
				}
				const SceneActorModel *model=nullptr;
				for (const SceneActorModel &loaded:models) if (loaded.resource==resource) model=&loaded;
				if (!model || binding.motions==~0U) continue;
				const SceneTimelineTrack &motion=scene.tracks[binding.motions]; uint key;
				if (!sceneTimelineKey(motion,0,key)) return false;
				const SceneTimelineKey &selected=motion.keys[key];
				if (selected.resource.empty()) continue;
				uint found=archive.entries().size();
				for (uint m=0;m<archive.entries().size();++m) if (archive.entries()[m].type==selected.resourceType && archive.entries()[m].path==selected.resource) found=m;
				Common::Array<MotionClip> motions;
				if (found==archive.entries().size() || !archive.readEntry(file,found,data,_status) || !decodeMotions(data,motions,_status)) return false;
				++bound;
				for (const MotionClip &clip:motions) if (clip.frames) {
					++clips;
					for (float frame:{0.0f,(clip.frames-1)*0.5f,float(clip.frames-1)}) {
						Common::Array<Math::Vector3d> pose;
						Common::Array<Math::Matrix4> jointPose; ModelJointRows rows;
						if (!posePlayer(model->mesh,model->bones,&clip,frame,pose,_status,false,&jointPose) || !model->mesh.streams ||
							!prepareModelJointRows(*model->mesh.streams,jointPose,rows,_status)) {
							_status="Cinematic skeleton binding failed: "+node.getName()+" / "+resource+" / "+_status; return false;
						}
						++samples;
						jointRows+=rows.count;
					}
				}
			}
		}
	}
	if (scenes!=183 || actors!=633 || capModels!=254 || explicitModels!=379 || bound!=344 || clips!=927 || samples!=2781 || nullAlbedos!=1) {
		_status="Original cinematic actor binding profile changed"; return false;
	}
	debug("HD scene actors: PASS: %u scenes/%u actor descriptors (%u costume-selected, %u explicit); %u original character/costume models, %u vertices/%u materials/%u albedo images/%u explicit null albedo; %u model-motion bindings/%u clips/%u in-place skeletal samples; root transforms, attachments, lighting/shader defaults, background sync and campaign playback remain pending",scenes,actors,capModels,explicitModels,models.size(),vertices,materials,textures,nullAlbedos,bound,clips,samples);
	debug("HD animated joint rows: PASS: %u rows/%u bytes across %u sampled cinematic poses; unadjusted source inverse-bind matrices and model-space joint transforms prepared; GPU upload and original animation evaluation comparison remain pending",jointRows,jointRows*48,samples);
	return true;
}

bool ProbeEngine::verifyEventMessages() {
	const Common::Path game=ConfMan.getPath("path");
	Common::FSList files;
	if (!Common::FSNode(game.join("nativePC/arc/event")).getChildren(files,Common::FSNode::kListFilesOnly)) {
		_status="Cannot enumerate original event archives"; return false;
	}
	struct Family { Common::String name; Common::Array<GameMessage> messages; };
	Common::Array<Family> families;
	uint resources=0,empty=0,total=0,forced=0,frames=0,maxCut=0;
	uint clockUpdates=0,consumed=0,requested[3]={};
	uint subtitlePrograms=0,subtitleRefused=0,subtitleUpdates=0;
	uint sceneResources=0,sceneTracks=0,sceneKeys=0,sceneBindings=0,localMotions=0,localCameras=0,authoredUpdates=0,authoredRequests=0;
	uint scalarTracks=0,scalarSamples=0,motionClips=0,motionSamples=0,cameraClips=0,zoomClips=0,cameraSamples=0;
	for (const Common::FSNode &node:files) {
		Common::File file; ArcIndex archive;
		if (!node.getName().hasSuffix(".arc")) continue;
		if (!file.open(node) || !archive.load(file,_status)) return false;
		SceneTimeline scene; uint cutTrack=0,sceneCount=0;
		for (uint index=0;index<archive.entries().size();++index) {
			if (archive.entries()[index].type!=0x4c0db839) continue;
			Common::Array<byte> data;
			if (++sceneCount>1 || !archive.readEntry(file,index,data,_status) || !decodeSceneTimeline(data,scene,_status) || !eventCutTrack(scene,cutTrack)) return false;
			++sceneResources; sceneTracks+=scene.tracks.size();
			for (const SceneTimelineTrack &track:scene.tracks) {
				sceneKeys+=track.keys.size();
				if (track.kind==9 && !track.keys.empty()) {
					++scalarTracks;
					for (uint k=0;k<track.keys.size();++k) {
						const float frame=track.keys[k].frame;
						const float positions[]={frame,k+1<track.keys.size() ? (frame+track.keys[k+1].frame)*0.5f : frame};
						for (float position:positions) {
							float value=0; bool applied=false;
							if (!sceneTimelineFloat(track,position,frame-1,value,applied)) { _status="Original scalar scene property cannot be sampled"; return false; }
							++scalarSamples;
						}
					}
				}
				for (const SceneTimelineKey &key:track.keys) {
					if (track.kind!=13 || key.resource.empty()) continue;
					++sceneBindings;
					if (key.resourceType!=0x76820d81 && key.resourceType!=0x39c52040) continue;
					uint found=archive.entries().size();
					for (uint i=0;i<archive.entries().size();++i) if (archive.entries()[i].path==key.resource && archive.entries()[i].type==key.resourceType) found=i;
					if (found==archive.entries().size()) { _status="Authored event camera/motion resource is absent from its event archive"; return false; }
					Common::Array<byte> animation;
					if (!archive.readEntry(file,found,animation,_status)) return false;
					if (key.resourceType==0x76820d81) {
						++localMotions; Common::Array<MotionClip> clips;
						if (!decodeMotions(animation,clips,_status)) return false;
						for (const MotionClip &clip:clips) if (clip.frames) {
							++motionClips;
							for (const MotionTrack &channel:clip.tracks) for (float frame:{0.0f,(clip.frames-1)*0.5f,float(clip.frames-1)}) {
								const Math::Vector4d value=sampleTrack(channel,frame);
								for (uint c=0;c<4;++c) if (!(value.getData()[c]>=-1000000 && value.getData()[c]<=1000000)) { _status="Original event actor animation sampled an invalid value"; return false; }
								++motionSamples;
							}
						}
					} else {
						++localCameras; Common::Array<CameraMotion> clips;
						if (!decodeCameraMotions(animation,clips,_status)) return false;
						for (const CameraMotion &clip:clips) if (clip.frames) {
							++cameraClips; if (clip.fovFormat!=2) ++zoomClips;
							for (float frame:{0.0f,(clip.frames-1)*0.5f,float(clip.frames-1)}) {
								float fov=0; if (!sampleCameraFov(clip,frame,fov)) { _status="Original camera field of view cannot be sampled"; return false; }
								const MotionTrack *channels[]={&clip.position,&clip.target,&clip.rotation};
								for (const MotionTrack *channel:channels) {
									const Math::Vector4d value=sampleTrack(*channel,frame);
									for (uint c=0;c<4;++c) if (!(value.getData()[c]>=-1000000 && value.getData()[c]<=1000000)) { _status="Original event camera sampled an invalid value"; return false; }
								}
								++cameraSamples;
							}
						}
					}
				}
			}
		}
		for (uint index=0;index<archive.entries().size();++index) {
			const ArcEntry &entry=archive.entries()[index];
			if (entry.type!=0x001ad794) continue;
			Common::Array<byte> data; Common::Array<EventMessageCue> cues;
			if (!archive.readEntry(file,index,data,_status) || !decodeEventMessageCues(data,cues,_status)) return false;
			++resources; if (cues.empty()) { ++empty; continue; }
			if (sceneCount!=1) { _status="Original event cues have no matching SDL scene"; return false; }
			const Common::String name=node.getName();
			if (name.size()<9 || name[0]!='e' || name[4]!='_') { _status="Unsupported event message family name"; return false; }
			const Common::String family(name.c_str(),name.c_str()+4);
			uint selected=families.size();
			for (uint f=0;f<families.size();++f) if (families[f].name==family) selected=f;
			if (selected==families.size()) {
				Family loaded; loaded.name=family;
				const Common::String room=Common::String("r")+Common::String(family.c_str()+1);
				const Common::String path="nativePC/arc/id/e_rom/text/eng/mes/mes_"+room+".arc";
				const Common::String resource="id\\e_rom\\common\\text\\eng\\EventMes_"+family+"_eng";
				if (!loadMessages(path.c_str(),resource.c_str(),loaded.messages)) return false;
				families.push_back(loaded);
			}
			for (const EventMessageCue &cue:cues) {
				const GameMessage *message=cue.message>=0 ? findMessageById(families[selected].messages,uint(cue.message)) : nullptr;
				if (!message || message->label.empty() || cue.frame<0) { _status="Original event cue has no matching English message or supported frame"; return false; }
				SubtitleProgram program; Common::String subtitleError;
				if (compileSubtitle(message->text,program,subtitleError)) {
					SubtitleCaption caption; if (!beginSubtitleCaption(program,caption)) return false;
					uint updates=0;
					while (caption.visible && updates<100000) {
						if (!advanceSubtitleCaption(program,1,caption)) { _status="Original subtitle could not advance"; return false; }
						++updates;
					}
					if (caption.visible) { _status="Original automatic subtitle did not finish"; return false; }
					++subtitlePrograms; subtitleUpdates+=updates;
				} else ++subtitleRefused; // Choices/typing-override commands are explicit unsupported profiles.
				++total; if (cue.force) ++forced;
				frames=MAX<uint>(frames,uint(cue.frame)); maxCut=MAX<uint>(maxCut,cue.cut);
			}
			uint lastCut=0; for (const EventMessageCue &cue:cues) lastCut=MAX<uint>(lastCut,cue.cut);
			for (uint mode=0;mode<3;++mode) {
				EventMessageClock clock; if (!beginEventMessages(cues,clock)) return false;
				for (uint cut=0;cut<=lastCut;++cut) {
					uint lastFrame=0,count=0;
					for (const EventMessageCue &cue:cues) if (cue.cut==cut) { lastFrame=MAX<uint>(lastFrame,uint(cue.frame)); ++count; }
					for (uint step=0;step<lastFrame+count+2;++step) {
						const uint before=clock.focus; EventMessageAction action;
						// Explicit timer-unit inputs, not a claimed original tick rate.
						if (!advanceEventMessages(cues,100+cut,1,mode,clock,action)) return false;
						++clockUpdates;
						if (action.consumed) {
							if (before>=cues.size() || clock.focus!=before+1 || action.message!=cues[before].message || clock.cutChanges!=cues[before].cut ||
							    action.requested!=(mode==0 || (mode==1 && cues[before].force))) { _status="Event message clock lost source order, cut count or mode/force gating"; return false; }
							++consumed; if (action.requested) ++requested[mode];
						} else if (clock.focus!=before || action.requested) { _status="Event message clock advanced without a focused cue"; return false; }
					}
				}
				if (clock.focus!=cues.size() || !clock.execute) { _status="Event message clock did not consume original sequence or changed exhausted execute state"; return false; }
				const EventMessageClock exhausted=clock; EventMessageAction action;
				if (!advanceEventMessages(cues,0xffffffff,100,mode,clock,action) || action.consumed || action.requested || clock.timer!=exhausted.timer ||
				    clock.previousCut!=exhausted.previousCut || clock.cutChanges!=exhausted.cutChanges) { _status="Exhausted event message clock ticked or restarted"; return false; }
			}
			EventMessageClock clock; if (!beginEventMessages(cues,clock)) return false;
			SceneTimelineClock sceneClock;
			if (!beginSceneTimeline(scene,sceneClock) || !pauseSceneTimeline(sceneClock,false)) return false;
			for (uint frame=0;frame<=scene.frames;++frame) {
				SceneTimelineEvaluation evaluation;
				if (!advanceSceneTimeline(scene,1,sceneClock,evaluation) || !evaluation.apply || evaluation.frame!=float(frame)) { _status="Original scene clock lost its evaluate-before-advance phase"; return false; }
				uint32 cut;
				if (!sceneTimelineUInt(scene.tracks[cutTrack],evaluation.frame,cut)) { _status="Original scene event-cut track has unsupported control interpolation"; return false; }
				EventMessageAction action;
				if (!advanceEventMessages(cues,cut,1,0,clock,action)) return false;
				++authoredUpdates;
				if (action.requested) {
					if (!action.consumed || !findMessageById(families[selected].messages,uint(action.message))) { _status="Authored scene cut requested an unbound event message"; return false; }
					++authoredRequests;
				}
			}
			if (clock.focus!=cues.size()) { _status="Authored scene cuts failed to consume the original dialogue sequence"; return false; }
		}
	}
	if (resources!=182 || empty!=24 || total!=827 || forced!=8 || families.size()!=37 || frames!=817 || maxCut!=24) {
		_status="Original event message dataset differs from the verified cue/text profile"; return false;
	}
	debug("HD event messages: PASS: all %u resources (%u empty), %u cues, %u force flags, %u English family tables; every message ID resolves; signed fields/source ordering retained; original event-controller inputs, actor/voice playback and campaign cutscene triggers still pending",resources,empty,total,forced,families.size());
	if (subtitlePrograms!=819 || subtitleRefused!=8) { _status="Original automatic subtitle command coverage changed"; return false; }
	debug("HD event subtitle programs: PASS: %u automatic English cue texts compile and finish across %u explicit GUI-unit updates; %u choice/typing-override profiles refuse; cinematic rendering/voices verified separately for e100_00",subtitlePrograms,subtitleUpdates,subtitleRefused);
	if (consumed!=2481 || requested[0]!=827 || requested[1]!=8 || requested[2]) { _status="Original dialogue clock mode profiles changed"; return false; }
	debug("HD event message clock: PASS: %u explicit timer-unit updates over all 158 populated sequences in three modes; %u consumed cues, %u/%u/%u requests, one focused cue per update, cut-change counters and retained exhausted state; actual event-controller step/cuts, presentation, voices and campaign triggers still pending",clockUpdates,consumed,requested[0],requested[1],requested[2]);
	if (sceneResources!=183 || sceneTracks!=31865 || sceneKeys!=52921 || sceneBindings!=1893 || localMotions!=627 || localCameras!=183 || authoredRequests!=827) {
		_status="Original cutscene timeline profile or authored-cut message coverage changed"; return false;
	}
	debug("HD event scene timeline: PASS: %u SDL scenes, %u retained tracks/%u keys/%u resource bindings, %u local actor-motion and %u camera bindings; authored cut tokens drive %u explicit one-unit updates and all %u dialogue requests; full property interpolation/callbacks, wall-clock cadence, rendering, voices and campaign playback still pending",sceneResources,sceneTracks,sceneKeys,sceneBindings,localMotions,localCameras,authoredUpdates,authoredRequests);
	if (scalarTracks!=7574 || cameraClips!=578 || zoomClips!=83 || !motionClips || !motionSamples || !cameraSamples) { _status="Original scene scalar/animation profile changed"; return false; }
	debug("HD event animation clock: PASS: %u scalar tracks/%u samples; %u actor clips/%u channel samples; %u camera clips (%u animated zooms)/%u samples; translated scene clock drives all 827 dialogue requests; explicit source-step inputs, full scene execution/rendering and campaign activation pending",scalarTracks,scalarSamples,motionClips,motionSamples,cameraClips,zoomClips,cameraSamples);
	return true;
}

} // namespace HD
} // namespace Reevengi
