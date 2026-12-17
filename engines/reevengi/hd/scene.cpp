/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/modeluniform.h"
#include "common/endian.h"

namespace Reevengi {
namespace HD {
bool sceneActorInitialParts(const SceneTimeline &scene,uint unit,Common::Array<uint> &groups,Common::String &error) {
	error="Unsupported cinematic body-part setup";
	if (unit>=scene.tracks.size() || scene.tracks[unit].kind!=2 || scene.tracks[unit].hashOrIndex!=0x33304d55) return false;
	// Original AllOff reflection binds 7f2410 with false. PartsDisp's indexed
	// setter 7f23e0 then writes a bit in the actor's 512-part mask. All installed
	// Richard scenes apply this ordered, constant setup at frame zero.
	bool cleared=false,controlled=false,seen[512]={},visible[512]={};
	for (uint i=0;i<scene.tracks.size();++i) {
		const SceneTimelineTrack &track=scene.tracks[i];
		if (track.parentOrSlot!=unit || track.kind<5) continue;
		if (track.kind==15 || track.name=="AllOff") {
			if (cleared || controlled || track.name!="AllOff" || track.kind!=15 || track.propertyType!=28 || track.hashOrIndex ||
			    track.keys.size()!=1 || track.keys[0].frame || track.keys[0].mode!=2 || track.keys[0].value.size()!=4 || READ_LE_UINT32(track.keys[0].value.data())) return false;
			cleared=true;
		} else if (track.name=="PartsDisp") {
			const uint part=track.hashOrIndex;
			if (!cleared || part>=512 || seen[part] || track.kind!=11 || track.propertyType!=3 ||
			    track.keys.size()!=1 || track.keys[0].frame || track.keys[0].mode || track.keys[0].value.size()!=1 || track.keys[0].value[0]>1) return false;
			controlled=true; seen[part]=true; visible[part]=track.keys[0].value[0]!=0;
		}
	}
	Common::Array<uint> selected;
	if (!cleared) selected.push_back(0);
	else for (uint i=0;i<512;++i) if (visible[i]) selected.push_back(i);
	if (selected.empty()) return false;
	groups=selected; error.clear(); return true;
}
bool sceneActorBindings(const SceneTimeline &scene,Common::Array<SceneActorBinding> &actors,Common::String &error) {
	error="Ambiguous or malformed cinematic actor binding";
	Common::Array<SceneActorBinding> result;
	for (uint i=0;i<scene.tracks.size();++i) {
		const SceneTimelineTrack &unit=scene.tracks[i];
		if (unit.kind!=2 || unit.hashOrIndex!=0x33304d55) continue;
		SceneActorBinding actor; actor.unit=i;
		for (uint t=i+1;t<scene.tracks.size();++t) {
			const SceneTimelineTrack &track=scene.tracks[t];
			if (track.parentOrSlot!=i || track.kind<=4) continue;
			uint *destination=nullptr; uint32 resourceType=0;
			if (track.name=="mpModel") { destination=&actor.model; resourceType=0x58a15856; }
			else if (track.name=="mpMotionList") { destination=&actor.motions; resourceType=0x76820d81; }
			else if (track.name=="CapModelId") destination=&actor.capModel;
			if (!destination) continue;
			if (*destination!=~0U || (resourceType ? track.kind!=13 || track.propertyType!=128 : track.kind!=6 || track.propertyType!=6)) return false;
			for (const SceneTimelineKey &key:track.keys) {
				if (key.mode || key.value.size()!=4 || (resourceType && !key.resource.empty() && key.resourceType!=resourceType)) return false;
			}
			*destination=t;
		}
		result.push_back(actor);
	}
	actors=result; error.clear(); return true;
}
SceneActorModelSelection selectSceneActorModel(uint32 capModel,uint32 character,uint32 costume,bool chainPresent) {
	SceneActorModelSelection selection;
	if (capModel==0xff) return selection;
	const char *name;
	if (capModel==0x100) {
		const uint32 variant=character==0 ? costume : 0;
		name=variant==1 ? "08" : variant==2 ? "09" : variant==3 ? "20" : "00";
	} else if (capModel==0x101) {
		const uint32 variant=character==1 ? costume : 0;
		if (variant==3) {
			if (chainPresent) return selection;
			name="21"; selection.createChain=true;
			selection.chain="model\\pl\\pl21\\pl21_chain";
			selection.collision="model\\pl\\pl21\\pl21_col";
		} else name=variant==1 ? "0a" : variant==2 ? "0b" : "01";
	} else name=costume ? "0c" : "03";
	selection.model=Common::String::format("model\\pl\\pl%s\\ep%s",name,name);
	selection.replace=true; return selection;
}
bool loadSceneActorModel(Common::SeekableReadStream &file,const ArcIndex &archive,const Common::String &resource,
		SceneActorModel &model,Common::String &error,const Common::Array<uint> *groups,bool normalMaps) {
	error="Cinematic actor model is missing or duplicated: "+resource;
	uint found=archive.entries().size();
	for (uint i=0;i<archive.entries().size();++i) if (archive.entries()[i].type==0x58a15856 && archive.entries()[i].path==resource) {
		if (found!=archive.entries().size()) return false;
		found=i;
	}
	if (found==archive.entries().size()) return false;
	Common::Array<byte> data; SceneActorModel loaded; loaded.resource=resource;
	if (!archive.readEntry(file,found,data,error) || !decodePlayerMesh(data,loaded.mesh,error,groups) ||
		!decodeSkeleton(data,loaded.bones,error) || !loadModelMaterials(file,archive,resource,loaded.mesh.materialNames,loaded.materials,loaded.textures,error,normalMaps)) {
		error=resource+": "+error; return false;
	}
	model=loaded; error.clear(); return true;
}
static float rootProduct(float a,float b) { volatile float value=a*b; return value; }
static bool rootVector(const Math::Vector3d &v) {
	return v.x()>=-100000000 && v.x()<=100000000 && v.y()>=-100000000 && v.y()<=100000000 && v.z()>=-100000000 && v.z()<=100000000;
}
static bool rootQuaternion(const Math::Vector4d &q) {
	for (uint i=0;i<4;++i) if (!(q.getData()[i]>=-10000 && q.getData()[i]<=10000)) return false;
	return true;
}
static float rootNorm(const Math::Vector4d &q) {
	return (rootProduct(q.w(),q.w())+rootProduct(q.z(),q.z()))+(rootProduct(q.x(),q.x())+rootProduct(q.y(),q.y()));
}
static Math::Vector4d rootMultiply(const Math::Vector4d &a,const Math::Vector4d &b) {
	return Math::Vector4d(
		((rootProduct(a.x(),b.w())+rootProduct(a.w(),b.x()))+rootProduct(a.y(),b.z()))-rootProduct(a.z(),b.y()),
		((rootProduct(a.w(),b.y())+rootProduct(a.y(),b.w()))+rootProduct(a.z(),b.x()))-rootProduct(a.x(),b.z()),
		((rootProduct(a.w(),b.z())+rootProduct(a.z(),b.w()))+rootProduct(a.x(),b.y()))-rootProduct(a.y(),b.x()),
		((rootProduct(a.w(),b.w())-rootProduct(a.x(),b.x()))-rootProduct(a.y(),b.y()))-rootProduct(a.z(),b.z()));
}
// Source coefficient and dot-product ordering; y contribution precedes x.
static Math::Vector3d rootRotate(const Math::Vector4d &q,const Math::Vector3d &v,bool transpose=false) {
	const float x=q.x()+q.x(),y=q.y()+q.y(),z=q.z()+q.z();
	const float matrix[3][3]={
		{1-(rootProduct(z,q.z())+rootProduct(y,q.y())),rootProduct(y,q.x())-rootProduct(z,q.w()),rootProduct(z,q.x())+rootProduct(y,q.w())},
		{rootProduct(y,q.x())+rootProduct(z,q.w()),1-(rootProduct(z,q.z())+rootProduct(x,q.x())),rootProduct(z,q.y())-rootProduct(x,q.w())},
		{rootProduct(z,q.x())-rootProduct(y,q.w()),rootProduct(z,q.y())+rootProduct(x,q.w()),1-(rootProduct(y,q.y())+rootProduct(x,q.x()))}};
	Math::Vector3d result;
	for (uint r=0;r<3;++r) result.getData()[r]=
		(rootProduct(transpose ? matrix[1][r] : matrix[r][1],v.y())+rootProduct(transpose ? matrix[0][r] : matrix[r][0],v.x()))+
		rootProduct(transpose ? matrix[2][r] : matrix[r][2],v.z());
	return result;
}
bool applySceneActorRoot(const Math::Vector3d &position,const Math::Vector4d &rotation,
		SceneActorRoot &root,SceneActorTransform &actor) {
	if (!rootVector(position) || !rootVector(root.previousPosition) || !rootVector(actor.position) || !rootVector(actor.scale) || !rootVector(actor.motionScale) ||
		!rootQuaternion(rotation) || !rootQuaternion(root.previousRotation) || !rootQuaternion(actor.rotation)) return false;
	const float previousNorm=rootNorm(root.previousRotation);
	Math::Vector4d inverse(0,0,0,1);
	if (previousNorm>0) {
		const float reciprocal=1/previousNorm;
		inverse=Math::Vector4d(-rootProduct(root.previousRotation.x(),reciprocal),-rootProduct(root.previousRotation.y(),reciprocal),
			-rootProduct(root.previousRotation.z(),reciprocal),rootProduct(root.previousRotation.w(),reciprocal));
	}
	Math::Vector3d delta=rootRotate(rootMultiply(actor.rotation,inverse),position-root.previousPosition);
	delta=rootRotate(actor.rotation,delta,true);
	for (uint i=0;i<3;++i) delta.getData()[i]=rootProduct(rootProduct(actor.motionScale.getData()[i],actor.scale.getData()[i]),delta.getData()[i]);
	delta=rootRotate(actor.rotation,delta);
	SceneActorTransform next=actor; next.position+=delta;
	next.rotation=rootMultiply(actor.rotation,rootMultiply(inverse,rotation));
	const float norm=rootNorm(next.rotation); if (!(norm>0)) return false;
	const float reciprocal=1/sqrtf(norm);
	for (uint i=0;i<4;++i) next.rotation.getData()[i]=rootProduct(next.rotation.getData()[i],reciprocal);
	if (!rootVector(next.position) || !rootQuaternion(next.rotation)) return false;
	root.previousPosition=position; root.previousRotation=rotation; actor=next; return true;
}
static bool actorRootSamples(const MotionClip &clip,float frame,Math::Vector3d &position,Math::Vector4d &orientation) {
	if (!clip.frames || !(frame>=-100000000 && frame<=100000000)) return false;
	const MotionTrack *translation=nullptr,*rotation=nullptr;
	for (const MotionTrack &track:clip.tracks) {
		if (track.usage==4) { if (translation) return false; translation=&track; }
		if (track.usage==3) { if (rotation) return false; rotation=&track; }
	}
	if ((translation && translation->keys.empty()) || (rotation && rotation->keys.empty())) return false;
	frame=CLIP(frame,0.0f,float(clip.frames-1));
	const Math::Vector4d sampled=translation ? sampleTrack(*translation,frame) : Math::Vector4d();
	const Math::Vector4d sampledRotation=rotation ? sampleTrack(*rotation,frame) : Math::Vector4d(0,0,0,1);
	const Math::Vector3d sampledPosition(sampled.x(),sampled.y(),sampled.z());
	if (!rootVector(sampledPosition) || !rootQuaternion(sampledRotation)) return false;
	position=sampledPosition; orientation=sampledRotation; return true;
}
bool bindSceneActorRoot(const MotionClip &clip,float frame,SceneActorRoot &root) {
	SceneActorRoot bound;
	if (!clip.frames && clip.tracks.empty() && frame>=-100000000 && frame<=100000000) { root=bound; return true; }
	if (!actorRootSamples(clip,frame,bound.previousPosition,bound.previousRotation)) return false;
	root=bound; return true;
}
bool poseSceneActor(const SceneActorModel &model,const MotionClip &clip,float frame,
		SceneActorRoot &root,SceneActorTransform &actor,Common::Array<Math::Vector3d> &vertices,Common::String &error,ModelJointRows *jointRows,Common::Array<Math::Vector3d> *normals,Common::Array<Math::Vector3d> *tangents) {
	error="Unsupported cinematic actor root or world pose";
	const bool nullClip=!clip.frames && clip.tracks.empty();
	Math::Vector3d sampledPosition; Math::Vector4d sampledRotation;
	SceneActorRoot nextRoot=root; SceneActorTransform nextActor=actor;
	if (nullClip) {
		// Source 7fe5d0/7fed20 clears the readers on a null lookup; 801160
		// supplies the original bone bind transforms without root displacement.
		if (!(frame>=-100000000 && frame<=100000000) || !rootVector(actor.position) || !rootVector(actor.scale) || !rootQuaternion(actor.rotation) || !(rootNorm(actor.rotation)>0)) return false;
		nextRoot=SceneActorRoot();
	} else if (!actorRootSamples(clip,frame,sampledPosition,sampledRotation) || !applySceneActorRoot(sampledPosition,sampledRotation,nextRoot,nextActor)) return false;
	Common::Array<Math::Vector3d> pose;
	Common::Array<Math::Matrix4> jointPose; ModelJointRows preparedRows;
	frame=nullClip ? 0 : CLIP(frame,0.0f,float(clip.frames-1));
	if (!posePlayer(model.mesh,model.bones,nullClip ? nullptr : &clip,frame,pose,error,false,(jointRows || normals || tangents) ? &jointPose : nullptr)) return false;
	if (jointRows) {
		if (!model.mesh.streams) { error="Cinematic actor has no original joint-matrix source"; return false; }
		if (!prepareModelJointRows(*model.mesh.streams,jointPose,preparedRows,error)) return false;
	}
	Common::Array<Math::Vector3d> posedNormals;
	if(normals){
		if(!poseNormals(model.mesh,model.bones,jointPose,posedNormals)){error="Invalid cinematic actor normal pose";return false;}
		for(auto &normal:posedNormals){
			for(uint i=0;i<3;++i){const float scale=nextActor.scale.getData()[i];if(!(fabsf(scale)>.000001f && fabsf(scale)<100000000))return false;normal.getData()[i]/=scale;}
			normal=rootRotate(nextActor.rotation,normal);
			if(!rootVector(normal) || !(normal.length()>.000001f))return false;
			normal.normalize();
		}
	}
 Common::Array<Math::Vector3d> posedTangents;
 if(tangents && !model.mesh.tangents.empty()){
  if(!poseDirections(model.mesh,model.bones,jointPose,model.mesh.tangents,posedTangents,true)){error="Invalid cinematic tangent pose";return false;}
  for(auto &t:posedTangents){for(uint i=0;i<3;++i)t.getData()[i]*=nextActor.scale.getData()[i];t=rootRotate(nextActor.rotation,t);if(!rootVector(t))return false;if(t.length()>.000001f)t.normalize();}
 }
	for (Math::Vector3d &point:pose) {
		for (uint i=0;i<3;++i) point.getData()[i]*=nextActor.scale.getData()[i];
		point=rootRotate(nextActor.rotation,point)+nextActor.position;
		if (!rootVector(point)) return false;
	}
	root=nextRoot; actor=nextActor; vertices=pose;
	if (jointRows) *jointRows=preparedRows;
	if (normals) *normals=posedNormals;
 if(tangents)*tangents=posedTangents;
	error.clear(); return true;
}
} // namespace HD
} // namespace Reevengi
