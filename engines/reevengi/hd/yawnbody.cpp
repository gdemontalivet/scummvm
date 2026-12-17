/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawn.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
static float yawnProduct(float a,float b){volatile float result=a*b;return result;}
static float yawnHeading(float value){
	const float twoPi=6.2831854820251465f;
	float result=value-yawnProduct(float(int(yawnProduct(value,.15915493667125702f))),twoPi);
	if(value<0)result+=twoPi;
	if(result>3.1415927410125732f)result-=twoPi;
	return result;
}
static bool yawnPoint(const Math::Vector3d &v){return fabsf(v.x())<100000 && fabsf(v.y())<100000 && fabsf(v.z())<100000;}
static void yawnRotate(Math::Vector3d &v,float angle){
	// Source c00920 packs sine/cosine; its tiny-angle branch returns
	// angle and1-angle^2/2 without calling the general library path.
	const float sine=fabsf(angle)<.0001220703125f ? angle : sinf(angle);
	const float cosine=fabsf(angle)<.0001220703125f ? 1-yawnProduct(yawnProduct(angle,angle),.5f) : cosf(angle);
	const float x=yawnProduct(v.x(),cosine)+yawnProduct(v.z(),sine);
	const float z=yawnProduct(v.z(),cosine)-yawnProduct(v.x(),sine);
	v.x()=x;v.z()=z;
}
bool applyYawnJoint(Math::Matrix4 &local,const YawnJointControl &control){
	if(!control.enabled)return true;
	for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)if(!(fabsf(local(r,c))<100000))return false;
	if((control.positionOverride && !yawnPoint(control.position)) ||
	   (control.yawEnabled && !(fabsf(control.yaw)<100000)) ||
	   (control.rotationOverride && !yawnPoint(control.rotation)))return false;
	auto next=local;
	if(control.positionOverride){next.setPosition(control.position);next(3,3)=1;}
	if(control.yawEnabled){
		for(uint c=0;c<3;++c){Math::Vector3d column(next(0,c),next(1,c),next(2,c));yawnRotate(column,control.yaw);next(0,c)=column.x();next(2,c)=column.z();}
		next(3,3)=1;
	}
	if(control.rotationOverride){
		const float sx=sinf(control.rotation.x()),cx=cosf(control.rotation.x());
		const float sy=sinf(control.rotation.y()),cy=cosf(control.rotation.y());
		const float sz=sinf(control.rotation.z()),cz=cosf(control.rotation.z());
		next(0,0)=yawnProduct(yawnProduct(sy,sx),sz)+yawnProduct(cz,cy);
		next(1,0)=yawnProduct(sz,cx);next(2,0)=yawnProduct(yawnProduct(cy,sx),sz)-yawnProduct(cz,sy);
		next(0,1)=yawnProduct(yawnProduct(cz,sx),sy)-yawnProduct(sz,cy);
		next(1,1)=yawnProduct(cz,cx);next(2,1)=yawnProduct(yawnProduct(cz,sx),cy)+yawnProduct(sz,sy);
		next(0,2)=yawnProduct(sy,cx);next(1,2)=-sx;next(2,2)=yawnProduct(cy,cx);
		for(uint c=0;c<3;++c)next(3,c)=0;next(3,3)=1;
	}
	local=next;return true;
}
bool prepareYawnFront(YawnFrontState &front,const YawnDamageState &damage,
		const Math::Vector3d &head,const Math::Vector3d &player,const Math::Vector3d &path,YawnFrontPlan &plan){
	if(damage.headBone>48 || !yawnPoint(head) || !yawnPoint(player) || !yawnPoint(path) ||
	   !(fabsf(front.heading)<100000 && fabsf(front.turn)<100000))return false;
	for(float angle:front.angles)if(!(fabsf(angle)<100000))return false;
	auto next=front;YawnFrontPlan out;const uint count=MAX(damage.headBone>16 ? damage.headBone-16 : 0U,1U);
	float requested=0;
	if(damage.health>0){
		const auto delta=((damage.flags&0x1000) ? player : path)-head;
		requested=CLIP(yawnHeading(atan2f(delta.x(),delta.z())-next.heading),-float(count)*.19634954631328583f,float(count)*.19634954631328583f);
		if(fabsf(requested)>2.356194496154785f){
			if(next.turn<=0){if(requested>0)requested=-requested;}else if(requested<0)requested=-requested;
		}
	}
	if(damage.setting==1)requested=0;
	next.turn=0;
	if(damage.headBone>16){const float change=yawnProduct(requested/float(count),-.029999999329447746f);
		for(uint id=16;id<damage.headBone;++id){
			next.angles[id]=yawnProduct(next.angles[id],.9700000286102295f)+change;next.turn-=next.angles[id];
			out.controls[id].enabled=out.controls[id].yawEnabled=true;out.controls[id].yaw=next.angles[id];
		}
	}
	out.controls[0].enabled=out.controls[0].yawEnabled=true;out.controls[0].yaw=next.turn;
	next.turn=yawnHeading(next.turn);out.actorYaw=yawnHeading(next.heading);front=next;plan=out;return true;
}
bool advanceYawnSegment(YawnSegmentState &segment,const Math::Vector3d &parent,
		const Math::Vector3d &grandparent,float length,float angle,float units,CampaignRandom &random){
	if(!yawnPoint(segment.position) || !yawnPoint(parent) || !yawnPoint(grandparent) ||
	   !(length>0 && length<10000 && fabsf(angle)<=3.1415928f && units>0 && units<=3))return false;
	YawnSegmentState next=segment;CampaignRandom rng=random;
	Math::Vector3d direction=parent-segment.position;
	const float distance=sqrtf(yawnProduct(direction.y(),direction.y())+yawnProduct(direction.x(),direction.x())+yawnProduct(direction.z(),direction.z()));
	if(distance>=1.1920928955078125e-7f)direction*=1/distance;
	else direction=Math::Vector3d(0,0,1);
	if(angle!=0)yawnRotate(direction,angle);
	if(next.pulse){next.pulse=false;yawnRotate(direction,(rng.nextByte()&1) ? .39269909262657166f : -.39269909262657166f);}
	const float spacing=MAX(MIN(length,distance),yawnProduct(length,.8999999761581421f));
	const float magnitude=sqrtf(yawnProduct(direction.x(),direction.x())+yawnProduct(direction.y(),direction.y())+yawnProduct(direction.z(),direction.z()));
	if(!(magnitude>0))return false;
	next.position=parent-direction*(spacing/magnitude);
	// Source5d2b90/656fd0: signed shortest heading, including the positive
	// pi endpoint. Limit the change to15 degrees, then blend by min(step/2,1).
	const float before=atan2f(parent.x()-grandparent.x(),parent.z()-grandparent.z());
	const float after=atan2f(next.position.x()-parent.x(),next.position.z()-parent.z());
	float difference=after-before;if(difference<0)difference+=6.2831854820251465f;
	if(difference>=3.1415927410125732f)difference-=6.2831854820251465f;
	if(fabsf(difference)>.2617993950843811f){
		const float limited=yawnHeading(before+(difference>=0 ? .2617993950843811f : -.2617993950843811f));
		Math::Vector3d desired(0,0,length);yawnRotate(desired,limited);
		const float weight=MIN(yawnProduct(units,.5f),1.0f),old=1-weight;
		next.position.x()=yawnProduct(desired.x()+parent.x(),weight)+yawnProduct(old,next.position.x());
		next.position.z()=yawnProduct(desired.z()+parent.z(),weight)+yawnProduct(old,next.position.z());
	}
	if(!yawnPoint(next.position))return false;
	segment=next;random=rng;return true;
}
static float yawnBodyHeight(uint id){
	static const float tail[]={34.2f,32,30,28,26,24,22,20,16,12,8};
	return id<38 ? 36.400001525878906f : tail[id-38];
}
static void yawnOrient(Math::Matrix4 &parent,const Math::Vector3d &child){
	const Math::Vector3d toward=parent.getPosition()-child;
	const float pitch=-atan2f(toward.y(),sqrtf(yawnProduct(toward.x(),toward.x())+yawnProduct(toward.z(),toward.z())));
	const float yaw=atan2f(toward.x(),toward.z());
	const float sx=sinf(pitch),cx=cosf(pitch),sy=sinf(yaw),cy=cosf(yaw);
	parent(0,0)=cy;parent(1,0)=0;parent(2,0)=-sy;
	parent(0,1)=yawnProduct(sx,sy);parent(1,1)=cx;parent(2,1)=yawnProduct(sx,cy);
	parent(0,2)=yawnProduct(cx,sy);parent(1,2)=-sx;parent(2,2)=yawnProduct(cx,cy);
}
bool resolveYawnWallPoint(Math::Vector3d &position,const Math::Vector3d &parent,
		float length,const Math::Vector3d &resolved){
	if(!yawnPoint(position) || !yawnPoint(parent) || !yawnPoint(resolved) || !(length>=0 && length<10000))return false;
	Math::Vector3d next(resolved.x(),position.y(),resolved.z()),offset=next-parent;
	const float squared=yawnProduct(offset.y(),offset.y())+yawnProduct(offset.x(),offset.x())+yawnProduct(offset.z(),offset.z());
	if(yawnProduct(yawnProduct(length,length),2.25f)<squared){
		const float distance=sqrtf(squared),excess=distance-yawnProduct(length,1.5f);
		if(distance>=1.1920928955078125e-7f)offset*=1/distance;
		next.x()-=yawnProduct(offset.x(),excess);next.z()-=yawnProduct(offset.z(),excess);
	}
	if(!yawnPoint(next))return false;position=next;return true;
}
bool correctYawnWallBend(const Math::Vector3d &current,Math::Vector3d &parent,
		const Math::Vector3d &grandparent,bool parentComponent,bool &changed){
	if(!yawnPoint(current) || !yawnPoint(parent) || !yawnPoint(grandparent))return false;
	const float base=atan2f(grandparent.x()-current.x(),grandparent.z()-current.z());
	const float toward=atan2f(parent.x()-current.x(),parent.z()-current.z());
	float difference=toward-base;if(difference<0)difference+=6.2831854820251465f;
	if(difference>=3.1415927410125732f)difference-=6.2831854820251465f;
	const bool correction=parentComponent && fabsf(difference)>.2617993950843811f;
	if(!correction){changed=false;return true;}
	const float angle=yawnHeading(base+(difference>=0 ? .2617993950843811f : -.2617993950843811f));
	const Math::Vector3d delta=parent-current;
	Math::Vector3d offset(0,0,sqrtf(yawnProduct(delta.x(),delta.x())+yawnProduct(delta.z(),delta.z())));
	yawnRotate(offset,angle);Math::Vector3d next(current.x()+offset.x(),parent.y(),current.z()+offset.z());
	if(!yawnPoint(next))return false;parent=next;changed=true;return true;
}
bool solveYawnBody(YawnBodyState &state,const Common::Array<PlayerBone> &bones,
		Common::Array<Math::Matrix4> &world,YawnDamageState &damage,float actorY,
		uint32 &commonFlags,float units,CampaignRandom &random,const YawnBodyCollision *collision){
 uint diagnosticBone=0xffffffffU;
 const auto reject=[&](uint guard){warning("HD Yawn body solver refusal: guard%u bone%u head%u initialized%u actorY%.9g units%.9g flags%x",guard,diagnosticBone,damage.headBone,state.initialized,actorY,units,damage.flags);return false;};

	if(bones.size()!=49 || world.size()!=49 || damage.headBone>48 ||
	   !(fabsf(actorY)<100000 && units>0 && units<=3 && fabsf(damage.recoil)<10000 && fabsf(damage.shake)<10000))return reject(1);
	uint ids[49];for(uint i=0;i<49;++i)ids[i]=49;
	for(uint i=0;i<49;++i){const uint id=bones[i].animationId;if(id>=49 || ids[id]!=49)return reject(2);ids[id]=i;
		if(!yawnPoint(world[i].getPosition()))return reject(3);
		for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)if(!(fabsf(world[i](r,c))<100000))return reject(4);
	}
	for(uint id=17;id<49;++id)if(bones[ids[id]].parent!=ids[id-1] || !(bones[ids[id]].length>0 && bones[ids[id]].length<10000))return reject(5);
	YawnBodyState next=state;YawnDamageState hit=damage;CampaignRandom rng=random;auto result=world;
	if(!next.initialized){for(uint id=16;id<49;++id)next.previous[id-16]=world[ids[id]].getPosition();next.initialized=true;}
	for(const auto &point:next.previous)if(!yawnPoint(point))return reject(6);
	// The source final joint retains its sampled local rotation/translation.
	Math::Matrix4 inverse=world[ids[47]];if(!inverse.inverse())return reject(7);
	const Math::Matrix4 tip=inverse*world[ids[48]];
	// Source requests below17 either address non-body bones or lack a
	// grandparent;5d4b60 leaves those points unchanged, including binding0.
	for(uint id=MAX(hit.headBone+1,16U);id<49;++id){diagnosticBone=id;const uint b=ids[id],p=bones[b].parent;
		if(p>=world.size())return reject(8);const uint g=bones[p].parent;
		YawnSegmentState segment;segment.position=next.previous[id-16];segment.pulse=hit.bodyPulse[id-16];
		if(id>=17){
			if(g>=world.size() || !advanceYawnSegment(segment,result[p].getPosition(),result[g].getPosition(),bones[b].length,0,units,rng))return reject(9);
			result[b].setPosition(segment.position);hit.bodyPulse[id-16]=segment.pulse;
		}
		if(collision && !(hit.flags&0x10)){
			const auto query=[&](bool &contact)->bool{
				// Both query endpoints use the CURRENT segment's height+50;
				// the previous sample supplies only X/Z. Returned Y is ignored.
				const auto current=result[b].getPosition();Math::Vector3d from=next.previous[id-16],to=current,resolved;
				from.y()=to.y()=current.y()+50;
				if(!collision->sweep(from,to,50,resolved,contact))return reject(10);
				if(contact){auto point=current;if(!resolveYawnWallPoint(point,result[p].getPosition(),bones[b].length,resolved))return reject(11);result[b].setPosition(point);}
				return true;
			};
			bool contact=false;if(!query(contact))return reject(12);
			if(contact && g<world.size()){
				auto parent=result[p].getPosition();bool corrected=false;
				if(!correctYawnWallBend(result[b].getPosition(),parent,result[g].getPosition(),bones[p].animationId>=16 && bones[p].animationId<49,corrected))return reject(13);
				if(corrected){
					result[p].setPosition(parent);next.previous[id-16]=result[b].getPosition();
					segment.position=next.previous[id-16];segment.pulse=hit.bodyPulse[id-16];
					if(!advanceYawnSegment(segment,parent,result[g].getPosition(),bones[b].length,0,units,rng))return reject(14);
					result[b].setPosition(segment.position);hit.bodyPulse[id-16]=segment.pulse;
					if(!query(contact))return reject(15);
				}
			}
		}
	}
	for(uint id=MAX(hit.headBone,17U);id<49;++id){const uint b=ids[id],p=bones[b].parent;
		if(id<17 || p>=world.size())continue;
		float nearest=10000;const Math::Vector3d child=result[b].getPosition();
		for(uint other=id+5;other<49;++other){const Math::Vector3d delta=child-result[ids[other]].getPosition();nearest=MIN(nearest,yawnProduct(delta.x(),delta.x())+yawnProduct(delta.z(),delta.z()));}
		float height=yawnProduct(100-sqrtf(nearest),.30000001192092896f)+actorY+yawnBodyHeight(id);
		const uint separation=hit.hitBone>id ? hit.hitBone-id : id-hit.hitBone;
		if(hit.shake!=0 && separation<5)height+=yawnProduct(yawnProduct(float(5-separation),.20000000298023224f),hit.recoil);
		const float weight=MIN(yawnProduct(units,(commonFlags&8) ? .5f : .4000000059604645f),1.0f);
		Math::Vector3d position=child;
		position.y()=yawnProduct(1-weight,result[p].getPosition().y())+yawnProduct(weight,height);result[b].setPosition(position);
		if(id!=hit.headBone)yawnOrient(result[p],position);
	}
	result[ids[48]]=result[ids[47]]*tip;
	for(uint id=16;id<49;++id){next.previous[id-16]=result[ids[id]].getPosition();if(!yawnPoint(next.previous[id-16]))return reject(16);}
	state=next;damage=hit;random=rng;world=result;commonFlags&=~8U;return true;
}
static Math::Matrix4 yawnRoot(const EnemyActor &actor){
 Math::Matrix4 root;const float sine=sinf(actor.yaw),cosine=cosf(actor.yaw);
 root(0,0)=cosine;root(0,2)=sine;root(2,0)=-sine;root(2,2)=cosine;root.setPosition(actor.position);return root;
}
static bool skinYawnWorld(const EnemyModel &model,EnemyActor &actor,Common::Array<Math::Matrix4> world,Common::String &error){
 Math::Matrix4 inverse=yawnRoot(actor);inverse.invertAffineOrthonormal();for(auto &bone:world)bone=inverse*bone;
 Common::Array<Math::Matrix4> skin;for(uint b=0;b<model.bones.size();++b)skin.push_back(world[b]*model.bones[b].inverseBind);
 Common::Array<Math::Vector3d> vertices;
 for(uint v=0;v<model.mesh.vertices.size();++v){Math::Vector3d point;
  for(uint w=0;w<8;++w){const float weight=model.mesh.skin[v].weight[w];if(!weight)continue;const uint bone=model.mesh.skin[v].bone[w];if(bone>=skin.size())return false;
   Math::Vector3d part=model.mesh.vertices[v];skin[bone].transform(&part,true);point+=part*weight;}
  if(!yawnPoint(point))return false;vertices.push_back(point);
 }
 if(!poseNormals(model.mesh,model.bones,world,actor.normalPose)){error="Original Yawn normals could not follow solved bones";return false;}
 actor.bonePose=world;actor.pose=vertices;error.clear();return true;
}
bool poseYawnBody(const EnemyModel &model,EnemyActor &actor,YawnBodyState &body,
  YawnDamageState &damage,uint32 &commonFlags,float units,CampaignRandom &random,Common::String &error,const YawnBodyCollision *collision){
 if(model.name!="em30" || actor.scale!=1){error="Unsupported Yawn model/body scale";return false;}
 EnemyActor next=actor;YawnBodyState nextBody=body;YawnDamageState nextDamage=damage;CampaignRandom rng=random;uint32 flags=commonFlags;
 if(!poseEnemy(model,next,error))return false;
 const auto root=yawnRoot(actor);auto world=next.bonePose;for(auto &bone:world)bone=root*bone;
 if(!solveYawnBody(nextBody,model.bones,world,nextDamage,actor.position.y(),flags,units,rng,collision)){error="Original Yawn body binding, propagation or wall query failed";return false;}
 if(!skinYawnWorld(model,next,world,error))return false;
 actor=next;body=nextBody;damage=nextDamage;random=rng;commonFlags=flags;return true;
}
bool moveYawnFront(const Common::Array<PlayerBone> &bones,const Common::Array<Math::Matrix4> &sampled,
  EnemyActor &actor,const YawnDamageState &damage,YawnFrontState &front,const YawnMovementInput &input,
  float units,Common::Array<Math::Matrix4> &output,Common::String &error,const YawnMotionCollision *collision){
 error="Invalid original Yawn front movement input";
 const auto reject=[&](const char *reason){error=reason;return false;};
 if(bones.size()!=49 || sampled.size()!=49 || damage.headBone>48 || !(units>0 && units<=3) ||
    !yawnPoint(actor.position) || !(fabsf(actor.yaw)<100000) || !yawnPoint(input.player) || !yawnPoint(input.path) || !yawnPoint(input.velocity))return reject("Yawn front: invalid scalar/point input");
 if(!input.playerPresent){error.clear();return true;}
 auto next=actor;auto steering=front;uint head=49;bool found[49]={};
 for(uint b=0;b<49;++b){const uint id=bones[b].animationId;if(id>=49 || found[id] || (bones[b].parent!=255 && bones[b].parent>=b))return reject("Yawn front: invalid skeleton topology");found[id]=true;if(id==damage.headBone)head=b;}
 const auto oldRoot=yawnRoot(actor);const auto oldPose=actor.bonePose.size()==49 ? actor.bonePose : sampled;
 const Math::Vector3d oldHead=(oldRoot*oldPose[head]).getPosition();YawnFrontPlan plan;
 if(!prepareYawnFront(steering,damage,oldHead,input.player,input.path,plan))return reject("Yawn front: source steering refused prior head/angles");
 auto world=sampled;next.yaw=plan.actorYaw;const auto root=yawnRoot(next);
 for(uint b=0;b<49;++b){const auto &bone=bones[b];
  auto local=sampled[b];if(bone.parent!=255){auto inverse=sampled[bone.parent];if(!inverse.inverse())return reject("Yawn front: singular sampled parent matrix");local=inverse*local;}
  if(!applyYawnJoint(local,plan.controls[bone.animationId]))return reject("Yawn front: joint control refused");
  world[b]=bone.parent==255 ? root*local : world[bone.parent]*local;
 }
 const auto translate=[&](const Math::Vector3d &delta){
  //681070 ignores sub-epsilon displacement before translating bones/actor.
  if(delta.getSquareMagnitude()<=1.1920928955078125e-7f)return;
  next.position+=delta;for(auto &bone:world)bone.setPosition(bone.getPosition()+delta);
  steering.previousPosition=next.position;steering.motionFlags|=0x40;
 };
 if(!input.suspendMovement){
  const auto headDelta=oldHead-world[head].getPosition();translate(Math::Vector3d(headDelta.x(),0,headDelta.z()));
  Math::Vector3d movement=input.velocity*units;yawnRotate(movement,steering.heading);steering.velocity=movement;
  Math::Vector3d from=next.position,to=next.position+movement,resolved;from.y()=to.y()=next.position.y()+movement.y()+50;
  if(collision && !(damage.flags&0x10000)){bool contact=false;if(!collision->sweep(from,to,50,resolved,contact))return reject("Yawn front: actual root sphere owner refused");
   if(contact){if(!yawnPoint(resolved))return reject("Yawn front: nonfinite resolved root sphere point");to.x()+=yawnProduct(resolved.x()-to.x(),.30000001192092896f);to.z()+=yawnProduct(resolved.z()-to.z(),.30000001192092896f);}
  }
  translate(Math::Vector3d(to.x()-from.x(),0,to.z()-from.z()));
 }
 if(!yawnPoint(next.position))return reject("Yawn front: resolved root position exceeded bounds");
 for(const auto &bone:world)for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)if(!(fabsf(bone(r,c))<100000))return reject("Yawn front: reconstructed world bone exceeded bounds");
 actor=next;front=steering;output=world;error.clear();return true;
}
bool poseYawnMovement(const EnemyModel &model,EnemyActor &actor,YawnBodyState &body,
  YawnDamageState &damage,YawnFrontState &front,uint32 &commonFlags,float units,
  const YawnMovementInput &input,CampaignRandom &random,Common::String &error,
  const YawnBodyCollision *bodyCollision,const YawnMotionCollision *motionCollision){
 if(model.name!="em30" || actor.scale!=1){error="Unsupported original Yawn movement model";return false;}
 if(!input.playerPresent){if(!(units>0 && units<=3)){error="Invalid original Yawn movement step";return false;}error.clear();return true;}
 auto next=actor;auto tail=body;auto hit=damage;auto steering=front;auto rng=random;uint32 flags=commonFlags;
 if(!poseEnemy(model,next,error))return false;
 const auto sampled=next.bonePose;next.bonePose=actor.bonePose;Common::Array<Math::Matrix4> world;
 if(!tail.initialized){
  const auto root=yawnRoot(actor);const auto &initial=actor.bonePose.size()==49 ? actor.bonePose : sampled;
  for(uint b=0;b<49;++b){const uint id=model.bones[b].animationId;if(id>=16 && id<49)tail.previous[id-16]=(root*initial[b]).getPosition();}
  tail.initialized=true;
 }
 if(!moveYawnFront(model.bones,sampled,next,hit,steering,input,units,world,error,motionCollision))return false;
 if(!solveYawnBody(tail,model.bones,world,hit,next.position.y(),flags,units,rng,bodyCollision)){error=Common::String::format("Yawn body solver refused head%u actorY%.9g units%.9g",hit.headBone,next.position.y(),units);return false;}
 if(!skinYawnWorld(model,next,world,error)){if(error.empty())error="Yawn solved world skin refused";return false;}
 actor=next;body=tail;damage=hit;front=steering;commonFlags=flags;random=rng;error.clear();return true;
}

} }
