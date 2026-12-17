/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/cupboard.h"
#include "engines/reevengi/hd/collision.h"
#include "engines/reevengi/hd/enemy.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool advanceCupboard(CupboardState &state,float units,bool specialGait,
		uint idle,uint walk,uint secondary,CupboardMotionRequest &request) {
	if (state.primary!=8 || state.substate!=1 || state.phase>3 || !std::isfinite(units) || units<0 || units>100 ||
	    !std::isfinite(state.blend) || state.blend<0 || state.blend>255) return false;
	for (float clock:state.clocks) if (!std::isfinite(clock) || fabsf(clock)>10000000) return false;
	CupboardState next=state;CupboardMotionRequest motion;
	if (!next.phase) {
		motion.kind=1;motion.primary=idle;motion.flags=1;motion.transition=5;
		next.commonFlags|=0x80000000U;next.blend=0;next.phase=1;
	} else if (next.phase==1) {
		if (next.flags&0x80000000U) {
			next.commonFlags&=0x7fffffffU;next.primary=1;next.substate=11;next.phase=next.parameter=0;
			next.clocks[0]=2;next.clocks[1]=next.clocks[2]=next.clocks[3]=0;
		} else if (next.flags&0x100) next.phase=2;
	} else if (next.phase==2) {
		motion.kind=2;motion.primary=specialGait ? 2 : walk;motion.secondary=specialGait ? 102 : secondary;
		motion.flags=0x11;motion.transition=5;
		next.blend=0;next.clocks[0]=0;next.bodyFlags|=8;next.phase=3;
	} else {
		if (!(next.flags&0x1000)) {
			if (next.blend!=255) next.blend=next.blend>=248 ? 255 : next.blend+6;
			next.weight=byte(uint(next.blend));
		}
		next.clocks[0]+=units;
		if (next.clocks[0]>60) {
			next.commonFlags&=0x7fffffffU;next.flags|=0x80000000U;next.bodyFlags&=0xfff7;
			next.primary=1;next.substate=1;next.phase=next.parameter=0;
		}
	}
	state=next;request=motion;return true;
}
bool advanceCupboardActor(CupboardState &state,EnemyActor &actor,const EnemyModel &model,
		uint32 elapsed,Math::Vector3d &displacement) {
	if (!elapsed || !actor.health || actor.frozen || actor.combatPhase || actor.motion>=model.motions.size() ||
	    !(actor.yaw>-100000 && actor.yaw<100000 && actor.scale>0 && actor.scale<10)) return false;
	const float units=MIN<uint32>(elapsed,100)*0.03f;
	CupboardState next=state;EnemyActor posed=actor;CupboardMotionRequest request;
	if(posed.hitInvulnerability>0 && posed.hitInvulnerability<18000)
		posed.hitInvulnerability=MAX(0.f,posed.hitInvulnerability-units);
	if (!advanceCupboard(next,units,false,0,actor.walkMotion,actor.walkMotion+100,request)) return false;
	Math::Vector3d local;
	if (request.kind) {
		if (request.primary>=model.motions.size() || !model.motions[request.primary].frames ||
		    (request.kind==2 && (request.secondary>=model.motions.size() || !model.motions[request.secondary].frames))) return false;
		posed.motion=request.primary;posed.frame=0;posed.secondaryWeight=0;posed.mirrored=false;
		posed.secondaryMotion=request.kind==2 ? request.secondary : 0xffff;posed.secondaryFrame=0;
	} else if (state.phase==3) {
		if (posed.secondaryMotion>=model.motions.size()) return false;
		float frame;Math::Vector3d secondary;
		if (!loopedRootTranslation(model.motions[posed.motion],posed.frame,units,local,frame)) return false;
		posed.frame=frame;
		if (!loopedRootTranslation(model.motions[posed.secondaryMotion],posed.secondaryFrame,units,secondary,frame)) return false;
		posed.secondaryFrame=frame;posed.secondaryWeight=next.weight;
		local+=(secondary-local)*(next.weight/255.0f);
	} else {
		const MotionClip &clip=model.motions[posed.motion];if (!clip.frames) return false;
		posed.frame=playbackFrame(clip,posed.frame+units);
	}
	if (next.primary==1) {
		posed.controller=next.substate;posed.requestedParameter=next.substate==11 ? uint(next.clocks[0]) : 0;
		posed.pursuitInitialized=false;posed.actionInitialized=false;posed.ordinaryLoopInitialized=false;
		posed.ordinaryBlend=next.blend;
	}
	posed.activationFlags=next.flags;
	const float s=sinf(posed.yaw),c=cosf(posed.yaw);
	displacement=Math::Vector3d(local.x()*c+local.z()*s,local.y(),local.z()*c-local.x()*s)*posed.scale;
	state=next;actor=posed;return true;
}
bool cupboardEntryMove(const SceneMesh &mesh,const Math::Vector3d &position,
		const Math::Vector3d &delta,float radius,Math::Vector3d &result) {
	if (!(fabsf(position.x())<100000 && fabsf(position.y())<100000 && fabsf(position.z())<100000 &&
	      delta.length()<1000 && radius>0 && radius<100)) return false;
	// These two samples retain the existing native vertical-body adapter.
	// Each finite face query itself is the translated source 0xa438e0.
	for (const SceneTriangle &face:mesh.triangles) {
		if (face.vertex[0]>=mesh.vertices.size() || face.vertex[1]>=mesh.vertices.size() || face.vertex[2]>=mesh.vertices.size()) return false;
		if (fabsf(face.surfaceNormal.y())>=0.5f) continue;
		const Math::Vector3d vertices[]={mesh.vertices[face.vertex[0]],mesh.vertices[face.vertex[1]],mesh.vertices[face.vertex[2]]};
		for (float height:{50.0f,140.0f}) {
			if (delta.getSquareMagnitude()<0.001f && Math::Vector3d::dotProduct(face.surfaceNormal,position+Math::Vector3d(0,height,0)-vertices[0])<0) continue;
			SphereSweepContact contact;bool hit=false,changed=false;
			if (!querySphereTriangle(vertices,face,position+Math::Vector3d(0,height,0),radius,delta,contact,hit,changed)) return false;
			if (hit) return false;
		}
	}
	Math::Vector3d next=position+delta;float floor;
	if (floorHeight(mesh,next.x(),next.z(),next.y(),35,40,floor)) next.y()=floor;
	result=next;return true;
}
} }
