/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/playercontact.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool finitePoint(const Math::Vector3d &point) {
	for(uint i=0;i<3;++i)if(!std::isfinite(point.getData()[i]))return false;
	return true;
}
bool playerContactEndpoint(const Math::Vector3d &feet,float radius,float height,
		const Math::Vector3d &endpoint,float attackRadius) {
	//46dac5..46dadf deliberately does not use a conventional clamp: equality
	//at the bottom selects the top, while equality at the top also uses top.
	float y=feet.y();const float top=y+height;
	if(endpoint.y()>y && top>endpoint.y())y=endpoint.y();
	else if(!(y>endpoint.y()))y=top;
	const float dy=endpoint.y()-y,dx=endpoint.x()-feet.x(),dz=endpoint.z()-feet.z();
	const float sum=radius+attackRadius;
	return sum*sum>((dy*dy+dx*dx)+dz*dz);
}
bool queryPlayerContact(const PlayerContactState &player,const PlayerContactProfile &profile,
		const Math::Vector3d &first,const Math::Vector3d &second,uint32 flags,
		const PlayerContactCollision &collision,uint &classification) {
	if(!player.present || player.health<=0 || (!(flags&1) && player.latch)){
		classification=0;return true;
	}
	//c00520 returns the low word of a truncated signed64 conversion; the
	//source then interprets that word as unsigned, and requires it to be0.
	//Reject inputs outside that conversion's finite representable domain.
	const double clock=double(player.invulnerability);
	if(!std::isfinite(clock) || clock < -9223372036854775808.0 || clock>=9223372036854775808.0)return false;
	if(uint32(int64(clock))!=0){classification=0;return true;}
	if(!finitePoint(player.feet) || !finitePoint(player.root) || !finitePoint(first) || !finitePoint(second) ||
	   !std::isfinite(player.radius) || !std::isfinite(player.height) || !std::isfinite(profile.radius) ||
	   player.radius<0 || player.height<0 || profile.radius<0)return false;
	for(uint i=0;i<4;++i)if(!std::isfinite(player.rotation.getData()[i]))return false;
	bool blocked=false;
	//474c32..52: the first argument is the player's current bone0 root.
	if(!collision.obstructed(player.root,first+Math::Vector3d(0,1,0),blocked))return false;
	if(blocked){classification=0;return true;}
	if(!playerContactEndpoint(player.feet,player.radius,player.height,first,profile.radius) &&
	   !playerContactEndpoint(player.feet,player.radius,player.height,second,profile.radius)){
		classification=0;return true;
	}
	const auto &q=player.rotation;
	const float twiceX=q.x()+q.x(),twiceY=q.y()+q.y(),twiceZ=q.z()+q.z();
	//474cdf..474e7b rotates the source forward vector(0,0,1) by+50.
	const float forwardX=q.x()*twiceZ+q.w()*twiceY;
	const float forwardY=q.y()*twiceZ-q.w()*twiceX;
	const float forwardZ=1.f-(q.y()*twiceY+q.x()*twiceX);
	const float dot=(forwardY*(first.y()-second.y())+forwardX*(first.x()-second.x()))+
		forwardZ*(first.z()-second.z());
	const float y=first.y()-player.feet.y();
	classification=(y<80.f ? 5U:y<130.f ? 3U:1U)+(dot>=0 ? 1U:0U);
	return true;
}
static bool reducedDamagePrimary(uint32 primary) {
	switch(primary){
	case 0x11:case 0x12:case 0x13:case 0x19:case 0x1a:case 0x1c:case 0x22:case 0x31:return true;
	default:return false;
	}
}
bool applyPlayerContact(const PlayerContactState &player,const PlayerContactProfile &profile,
		const Math::Vector3d &first,const Math::Vector3d &second,uint32 parameter,uint32 flags,
		bool veryEasy,CampaignRandom &random,const PlayerContactCollision &collision,
		PlayerContactEvents &events,PlayerContactResult &result) {
	if(profile.flags&4)flags|=0x20;
	if(profile.flags&1)flags|=8;
	if(profile.flags&8)flags|=0x10;
	PlayerContactResult next;
	if(!queryPlayerContact(player,profile,first,second,flags,collision,next.classification))return false;
	if(!next.classification){result=next;return true;}
	next.request.damage=profile.damage;
	if(veryEasy)next.request.damage=uint32(float(next.request.damage)*(reducedDamagePrimary(player.primary) ? .75f:.5f));
	random.next();
	if(!(profile.flags&4) && player.health<=int32(next.request.damage)){
		next.request.reaction=6;next.request.parameter=18000.f;next.status=2;
	}else{
		next.request.reaction=next.classification-1;next.request.flags=flags;
		next.request.parameter=float(parameter);next.status=1;
	}
	if(!events.reaction(next.request,random))return false;
	result=next;return true;
}
} }
