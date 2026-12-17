/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifdef MACOSX
#include <pthread.h>
#endif
#include "engines/reevengi/hd/roomgeometry.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/lightuniform.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
static bool geometryResource(Common::SeekableReadStream &file,const ArcIndex &archive,const Common::String &name,uint32 type,Common::Array<byte> &data,Common::String &error){
	uint found=archive.entries().size();
	for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==name && archive.entries()[i].type==type){if(found!=archive.entries().size()){error="Duplicate room geometry resource: "+name;return false;}found=i;}
	if(found==archive.entries().size()){error="Room geometry resource absent: "+name;return false;}
	return archive.readEntry(file,found,data,error);
}
// Source7caeb0 selects a base-track key by camera ordinal (clamped),
// then evaluates every light at that key's authored frame.
bool decodeRoomLights(const SceneTimeline &timeline,uint cuts,Common::Array<Common::Array<RoomGeometryLight>> &result,Common::String &error){
	if(!cuts || cuts>256){error="Invalid room light camera profile";return false;}
	Common::Array<SceneLightBinding> lightBindings;if(!sceneLightBindings(timeline,lightBindings)){error="Invalid room light bindings";return false;}
	if(lightBindings.empty()){result.clear();error.clear();return true;}
	if(timeline.baseTrack>=timeline.tracks.size() || timeline.tracks[timeline.baseTrack].keys.empty()){error="Original room light camera-key track is absent";return false;}
	const auto &cameraKeys=timeline.tracks[timeline.baseTrack].keys;
	Common::Array<Common::Array<RoomGeometryLight>> lights;lights.resize(cuts);
	for(uint cut=0;cut<cuts;++cut){
		const uint frame=cameraKeys[MIN<uint>(cut,cameraKeys.size()-1)].frame;
		Common::Array<SceneLightValues> values;values.resize(lightBindings.size());for(uint i=0;i<values.size();++i)values[i].properties.resize(lightBindings[i].properties.size());
		SceneTimelineEvaluation evaluation;evaluation.apply=true;evaluation.frame=frame;evaluation.previous=-1;
		if(!applySceneLightProperties(timeline,lightBindings,evaluation,values,error))return false;
		for(uint i=0;i<lightBindings.size();++i){const auto &binding=lightBindings[i];RoomGeometryLight light;light.unit=binding.unit;light.kind=timeline.tracks[binding.unit].hashOrIndex;
			for(uint j=0;j<binding.properties.size();++j){const auto &track=timeline.tracks[binding.properties[j]];const auto &value=values[i].properties[j];if(!value.assigned)continue;
				const Math::Vector3d vector(value.vector.x(),value.vector.y(),value.vector.z());
				if(track.name=="Draw")light.enabled=value.boolean;else if(track.name=="mGroup")light.group=value.integer;
				else if(track.name=="mColor")light.color=vector;else if(track.name=="mRevColor")light.reverse=vector;else if(track.name=="mDir")light.direction=vector;else if(track.name=="mPos")light.position=vector;
				else if(track.name=="mStart")light.start=value.scalar;else if(track.name=="mEnd")light.end=value.scalar;else if(track.name=="mParentNo")light.parentBone=value.integer;
				else if(track.name=="ShadowGroup0"){light.shadowWeight[0]=value.scalar;light.shadowAssigned|=1;}
				else if(track.name=="ShadowGroup1"){light.shadowWeight[1]=value.scalar;light.shadowAssigned|=2;}
				else if(track.name=="mCone")light.cone=value.scalar;else if(track.name=="mSpread")light.spread=value.scalar;
			}
			for(uint index:binding.unsupported){const auto &track=timeline.tracks[index];if(track.name!="mpParent")continue;uint key;
				if(track.kind!=12 || !sceneTimelineKey(track,frame,key) || track.keys[key].value.size()!=4 || track.keys[key].mode){error="Unsupported original light parent";return false;}
				light.parentUnit=READ_LE_UINT32(track.keys[key].value.data());
			}
			lights[cut].push_back(light);
		}
	}
	result=lights;error.clear();return true;
}
bool loadRoomGeometry(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,uint cuts,RoomGeometryScene &scene,Common::String &error,const ProgressState *progress){
	RoomGeometryScene next;const bool crypt=stage==1 && room==0x0b,forest=stage==3 && room==0x11;
	// This profile needs full 3D scenery; other zero-layer rooms still require
	// their own resource/control validation before sharing this executor.
	if((stage!=1 || room!=0x12) && !crypt && !forest){
		const Common::String name=Common::String::format("scheduler\\filter\\r%u%02x",stage,room);
		for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==name && archive.entries()[i].type==0x4c0db839){
			Common::Array<byte> bytes;SceneTimeline timeline;
			if(!archive.readEntry(file,i,bytes,error) || !decodeSceneTimeline(bytes,timeline,error) || !decodeRoomLights(timeline,cuts,next.lights,error) || !decodeRoomShadows(timeline,cuts,next.shadows,error))return false;
			break;
		}
		if(!appendRoomDoorGeometry(file,archive,stage,room,cuts,progress,next,error))return false;
		scene=next;error.clear();return true;
	}
	Common::Array<byte> bytes;SceneTimeline timeline;
	if((!crypt && !forest && cuts!=8) || (forest && cuts!=17)){error="Original scenery camera profile differs";return false;}
 const Common::String profile=crypt ? "r10b" : forest ? "r311" : "r112";
	if(!geometryResource(file,archive,"scheduler\\bo\\"+profile,0x4c0db839,bytes,error) || !decodeSceneTimeline(bytes,timeline,error))return false;
	Common::Array<SceneActorBinding> bindings;if(!sceneActorBindings(timeline,bindings,error))return false;
	Common::Array<SceneLightBinding> lightBindings;if(!sceneLightBindings(timeline,lightBindings))return false;
	if(!crypt && !forest && lightBindings.size()!=7){error="r112 requires seven original light units";return false;}
	if(crypt || forest){Common::Array<byte> filter;SceneTimeline lights;
  if(!geometryResource(file,archive,"scheduler\\filter\\"+profile,0x4c0db839,filter,error) || !decodeSceneTimeline(filter,lights,error) || !decodeRoomLights(lights,cuts,next.lights,error) || !decodeRoomShadows(lights,cuts,next.shadows,error))return false;
 }else if(!decodeRoomLights(timeline,cuts,next.lights,error) || !decodeRoomShadows(timeline,cuts,next.shadows,error))return false;
	if(bindings.size()!=(crypt ? 7U : forest ? 50U : 9U)){error=profile+" scenery binding count differs";return false;}
	const auto reject=[&]()->bool{if(error.empty())error="Unsupported or malformed original "+profile+" scenery control";return false;};
	for(const SceneActorBinding &binding:bindings){
		if(binding.model==~0U || binding.capModel!=~0U)return reject();
		const SceneTimelineTrack &modelTrack=timeline.tracks[binding.model];
		if(modelTrack.keys.size()!=1 || modelTrack.keys[0].frame || modelTrack.keys[0].mode || modelTrack.keys[0].resourceType!=0x58a15856)return reject();
		const Common::String name=modelTrack.keys[0].resource;
		if(!name.hasPrefix("model\\bo\\"+profile+"\\"+profile+"_") || !geometryResource(file,archive,name,0x58a15856,bytes,error))return reject();
		if(bytes.size()<132)return reject();
		const Common::Array<byte> modelBytes=bytes;RoomGeometryObject object;object.unit=binding.unit;
		if(binding.motions!=~0U){
			const SceneTimelineTrack &track=timeline.tracks[binding.motions];
			if(track.keys.size()!=1 || track.keys[0].frame || track.keys[0].mode || track.keys[0].resourceType!=0x76820d81 ||
			   !geometryResource(file,archive,track.keys[0].resource,0x76820d81,bytes,error) || !decodeMotions(bytes,object.motions,error))return reject();
		}
		const uint records=READ_LE_UINT16(modelBytes.data()+8),offset=READ_LE_UINT32(modelBytes.data()+48);
		if(uint64(offset)+records*48>modelBytes.size())return reject();
		Common::Array<uint> available;
		for(uint i=0;i<records;++i){const uint group=READ_LE_UINT32(modelBytes.data()+offset+i*48+4)&4095;if(group>=512)return reject();bool known=false;for(uint g:available)known |= g==group;if(!known)available.push_back(group);}
		for(uint cut=0;cut<cuts;++cut){
			RoomGeometryView view;bool visible=true;Common::Array<uint> groups;bool enabled[512];for(bool &value:enabled)value=true;
			for(uint t=0;t<timeline.tracks.size();++t){
				const SceneTimelineTrack &track=timeline.tracks[t];
				if(track.parentOrSlot==binding.unit && track.name=="Draw"){
					bool applied=false;if(!sceneTimelineBool(track,cut,-1,visible,applied) || !applied)return reject();
				}else if(track.parentOrSlot==binding.unit && track.name=="PartsDisp"){
					bool applied=false;if(track.hashOrIndex>=512 || !sceneTimelineBool(track,cut,-1,enabled[track.hashOrIndex],applied) || !applied)return reject();
				}else if(track.parentOrSlot==binding.unit && track.name=="mLightGroup"){
					if(!sceneTimelineUInt(track,cut,view.lightGroup))return reject();
				}else if(track.name=="mMotionNo" && track.parentOrSlot<timeline.tracks.size() && timeline.tracks[track.parentOrSlot].kind==5 && timeline.tracks[track.parentOrSlot].parentOrSlot==binding.unit){
					if(!sceneTimelineUInt(track,cut,view.motion))return reject();
				}else if(!track.keys.empty() && track.parentOrSlot==binding.unit && (track.name=="mPos" || track.name=="mAngle" || track.name=="mScale" || track.name=="mpParent" || track.kind==15)){
					error="Unsupported room geometry transform/callback";return reject();
				}
			}
			for(uint group:available)if(enabled[group])groups.push_back(group);
			if(visible && !groups.empty()){
				view.model=Common::SharedPtr<SceneActorModel>(new SceneActorModel());view.model->resource=name;
				if(!decodePlayerMesh(modelBytes,view.model->mesh,error,&groups))return reject();
    // Source Common mask1 excludes the interleaved shadow bridge batches.
    // They are geometry for a separate pass, not opaque forest scenery.
    if(forest && !selectMeshDrawPass(view.model->mesh,1,1,error))return reject();
				if(READ_LE_UINT16(modelBytes.data()+6) && !decodeSkeleton(modelBytes,view.model->bones,error))return reject();
				if(object.materials.empty() && !loadModelMaterials(file,archive,name,view.model->mesh.materialNames,object.materials,object.textures,error,true))return reject();
				if(!object.motions.empty() && (view.motion>=object.motions.size() || !object.motions[view.motion].frames))return reject();
			}
			object.views.push_back(view);
		}
		next.objects.push_back(object);
	}
	next.loaded=true;scene=next;error.clear();return true;
}
bool prepareRoomDiffuseLighting(const RoomGeometryScene &scene,uint cut,uint32 group,RoomDiffuseLighting &lighting,Common::String &error,bool retainSpecular){
	if(cut>=scene.lights.size()){error="Invalid original room lighting sample";return false;}
	Common::Array<RoomGeometryLight> lights=scene.lights[cut];
	for(RoomGeometryLight &light:lights){
		if(!light.enabled || !(light.group&group) || !light.parentUnit)continue;
		bool found=false;
		for(const auto &object:scene.objects)if(object.unit==light.parentUnit){
			const RoomGeometryView *view=nullptr;for(const auto &candidate:object.views)if(candidate.model){view=&candidate;break;}
			if(!view || cut>=object.views.size()){error="Original room light parent model view is absent";return false;}
			uint bone=view->model->bones.size();for(uint i=0;i<view->model->bones.size();++i)if(view->model->bones[i].animationId==light.parentBone){bone=i;break;}
			if(bone==view->model->bones.size()){error="Original room light parent animation ID is absent";return false;}
			const MotionClip *clip=object.motions.empty() ? nullptr : &object.motions[object.views[cut].motion];
			Common::Array<Math::Vector3d> discarded;Common::Array<Math::Matrix4> bones;
			if(!posePlayer(view->model->mesh,view->model->bones,clip,clip ? playbackFrame(*clip,scene.frame) : 0,discarded,error,false,&bones))return false;
			bones[bone].transform(&light.position,true);found=true;break;
		}
		if(!found){error="Original room light parent model is absent";return false;}
	}
	RoomDiffuseLighting result;
	if(retainSpecular)for(const auto &light:lights)if(light.enabled && (light.group&group) && light.kind!=0x60c10879)result.specular.push_back(light);
	ShaderSHCoefficients &ambient=result.ambient;
	for(const auto &light:lights)if(light.enabled && (light.group&group) && light.kind!=0x49a43f8e && light.kind!=0x6a2ec243){ShaderSHCoefficients sh;
		const bool ok=light.kind==0x60c10879 ? prepareHemisphereSH(light.direction.getData(),light.color.getData(),light.reverse.getData(),sh,error) : prepareDirectionalSH(light.direction.getData(),light.color.getData(),sh,error);
		if(!ok)return false;for(uint c=0;c<3;++c)for(uint k=0;k<9;++k)ambient.channel[c][k]+=sh.channel[c][k];
	}
	for(const auto &light:lights)if(light.enabled && (light.group&group) && (light.kind==0x49a43f8e || light.kind==0x6a2ec243)){
		// Validate once, including falloff bounds, before publishing the draw.
		ShaderSHCoefficients checked;const float sample[]={0,0,0,0};
		const bool ok=light.kind==0x6a2ec243 ? prepareSpotSH(light.position.getData(),light.direction.getData(),light.color.getData(),light.start,light.end,light.cone,light.spread,sample,checked,error) :
			preparePointSH(light.position.getData(),light.color.getData(),light.start,light.end,sample,checked,error);
		if(!ok)return false;
		result.points.push_back(light);
	}
	lighting=result;error.clear();return true;
}
Math::Vector3d sampleRoomDiffuseLighting(const RoomDiffuseLighting &lighting,const Math::Vector3d &position,const Math::Vector3d &normal){
	if(lighting.points.empty()){float rgb[3];evaluateDiffuseSH(lighting.ambient,normal.getData(),rgb);return Math::Vector3d(rgb);}
	ShaderSHCoefficients sh=lighting.ambient;const float sample[]={position.x(),position.y(),position.z(),0};
	Common::String error;
	for(const auto &light:lighting.points){ShaderSHCoefficients point;
		if(light.kind==0x6a2ec243)prepareSpotSH(light.position.getData(),light.direction.getData(),light.color.getData(),light.start,light.end,light.cone,light.spread,sample,point,error);
		else preparePointSH(light.position.getData(),light.color.getData(),light.start,light.end,sample,point,error);
		for(uint c=0;c<3;++c)for(uint k=0;k<9;++k)sh.channel[c][k]+=point.channel[c][k];
	}
	float rgb[3];evaluateDiffuseSH(sh,normal.getData(),rgb);return Math::Vector3d(rgb);
}
bool roomGeometryVertexLighting(const RoomGeometryScene &scene,uint cut,const Common::Array<Math::Vector3d> &positions,
		const Common::Array<Math::Vector3d> &normals,uint32 group,Common::Array<Math::Vector3d> &colors,Common::String &error){
	if(positions.size()!=normals.size()){error="Invalid original room lighting sample";return false;}
	RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(scene,cut,group,lighting,error))return false;
	if(!lighting.points.empty())for(const auto &position:positions)for(uint axis=0;axis<3;++axis){
		const float value=position.getData()[axis];if(!(value>=-1000000 && value<=1000000)){error="Invalid original room lighting sample";return false;}
	}
	Common::Array<Math::Vector3d> result;result.reserve(positions.size());
	for(uint i=0;i<positions.size();++i)result.push_back(sampleRoomDiffuseLighting(lighting,positions[i],normals[i]));
	colors=result;error.clear();return true;
}

