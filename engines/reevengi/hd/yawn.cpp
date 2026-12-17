/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawn.h"
namespace Reevengi { namespace HD {
static bool yawnVoice(YawnDamageState &state,const YawnHit &hit,bool react,CampaignRandom &rng,YawnDamageResult &out,YawnDamageEvents *events) {
	// 5d7050: a separate head voice is rate-limited; the part hit voice
	// always follows. These requests are passed to the original sound bank.
	if(hit.bone==0 && state.voiceClock==0 && react){
		YawnSoundRequest voice;voice.cue=hit.weapon==1 || hit.weapon==2 || hit.weapon==5 || hit.weapon==13 ? 47 : 46;
		out.sounds.push_back(voice);if(events && !events->voice(state,voice,rng))return false;
		state.voiceClock=120+rng.nextByte()%60;
	}
	YawnSoundRequest voice;voice.cue=hit.weapon==2 || hit.weapon==3 || hit.weapon==4 || hit.weapon==5 || hit.weapon==8 || hit.weapon==12 || hit.weapon==13 || hit.weapon==14 || hit.weapon==16 ? 19 : 18;
	voice.bone=hit.bone;out.sounds.push_back(voice);return !events || events->voice(state,voice,rng);
}
static void yawnReaction(YawnDamageState &state,uint substate) {
	state.primary=2;state.substate=substate;state.phase=0;state.parameter=0;
}
bool applyYawnHit(YawnDamageState &state,const YawnHit &hit,CampaignRandom &random,YawnDamageResult &result,YawnDamageEvents *events) {
	if(hit.weapon>255 || hit.bone>255 || state.headBone>48 || state.setting>255 ||
	   !(fabsf(hit.actorY)<100000 && fabsf(hit.attackerY)<100000 && fabsf(state.voiceClock)<100000 &&
	     fabsf(state.damageTotal)<1e9f && fabsf(state.stamina)<1e9f) || state.health<-1000000 || state.health>1000000)return false;
	YawnDamageResult out;
	if(!hit.attackerAlive || !hit.flags){result=out;return true;}
	YawnDamageState staged=state;CampaignRandom stagedRandom=random;
	YawnDamageState &next=events ? state:staged;CampaignRandom &rng=events ? random:stagedRandom;
	static const int32 table[]={0,150,180,400,500,122,9999,9999,550,800,500,1300,1000,300,9999,400,400};
	int32 damage=hit.superDamage ? 99999 : table[hit.weapon<ARRAYSIZE(table) ? hit.weapon : 0];
	const bool body=hit.bone>=next.headBone;
	if(body)damage=damage/2+1;
	if(hit.flags&2)damage=damage/2+1;
	if(hit.weapon==1 && hit.attackerFemale)damage=(damage/5)*3+1;
	if(hit.attackerY+100<hit.actorY || hit.actorY<hit.attackerY-100)damage=damage/4+1;
	out.consumed=true;out.damage=damage;next.damageScale=1;
	rng.next(); // 572250 consumes a word even with zero variance.
	next.health-=damage;
	if(next.setting==1 && next.health<1)next.health=1;
	if((next.flags&0x80) && next.health<1){
		next.health=1;next.retreatClock=10;next.flags|=0x1000000;++out.defeats;
		if(events && (!events->defeated(next,rng) || !events->counter(next,rng)))return false;
	}
	if(next.setting!=1){
		next.damageTotal+=float(damage);next.stamina=MAX(0.0f,next.stamina-float(damage/2));
	}
	// 5d3e80's geometry/particles remain a handoff. Its direct random draw
	// precedes all reaction/voice draws in the original handler.
	out.blood=true;if(events){if(!events->blood(next,hit,rng))return false;}else rng.next();
	if(next.health<1){
		++out.defeats;if(events && (!events->defeated(next,rng) || !events->counter(next,rng)))return false;
		if(!yawnVoice(next,hit,false,rng,out,events))return false;
		if(next.flags&1)yawnReaction(next,2);
	}else if(body){
		next.hitBone=byte(hit.bone);if(next.hitBone<next.headBone+1)next.hitBone=byte(next.headBone+1);
		if(!yawnVoice(next,hit,true,rng,out,events))return false;
		const bool small=hit.weapon==1 || hit.weapon==2 || hit.weapon==13;
		next.shake=small ? 8 : 10;next.recoil=small ? 4 : 6;next.recoilSpeed=small ? 2 : 4;
		const uint part=uint(next.hitBone)-16;
		next.bodyPulse[part<33 ? part : 0]=true;
		if(!small && uint(next.hitBone)-15<33)next.bodyPulse[uint(next.hitBone)-15]=true;
	}else{
		const bool small=hit.weapon==1 || hit.weapon==2 || hit.weapon==13;
		const bool resisted=small && (rng.nextByte()&3)!=0;
		if(!resisted && !(next.flags&2)){
			if(next.flags&0x800){yawnReaction(next,3);if(!yawnVoice(next,hit,false,rng,out,events))return false;}
			else if(next.flags&1){yawnReaction(next,next.attackCount==0 ? 2 : 1);if(!yawnVoice(next,hit,next.attackCount!=0,rng,out,events))return false;}
			else yawnReaction(next,0);
			if((next.flags&0x801)!=0){state=next;random=rng;result=out;return true;}
		}
		if(!yawnVoice(next,hit,true,rng,out,events))return false;
	}
	state=next;random=rng;result=out;return true;
}
bool loadYawnModel(Common::SeekableReadStream &file,const ArcIndex &archive,const EnemySpawns &spawns,EnemyModel &model,Common::String &error) {
 return loadYawnModel(file,archive,spawns,0x210,15,model,error);
}
bool loadYawnModel(Common::SeekableReadStream &file,const ArcIndex &archive,const EnemySpawns &spawns,
 uint packedRoom,uint index,EnemyModel &model,Common::String &error) {
 error="Original room-selected Yawn pattern is absent or differs";
 const bool attic=packedRoom==0x210 && index==15;
 const bool library=packedRoom==0x216 && index<2;
 if((!attic && !library) || index>=spawns.patterns.size())return false;
 const EnemyPattern &pattern=spawns.patterns[index];
 const bool prelude=library && index==0;
 if(pattern.count!=1 || pattern.resourceCount!=(prelude ? 1U:4U) || pattern.resources[0]!=26 ||
    pattern.resources[1]!=(prelude ? 0U:255U) || pattern.resources[2]!=(prelude ? 0U:255U) ||
    pattern.resources[3]!=(prelude ? 0U:255U) || pattern.first>=spawns.spawns.size() ||
    (library && (spawns.patterns.size()!=32 || spawns.spawns.size()!=2 || pattern.first!=index)))return false;
	const EnemySpawn &spawn=spawns.spawns[pattern.first];
	if(spawn.index || spawn.type || spawn.number || spawn.setting!=(prelude ? 1U:0U) || spawn.flags || spawn.hpSetting)return false;
	EnemyModel parsed;
	if(!loadEnemyModel(file,archive,"em30",parsed,error))return false;
	for(uint clip:{0U,1U,17U,24U,25U,30U})if(clip>=parsed.motions.size() || !parsed.motions[clip].frames){error="Original Yawn motion binding differs";return false;}
	if(parsed.bones.size()<49 || parsed.signals.empty()){error="Original Yawn skeleton/signals are absent";return false;}
	model=parsed;error.clear();return true;
}
} }
