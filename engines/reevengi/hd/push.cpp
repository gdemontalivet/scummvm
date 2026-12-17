/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/push.h"
#include "common/util.h"
namespace Reevengi { namespace HD {
bool shelfMotionDelta(const PushMotionSample &s,Math::Vector3d &delta) {
	if (s.direction<1 || s.direction>4 || s.playerPhase>5 || s.frames>10000 || !(s.frame>=0 && s.frame<=10000000) ||
	    !(s.units>=0 && s.units<=100)) return false;
	Math::Vector3d out;
	if (s.playerPresent && !s.externallyMoved && s.playerPhase>=2 && s.playerPhase<=4) {
		// Original40-float c5a158 curve, sampled from the player's current
		// animation BEFORE advancing either actor. The zero tail is authored.
		static const float speeds[40]={
			0.0986957550048828125f,0.0986957550048828125f,0.323505401611328125f,0.590000152587890625f,
			0.897998809814453125f,1.24759674072265625f,1.638507843017578125f,2.0711994171142578125f,
			2.602996826171875f,3.351497650146484375f,4.08390045166015625f,4.5330047607421875f,
			4.698696136474609375f,4.5814037322998046875f,4.180698394775390625f,3.496799468994140625f,
			2.52960205078125f,1.6409015655517578125f,0.96889495849609375f,0.47420501708984375f,0.2313995361328125f
		};
		uint index=s.frames ? (uint32(int32(s.frame-1))+s.frames)%s.frames : 0;
		// Source >40 chooses39; exactly40 retains the default first entry.
		if (index>40) index=39;else if(index==40)index=0;
		float distance=speeds[index];
		if(s.sex)distance*=0.9700000286102294921875f;
		if(s.stage==3 && s.room==21)distance*=0.5f;
		volatile float scaled=distance*s.units;
		if(s.direction==1)out.x()=0.0f-scaled;
		if(s.direction==2)out.z()=0.0f-scaled;
		if(s.direction==3)out.x()=scaled;
		if(s.direction==4)out.z()=scaled;
	}
	delta=out;return true;
}
bool advanceShelfDwell(float &clock,float units,bool present,bool eligible,bool &ready) {
	if(!(clock>=0 && clock<1e7f && units>=0 && units<=100))return false;
	float next=clock;bool permit=false;
	if(present){next=eligible ? next+units : 0;permit=eligible && next>=15;}
	clock=next;ready=permit;return true;
}
uint darkShelfContact(const Math::Vector3d &shelf,const Math::Vector3d &feet,float yaw) {
	if(!(fabsf(yaw)<1e7f) || int(feet.y()*0.02f+0.125f)!=int(shelf.y()*0.02f+0.125f))return 0;
	const ShelfBody box;const Math::Vector3d relative=feet-shelf-box.center;
	// Original68dfa0 uses the sum of the two horizontal box radii on the
	// lateral axis. Normal contact comes from the native capsule/30-unit probe.
	if(fabsf(relative.x())>box.halfX*2)return 0;
	const float gap=fabsf(relative.z())-box.halfZ;
	if(!(gap>=0 && gap<=31))return 0;
	yaw=fmodf(yaw+float(M_PI),float(2*M_PI));if(yaw<0)yaw+=float(2*M_PI);yaw-=float(M_PI);
	if(relative.z()>0 && (yaw<=float(-3*M_PI/4) || yaw>=float(3*M_PI/4)))return 2;
	if(relative.z()<0 && yaw>=float(-M_PI/4) && yaw<=float(M_PI/4))return 4;
	return 0;
}
bool advanceShelfPush(ShelfPushState &state,float units,bool held,uint contact,bool locked,Math::Vector3d &delta) {
	if(!(units>=0 && units<=100 && state.frame>=0 && state.frame<1e7f && state.dwell>=0 && state.dwell<1e7f) ||
	   state.phase>5 || contact>4)return false;
	ShelfPushState next=state;Math::Vector3d movement;
	if(locked){next=ShelfPushState();state=next;delta=movement;return true;}
	if(!next.active()){
		bool ready=false;if(!advanceShelfDwell(next.dwell,units,true,held && contact,ready))return false;
		if(ready){next.phase=1;next.direction=contact;next.motion=3;next.frame=0;next.dwell=0;}
	}else if(next.phase==1){
		if(!held){next.phase=5;next.reverse=true;}
		else{next.frame=MIN(33.0f,next.frame+units);if(next.frame>=33)next.phase=2;}
	}else if(next.phase==2){next.motion=4;next.frame=0;next.phase=3;
	}else if(next.phase==3 || next.phase==4){
		PushMotionSample sample;sample.direction=next.direction;sample.playerPhase=next.phase;sample.frame=next.frame+1;sample.units=units;
		if(!shelfMotionDelta(sample,movement))return false;
		if(next.phase==4){next.motion=5;next.frame=0;next.phase=5;}
		else{next.frame=fmodf(next.frame+units,40.0f);if(!held)next.phase=4;}
	}else if(next.phase==5){
		next.frame=next.reverse ? MAX(0.0f,next.frame-units) : MIN(41.0f,next.frame+units);
		if(next.reverse ? next.frame<=0 : next.frame>=41)next=ShelfPushState();
	}
	state=next;delta=movement;return true;
}
} }
