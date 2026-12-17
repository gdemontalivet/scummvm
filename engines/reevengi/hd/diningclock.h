/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_DININGCLOCK_H
#define REEVENGI_HD_DININGCLOCK_H
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/scene.h"
namespace Reevengi { namespace HD {
struct ClockHands {
	float angles[5]={}; // Original slots5,6,7,8,9: three gears and two hands.
	float targets[4]={},elapsed=0;
	uint hand=0;
	int direction=0;
	bool turning() const {return direction!=0;}
};
bool beginClockTurn(ClockHands &hands,uint hand,int direction);
bool advanceClockTurn(ClockHands &hands,float units,bool &finished);
bool diningClockSolved(const ClockHands &hands);
float diningClockSlide(float units);
bool placeDiningGold(ProgressState &progress,uint slot);
// Only the known room105 message programs are compiled. Their choice/jump
// suffix belongs to the clock controller, not to a general script executor.
bool diningClockPages(uint id,const Common::String &text,Common::Array<Common::String> &pages);
struct DiningClockScene {
	bool loaded=false;
	SceneActorModel objects[7]; // body, face, ido127..131
	Common::Array<MotionClip> motions[2];
	Common::Array<Math::Vector3d> poses[7],normals[7];
	ClockHands hands;
	float bodyFrame=0,faceFrame=0,clockX=252,timer=0;
	uint phase=0,returnCut=0,chimes=0,selection=0,hand=0,page=0;
	Common::Array<Common::String> pages;
	bool moved=false,goldVisible=false;
	// 1 Gold placement; 2 initial question; 3 gear; 4 direction; 5 turning;
	// 6 keep turning; 7 wrong answer; 8 six chimes; 9 slide.
	bool busy() const {return phase!=0;}
};
bool loadDiningClock(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &progress,DiningClockScene &scene,Common::String &error);
} }
#endif