struct RoomGeometryDraw {
	const SceneActorModel *model=nullptr;
	const Common::Array<SceneMaterial> *materials=nullptr;
	const Common::Array<SceneTexture> *textures=nullptr;
	Common::Array<Math::Vector3d> pose,normals,tangents;
	RoomDiffuseLighting lighting;
	Math::Vector3d position;
	float yaw=0;
	bool posed=false,explicitTangents=true;
};
struct RoomGeometryRasterJob {
	const Common::Array<RoomGeometryDraw> *draws=nullptr;
	Graphics::Surface *image=nullptr;
	const RoomProjection *projection=nullptr;
	Common::Array<float> *depth=nullptr;
	const ActorFlash *flash=nullptr;
	uint firstRow=0,endRow=0,rowStride=1;
};
static void *rasterRoomGeometryBand(void *opaque){
	const auto &job=*static_cast<RoomGeometryRasterJob *>(opaque);
	for(const auto &draw:*job.draws)drawPlayer(*job.image,draw.model->mesh,*job.projection,draw.position,draw.yaw,*job.depth,
		draw.materials,draw.textures,draw.posed ? &draw.pose : nullptr,job.flash,&draw.normals,nullptr,0,&draw.lighting,draw.explicitTangents ? &draw.tangents : nullptr,job.firstRow,job.endRow,job.rowStride);
	return nullptr;
}
static void rasterRoomGeometryDraws(const Common::Array<RoomGeometryDraw>&draws,Graphics::Surface&image,const RoomProjection&projection,Common::Array<float>&depth,const ActorFlash*flash,uint rasterWorkers){
	RoomGeometryRasterJob jobs[6];uint workers=1;
#ifdef MACOSX
	workers=CLIP<uint>(rasterWorkers,1,6);
#endif
	// Interleave disjoint rows: a dense foreground tree or a near statue
	// must not leave five workers idle while one screen band does all work.
	for(uint i=0;i<workers;++i){auto &job=jobs[i];job.draws=&draws;job.image=&image;job.projection=&projection;job.depth=&depth;job.flash=flash;job.firstRow=i;job.endRow=image.h;job.rowStride=workers;}
#ifdef MACOSX
	pthread_t threads[5];bool started[5]={};
	for(uint i=1;i<workers;++i)started[i-1]=pthread_create(&threads[i-1],nullptr,rasterRoomGeometryBand,&jobs[i])==0;
	rasterRoomGeometryBand(&jobs[0]);
	for(uint i=1;i<workers;++i){if(started[i-1])pthread_join(threads[i-1],nullptr);else rasterRoomGeometryBand(&jobs[i]);}
#else
	rasterRoomGeometryBand(&jobs[0]);
#endif
}
void drawRoomModelBanded(Graphics::Surface&image,const SceneActorModel&model,const RoomProjection&projection,const Math::Vector3d&position,float yaw,Common::Array<float>&depth,const Common::Array<Math::Vector3d>&pose,const Common::Array<Math::Vector3d>&normals,const RoomDiffuseLighting&lighting,const ActorFlash&flash,uint rasterWorkers){
	RoomGeometryDraw draw;draw.model=&model;draw.materials=&model.materials;draw.textures=&model.textures;draw.position=position;draw.yaw=yaw;draw.pose=pose;draw.normals=normals;draw.lighting=lighting;draw.posed=true;draw.explicitTangents=false;
	Common::Array<RoomGeometryDraw> draws;draws.push_back(draw);rasterRoomGeometryDraws(draws,image,projection,depth,&flash,rasterWorkers);
}
bool renderRoomGeometry(const RoomGeometryScene &scene,uint cut,bool animated,Graphics::Surface &image,const RoomProjection &projection,Common::Array<float> &depth,Common::String &error,const ActorFlash *flash,uint rasterWorkers){
	if(!scene.loaded)return false;
	Common::Array<RoomGeometryDraw> draws;
	for(const RoomGeometryObject &object:scene.objects){
		if(cut>=object.views.size())return false;
		const RoomGeometryView &view=object.views[cut];if(!view.model || (object.doorSource ? object.dynamicDoor : !object.motions.empty())!=animated)continue;
		RoomGeometryDraw draw;draw.model=view.model.get();draw.materials=&object.materials;draw.textures=&object.textures;draw.posed=animated && !object.doorSource;
		auto &pose=draw.pose;auto &normals=draw.normals;auto &tangents=draw.tangents;normals=view.model->mesh.normals;tangents=view.model->mesh.tangents;
		if(animated && !object.doorSource){const MotionClip &clip=object.motions[view.motion];const float frame=playbackFrame(clip,scene.frame);SceneActorRoot root;SceneActorTransform transform;
			if(!bindSceneActorRoot(clip,0,root) || !poseSceneActor(*view.model,clip,frame,root,transform,pose,error))return false;
			Common::Array<Math::Vector3d> discarded;Common::Array<Math::Matrix4> bones;if(!posePlayer(view.model->mesh,view.model->bones,&clip,frame,discarded,error,false,&bones) || !poseNormals(view.model->mesh,view.model->bones,bones,normals))return false;
			SceneMesh tangentMesh=view.model->mesh;tangentMesh.normals=tangents;
			// Bridge records have no tangent attribute. Keep those vertices on
			// the geometric normal path, without rejecting their valid animation.
			for(uint i=0;i<tangentMesh.normals.size();++i)if(!view.model->mesh.tangentSigns[i])tangentMesh.normals[i]=view.model->mesh.normals[i];
			if(!poseNormals(tangentMesh,view.model->bones,bones,tangents))return false;
			for(uint i=0;i<tangents.size();++i)if(!view.model->mesh.tangentSigns[i])tangents[i]=Math::Vector3d();}
		if(!prepareRoomDiffuseLighting(scene,cut,view.lightGroup,draw.lighting,error))return false;
		draws.push_back(draw);
	}
	rasterRoomGeometryDraws(draws,image,projection,depth,flash,rasterWorkers);
	return true;
}
bool renderRoomGeometryBackdrop(const RoomGeometryScene &scene,uint cut,const RoomCamera &camera,Graphics::Surface &image,Common::Array<float> &depth,Common::String &error){
	if(image.w!=int(kSceneWidth) || image.h!=int(kSceneHeight) || image.format.bytesPerPixel!=4){error="Invalid realtime backdrop target";return false;}
	image.fillRect(image.getRect(),image.format.RGBToColor(0,0,0));
	depth.resize(kScenePixels);for(float &z:depth)z=1;
	RoomProjection projection(camera,kSceneWidth,kSceneHeight);projection.setLinearSampling(true);
	return renderRoomGeometry(scene,cut,false,image,projection,depth,error,nullptr,6);
}
} }
