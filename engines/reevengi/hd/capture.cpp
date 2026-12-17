/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/capture.h"
namespace Reevengi {
namespace HD {
bool requestCaptureDamage(FrontCaptureState &state,const ProgressState &progress,bool percentage,CampaignRandom &random) {
	if (state.pendingDamage || !progress.health || !progress.validPlayerHealth()) return false;
	uint amount=200;
	if (percentage) {
		const uint roll=random.nextByte()%(progress.health<progress.maxHealth/2 ? 13 : 16);
		amount=uint(progress.maxHealth*(roll<3 ? .1f : roll<10 ? .125f : roll<13 ? .15f : roll==13 ? .175f : .2f));
	}
	random.next(); // 0x474aa0 zero-variance request samples before queueing.
	state.pendingDamage=amount; return true;
}
bool applyCaptureDamage(FrontCaptureState &state,ProgressState &progress,CampaignRandom &random) {
	if (!state.pendingDamage || state.pendingDamage>1400 || !progress.validPlayerHealth()) return false;
	random.next(); // Class3 -> 0x5721f0 samples even at zero variance.
	// Original flags0 retains signed negative lethal HP; native death is zero.
	progress.health=progress.health>state.pendingDamage ? progress.health-state.pendingDamage : 0;
	state.pendingDamage=0; return true;
}
static uint phaseIndex(uint phase) { return phase==0 ? 0 : phase==2 ? 1 : phase==4 ? 2 : phase==6 ? 3 : 4; }
bool advanceFrontCapture(FrontCaptureState &state,const Common::Array<MotionClip> &player,
		const Common::Array<MotionClip> &enemy,const ProgressState &progress,uint32 elapsed,CampaignRandom &random,FrontCaptureStep &out) {
	if (!state.active() || !elapsed || !progress.validPlayerHealth() || state.pendingDamage ||
	    (state.phase!=0 && state.phase!=2 && state.phase!=4 && state.phase!=6 && state.phase!=9)) return false;
	for (uint i=0;i<5;++i) if (330+i>=player.size() || 56+i>=enemy.size() || player[330+i].frames<2 || enemy[56+i].frames<2) return false;
	if (state.playerMotion<330 || state.playerMotion>334 || state.enemyMotion<56 || state.enemyMotion>60 ||
	    !(state.enemyFrame>=0 && state.enemyFrame<=enemy[state.enemyMotion].frames-1 && state.playerFrame>=0 && state.playerFrame<=player[state.playerMotion].frames-1)) return false;
	if (state.phase==9 && state.entered && !state.enemyActive && state.playerFrame>=player[state.playerMotion].frames-1) return false;
	FrontCaptureState next=state; CampaignRandom rng=random; FrontCaptureStep step;
	const float units=MIN<uint32>(elapsed,100)*0.03f;
	const auto enter=[&](uint phase) {
		next.phase=phase; const uint index=phaseIndex(phase); next.enemyMotion=56+index; next.playerMotion=330+index;
		next.enemyFrame=next.playerFrame=0; next.entered=true;
		if (phase==4) rng.nextByte(); // Source recoil's retained random recovery hint.
		if (phase==9) { step.zombieSounds.push_back(0x23+rng.nextByte()%3); step.playerSounds.push_back(0); next.linked=false; }
	};
	const auto schedule=[&](uint phase) { next.phase=phase; next.entered=false; };
	if (!next.entered) enter(next.phase);
	else {
		const float previousPlayer=next.playerFrame;
		if (next.playerHeld) next.playerFrame=MIN(next.playerFrame+units,float(player[next.playerMotion].frames-1));
		// Original player capture MSL callbacks: entry4, struggle escape30,
		// knock-off escape10. These run on the player's independent clock.
		const uint voiceFrame=next.phase==0 ? 4 : next.phase==4 ? 30 : next.phase==6 ? 10 : 0;
		if(next.playerHeld && voiceFrame && previousPlayer<voiceFrame && next.playerFrame>=voiceFrame)step.playerSounds.push_back(1);
		if (next.enemyActive) {
			const float before=next.enemyFrame;
			next.enemyFrame=MIN(before+units,float(enemy[next.enemyMotion].frames-1));
			const auto crossed=[&](uint frame) { return before<float(frame) && next.enemyFrame>=frame; };
			if (next.phase==0) {
				if (crossed(36)) {
					step.zombieSounds.push_back(0x23+rng.nextByte()%3);
					step.zombieSounds.push_back(0x29);
					step.playerSounds.push_back(playerPainCue(rng));
				}
				if (crossed(41)) {
					if (!requestCaptureDamage(next,progress,true,rng)) return false;
					if (progress.health<=next.pendingDamage) schedule(9);
				}
			} else if (next.phase==2) {
				if(crossed(28))step.zombieSounds.push_back(0x23+rng.nextByte()%3);
				if(crossed(42))step.zombieSounds.push_back(0x23+rng.nextByte()%3);
			}
			if ((next.phase==4 && crossed(6)) || (next.phase==6 && crossed(23))) next.linked=false;
			if (next.entered && next.enemyFrame>=enemy[next.enemyMotion].frames-1) {
				if (next.phase==0) schedule(next.mash<16 ? 2 : 4);
				else if (next.phase==2) {
					if (!requestCaptureDamage(next,progress,false,rng)) return false;
					schedule(progress.health<=next.pendingDamage ? 9 : 6);
				} else {
					next.enemyActive=false; step.enemyEnded=true;
					if (next.phase==6) { step.enemyFell=true; step.downTime=60+rng.nextByte()%120; }
				}
			}
		}
		if (next.entered && next.playerHeld && !next.linked && next.phase!=9 && next.playerFrame>=player[next.playerMotion].frames-1) {
			next.playerHeld=false; step.playerReleased=true;
		}
	}
	// Source checks the old count at the entry animation's end, then
	// samples the input callback once. It never awards several counts/update.
	if (next.phase==0 && next.input && next.mash<0xffff) ++next.mash;
	next.input=false; state=next; random=rng; out=step; return true;
}
} // namespace HD
} // namespace Reevengi
