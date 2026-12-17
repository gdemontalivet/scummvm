/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/handgun.h"
namespace Reevengi {
namespace HD {
static void compose(Math::Vector3d &position,float &heading,const Math::Vector3d &delta,float yaw) {
	const float s=sinf(heading),c=cosf(heading);
	position+=Math::Vector3d(delta.x()*c+delta.z()*s,delta.y(),delta.z()*c-delta.x()*s); heading+=yaw;
}
bool advanceHandgun(HandgunState &state,const Common::Array<MotionClip> &motions,uint32 elapsed,
		const HandgunInput &input,uint loaded,uint reserve,HandgunStep &step,uint capacity,bool magnum) {
	if (!elapsed || input.height>2 || input.walk<-1 || input.walk>1 || ((capacity!=6 && capacity!=15) || (magnum && capacity!=6)) || loaded>capacity || reserve>7992 || state.height>2 || state.clock>=1000 ||
	    state.phase<HandgunState::kLowered || state.phase>HandgunState::kLower || !(state.frame>=0 && state.cooldown>=0 && state.cooldown<=10000)) return false;
	if (state.phase!=HandgunState::kLowered && (state.motion>=motions.size() || !motions[state.motion].frames || state.frame>motions[state.motion].frames-1)) return false;
	HandgunState next=state; HandgunStep result;
	const auto select=[&](HandgunState::Phase phase,uint id) -> bool {
		if (id>=motions.size() || !motions[id].frames) return false;
		next.phase=phase; next.motion=id; next.frame=0; return true;
	};
	if (!input.attack) next.emptyLatch=false;
	next.clock+=MIN<uint32>(elapsed,100)*30;
	while (next.clock>=1000) {
		next.clock-=1000;
		if (next.phase==HandgunState::kLowered) {
			if (!input.ready) continue;
			next.height=input.height; next.heightDelay=0; next.cooldown=0;
			if (!select(HandgunState::kDraw,0x220)) return false;
		} else if (next.phase==HandgunState::kDraw) {
			if (!input.ready) { if (!select(HandgunState::kLower,0x27)) return false; }
			else if (next.frame>=motions[next.motion].frames-1) { if (!select(HandgunState::kReady,0x221+next.height)) return false; }
		} else if (next.phase==HandgunState::kReady) {
			if (next.height!=input.height) { next.height=input.height; next.heightDelay=7; }
			if (!input.ready) { if (!select(HandgunState::kLower,0x27)) return false; }
			else if (!next.cooldown && ((input.reload && loaded<capacity && reserve) || (input.attack && !loaded && reserve))) {
				if (!select(HandgunState::kReload,0x234)) return false;
				result.reload=true; next.reloadSoundPlayed=false;next.reloadCueMask=0;
			} else if (input.attack && !next.cooldown && !next.heightDelay && loaded) {
				if (!select(HandgunState::kFire,0x230+next.height)) return false;
				next.cooldown=motions[next.motion].frames; result.shot=true; result.shotMotion=next.motion;
				result.shotTranslation=result.translation; result.shotYaw=result.yaw;
			} else {
				if (input.attack && !loaded && !next.emptyLatch) { result.empty=true; next.emptyLatch=true; }
				const uint id=(input.walk>0 ? 0x224 : input.walk<0 ? 0x227 : 0x221)+next.height;
				if (id!=next.motion && !select(HandgunState::kReady,id)) return false;
			}
			if (next.heightDelay) --next.heightDelay;
		} else if (next.phase==HandgunState::kFire || next.phase==HandgunState::kReload) {
			// The original reload commits ammunition on entry; release can
			// recover after frame46 (handgun) or70 (Magnum). Magnum fire
			// releases at13; a held trigger waits for its authored cooldown.
			if (next.frame>=motions[next.motion].frames-1 || (next.phase==HandgunState::kReload && (capacity==15 || magnum) && !input.ready && next.frame>=(magnum ? 70:46)) || (next.phase==HandgunState::kFire && magnum && !input.ready && next.frame>=13)) {
				next.height=next.phase==HandgunState::kReload ? 1 : next.height;
				if (!select(HandgunState::kReady,0x221+next.height)) return false;
			}
		} else {
			if (input.ready) { if (!select(HandgunState::kDraw,0x220)) return false; }
			else if (input.walk || next.frame>=motions[next.motion].frames-1) {
				if (!select(HandgunState::kLowered,0)) return false;
				continue;
			}
		}
		const MotionClip &clip=motions[next.motion]; Math::Vector3d delta; float yaw=0,frame;
		if (next.phase==HandgunState::kReady) {
			if (!loopedPlanarRoot(clip,next.frame,1,delta,yaw,frame)) return false;
		} else {
			frame=MIN<float>(clip.frames-1,next.frame+1);
			if (!planarRootDelta(clip,next.frame,frame,false,delta,yaw)) return false;
		}
		compose(result.translation,result.yaw,delta,yaw); next.frame=frame;
		if (next.phase==HandgunState::kReload && frame>=(magnum ? 13:capacity==6 ? 52:7) && !next.reloadSoundPlayed) { result.reloadSound=true; next.reloadSoundPlayed=true; } if(next.phase==HandgunState::kReload && capacity==6 && !magnum)for(uint cue=0;cue<2;++cue)if(frame>=(cue ? 36 : 26) && !(next.reloadCueMask&(1U<<cue))){++result.shellSounds;next.reloadCueMask|=1U<<cue;}
		next.cooldown=MAX(0.0f,next.cooldown-1);
	}
	state=next; step=result; return true;
}
} // namespace HD
} // namespace Reevengi
