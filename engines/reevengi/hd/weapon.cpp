/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/weapon.h"
namespace Reevengi {
namespace HD {
static void composeRoot(Math::Vector3d &position, float &heading, const Math::Vector3d &delta, float yaw) {
	const float s=sinf(heading), c=cosf(heading);
	position+=Math::Vector3d(delta.x()*c+delta.z()*s,delta.y(),delta.z()*c-delta.x()*s);
	heading+=yaw;
}
bool loopedPlanarRoot(const MotionClip &clip, float from, float advance,
		Math::Vector3d &translation, float &yaw, float &frame) {
	if (clip.frames<2 || clip.loopFrame<0 || clip.loopFrame>=int(clip.frames-1) ||
	    !(from>=0 && from<=clip.frames-1 && advance>=0 && advance<=10000)) return false;
	Math::Vector3d result; float turn=0, cursor=from, remaining=advance;
	do {
		if (cursor==clip.frames-1 && remaining>0) cursor=clip.loopFrame;
		const float count=MIN(remaining,clip.frames-1-cursor);
		Math::Vector3d delta; float angle;
		if (!planarRootDelta(clip,cursor,cursor+count,false,delta,angle)) return false;
		composeRoot(result,turn,delta,angle);
		cursor+=count; remaining-=count;
	} while (remaining>0);
	if (!(fabsf(result.x())<100000 && fabsf(result.y())<100000 && fabsf(result.z())<100000 && fabsf(turn)<100000)) return false;
	translation=result; yaw=turn; frame=cursor; return true;
}
static bool selectKnife(KnifeState &state, const Common::Array<MotionClip> &motions,
		KnifeState::Phase phase, uint motion, float frame=0) {
	if (motion>=motions.size() || !motions[motion].frames || !(frame>=0 && frame<=motions[motion].frames-1)) return false;
	state.phase=phase; state.motion=motion; state.frame=frame; return true;
}
bool advanceKnife(KnifeState &state, const Common::Array<MotionClip> &motions,
		uint32 elapsed, const KnifeInput &input, KnifeStep &step) {
	if (!elapsed || input.height>2 || input.walk<-1 || input.walk>1 || state.phase<KnifeState::kLowered || state.phase>KnifeState::kStow ||
	    state.height>2 || !(state.frame>=0 && state.cooldown>=0 && state.cooldown<=10000 && state.clock<1000)) return false;
	if (state.phase!=KnifeState::kLowered && (state.motion>=motions.size() || !motions[state.motion].frames ||
	    state.frame>motions[state.motion].frames-1)) return false;
	KnifeState next=state; KnifeStep result;
	next.actionEntry=false;
	next.clock+=MIN<uint32>(elapsed,100)*30;
	while (next.clock>=1000) {
		next.clock-=1000;
		if (next.phase==KnifeState::kLowered) {
			if (!input.ready) continue;
			next.height=input.height; next.cooldown=0; next.heightDelay=0;
			if (!selectKnife(next,motions,KnifeState::kDraw,0x220)) return false;
		} else if (next.phase==KnifeState::kDraw) {
			if (next.frame>=motions[next.motion].frames-1 || (next.frame>8 && input.attack)) {
				if (!selectKnife(next,motions,KnifeState::kReady,0x221+next.height)) return false;
			} else if (!input.ready) {
				// 0x6a5e00 reverses an interrupted draw into the stow clip.
				const float start=motions[next.motion].frames-uint(next.frame)/2;
				if (!selectKnife(next,motions,KnifeState::kStow,0x22d,start)) return false;
			}
		} else if (next.phase==KnifeState::kReady) {
			if (next.height!=input.height) { next.height=input.height; next.heightDelay=3; }
			if (!input.ready) {
				if (!selectKnife(next,motions,KnifeState::kStow,0x22d)) return false;
			} else if (input.attack && !next.cooldown && !next.heightDelay) {
				if (!selectKnife(next,motions,KnifeState::kSwing,0x22a+next.height)) return false;
				next.cooldown=motions[next.motion].frames; next.hitChecked=false;
				next.actionEntry=true;
			} else {
				const uint motion=(input.walk>0 ? 0x224 : input.walk<0 ? 0x227 : 0x221)+next.height;
				if (motion!=next.motion && !selectKnife(next,motions,KnifeState::kReady,motion)) return false;
			}
			if (next.heightDelay) --next.heightDelay;
		} else if (next.phase==KnifeState::kSwing) {
			if (next.frame>=motions[next.motion].frames-1 || (!input.ready && next.frame>=24)) {
				// Chris's release threshold is c5b7b8[0] = 24.
				if (!selectKnife(next,motions,KnifeState::kReady,0x221+next.height)) return false;
			}
		} else {
			if (input.ready) {
				if (!selectKnife(next,motions,KnifeState::kDraw,0x220)) return false;
			} else if (input.walk || next.frame>=motions[next.motion].frames-1) {
				if (!selectKnife(next,motions,KnifeState::kLowered,0)) return false;
				continue;
			} else if (next.motion==0x22d && next.frame>motions[next.motion].frames*0.5f) {
				// Normal Chris switches to common motion 0x27, retaining time.
				if (!selectKnife(next,motions,KnifeState::kStow,0x27,float(uint(next.frame)))) return false;
			}
		}
		if (next.motion>=motions.size() || !motions[next.motion].frames || next.frame>motions[next.motion].frames-1) return false;
		const MotionClip &clip=motions[next.motion]; Math::Vector3d delta; float angle=0, frame;
		if (next.phase==KnifeState::kReady) {
			if (!loopedPlanarRoot(clip,next.frame,1,delta,angle,frame)) return false;
		} else {
			frame=MIN<float>(clip.frames-1,next.frame+1);
			if (!planarRootDelta(clip,next.frame,frame,false,delta,angle)) return false;
		}
		composeRoot(result.translation,result.yaw,delta,angle); next.frame=frame;
		if (next.phase==KnifeState::kSwing && next.frame>=8 && !next.hitChecked) {
			next.hitChecked=true; result.hitCheck=true;
			result.hitMotion=next.motion; result.hitTranslation=result.translation; result.hitYaw=result.yaw;
		}
		// 0x6a566b decrements after the selected controller handler,
		// including the update that initializes a new swing's cooldown.
		next.cooldown=MAX(0.0f,next.cooldown-1);
	}
	state=next; step=result; return true;
}
bool attachKnife(const SceneMesh &mesh, const Common::Array<PlayerBone> &bones,
		const Common::Array<Math::Matrix4> &pose, Common::Array<Math::Vector3d> &vertices) {
	if (bones.size()!=pose.size() || mesh.vertices.empty()) return false;
	int hand=-1;
	for (uint b=0;b<bones.size();++b) if (bones[b].animationId==9) { if (hand>=0) return false; hand=b; }
	if (hand<0) return false;
	Common::Array<Math::Vector3d> result=mesh.vertices;
	for (uint i=0;i<result.size();++i) {
		pose[hand].transform(&result[i],true);
		if (!(fabsf(result[i].x())<100000 && fabsf(result[i].y())<100000 && fabsf(result[i].z())<100000)) return false;
	}
	vertices=result; return true;
}
} // namespace HD
} // namespace Reevengi
