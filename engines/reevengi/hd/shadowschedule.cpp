/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/lighting.h"
#include "engines/reevengi/hd/roomgeometry.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
static bool shadowClass(uint32 type) {
	// uPointShadow / uSpotShadow and the game's two derived classes.
	return type==0x0e0f1a5b || type==0x6b792eab || type==0x74482008 || type==0x237e1eb5;
}
static bool shadowProperty(const SceneTimelineTrack &track) {
	const auto &name=track.name;
	if(track.kind==11)return name=="Draw" || name=="Move" || name=="mTargetLightEnable" || name=="mStandBy";
	if(track.kind==6)return name=="mDrawView" || name=="mShadowMapType" || name=="mMapSize" || name=="mShadowGroup";
	if(track.kind==8)return name=="mLightPos" || name=="mLightDir";
	if(track.kind==12)return name=="mpTargetLight";
	if(track.kind!=9)return false;
	return name=="mShadowViewDistance" || name=="mShadowDepthBias" || name=="mAlphaThreshold" ||
		name=="mBackforwardViewDistance" || name=="mBorderGradation" || name=="mShadowDistanceBias" ||
		name=="mLightCone" || name=="mLightSpread" || name=="NearClipDistance" ||
		name=="mShadowSlopeScaledDepthBias" || name=="mShadowDistanceScaledDepthBias";
}
bool sceneShadowBindings(const SceneTimeline &scene,Common::Array<SceneShadowBinding> &bindings) {
	Common::Array<SceneShadowBinding> result;
	for(uint i=0;i<scene.tracks.size();++i) {
		const auto &unit=scene.tracks[i];if(unit.kind!=2 || !shadowClass(unit.hashOrIndex))continue;
		SceneShadowBinding binding;binding.unit=i;
		for(uint j=i+1;j<scene.tracks.size();++j) {
			const auto &track=scene.tracks[j];if(track.kind<5)continue;
			uint parent=track.parentOrSlot;
			while(parent<j && scene.tracks[parent].kind==5) {
				const uint next=scene.tracks[parent].parentOrSlot;if(next>=parent)return false;parent=next;
			}
			if(parent!=i || track.kind==5)continue;
			(shadowProperty(track) ? binding.properties : binding.unsupported).push_back(j);
		}
		result.push_back(binding);
	}
	bindings=result;return true;
}
bool applySceneShadowProperties(const SceneTimeline &scene,const Common::Array<SceneShadowBinding> &bindings,
		const SceneTimelineEvaluation &input,Common::Array<SceneShadowValues> &values,Common::String &error) {
	error="Invalid original shadow property state";
	if(values.size()!=bindings.size() || !(input.frame>=0 && input.frame<=16777215) ||
		!(input.previous>=-16777215 && input.previous<=16777215))return false;
	SceneTimelineEvaluation evaluation=input;
	if(evaluation.quantized){evaluation.frame=floorf(input.frame);evaluation.previous=floorf(input.previous);}
	auto next=values;
	for(uint i=0;i<bindings.size();++i) {
		const auto &binding=bindings[i];
		if(binding.unit>=scene.tracks.size() || !shadowClass(scene.tracks[binding.unit].hashOrIndex) ||
			next[i].properties.size()!=binding.properties.size())return false;
		for(uint j=0;j<binding.properties.size();++j) {
			const uint index=binding.properties[j];if(index>=scene.tracks.size())return false;
			const auto &track=scene.tracks[index];if(!shadowProperty(track))return false;
			if(!evaluation.apply)continue;
			auto &value=next[i].properties[j];bool applied=false,valid=false;
			if(track.kind==8)valid=sceneTimelineVector(track,evaluation.frame,evaluation.previous,value.vector,applied);
			else if(track.kind==9)valid=sceneTimelineFloat(track,evaluation.frame,evaluation.previous,value.scalar,applied);
			else if(track.kind==11)valid=sceneTimelineBool(track,evaluation.frame,evaluation.previous,value.boolean,applied);
			else if(track.kind==6)valid=sceneTimelineGatedUInt(track,evaluation.frame,evaluation.previous,value.integer,applied);
			else if(track.kind==12) {
				// Original reference keys are held unit ordinals. Resolve the
				// object/class later, after the containing scene has been created.
				uint key;valid=sceneTimelineKey(track,evaluation.frame,key);
				if(valid){const auto &selected=track.keys[key];valid=selected.mode==0 && selected.value.size()==4;
					if(valid){const uint ref=READ_LE_UINT32(selected.value.data());
						valid=!ref || (ref<scene.tracks.size() && scene.tracks[ref].kind==2);
						if(valid){value.integer=ref;applied=true;}
					}
				}else if(track.keys.empty() || evaluation.frame<track.keys[0].frame)valid=true;
			}
			if(!valid)return false;if(applied)value.assigned=true;
		}
	}
	values=next;error.clear();return true;
}
bool decodeRoomShadows(const SceneTimeline &timeline,uint cuts,
		Common::Array<Common::Array<RoomGeometryShadow>> &result,Common::String &error) {
	if(!cuts || cuts>256){error="Invalid room shadow camera profile";return false;}
	Common::Array<SceneShadowBinding> bindings;
	if(!sceneShadowBindings(timeline,bindings)){error="Invalid original shadow bindings";return false;}
	if(bindings.empty()){result.clear();error.clear();return true;}
	if(timeline.baseTrack>=timeline.tracks.size() || timeline.tracks[timeline.baseTrack].keys.empty()) {
		error="Original room shadow camera-key track is absent";return false;
	}
	const auto &cameraKeys=timeline.tracks[timeline.baseTrack].keys;
	Common::Array<Common::Array<RoomGeometryShadow>> sampled;sampled.resize(cuts);
	for(uint cut=0;cut<cuts;++cut) {
		SceneTimelineEvaluation evaluation;evaluation.apply=true;evaluation.previous=-1;
		evaluation.frame=cameraKeys[MIN<uint>(cut,cameraKeys.size()-1)].frame;
		Common::Array<SceneShadowValues> values;values.resize(bindings.size());
		for(uint i=0;i<values.size();++i)values[i].properties.resize(bindings[i].properties.size());
		if(!applySceneShadowProperties(timeline,bindings,evaluation,values,error))return false;
		for(uint i=0;i<bindings.size();++i) {
			const auto &binding=bindings[i];RoomGeometryShadow shadow;shadow.unit=binding.unit;shadow.kind=timeline.tracks[binding.unit].hashOrIndex;
			for(uint j=0;j<binding.properties.size();++j){RoomShadowProperty property;property.name=timeline.tracks[binding.properties[j]].name;
				property.value=values[i].properties[j];shadow.properties.push_back(property);}
			for(uint index:binding.unsupported)shadow.unsupported.push_back(timeline.tracks[index].name);
			sampled[cut].push_back(shadow);
		}
	}
	result=sampled;error.clear();return true;
}
} }
