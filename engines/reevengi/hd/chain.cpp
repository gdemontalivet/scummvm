/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/chain.h"
#include "engines/reevengi/hd/animation.h"
#include "common/endian.h"
namespace Reevengi {
namespace HD {
static bool chainFloat(float value) { return value>=-1000000 && value<=1000000; }
static bool chainVector(const byte *p,Math::Vector3d &out) {
	for (uint i=0;i<3;++i) {
		const float value=READ_LE_FLOAT32(p+i*4); if (!chainFloat(value)) return false;
		out.getData()[i]=value;
	}
	return true;
}
bool decodeChain(const Common::Array<byte> &data,ChainDefinition &definition,Common::String &error) {
	error="Unsupported or malformed CTC v22 chain";
	if (data.size()<60 || memcmp(data.data(),"CTC\0",4) || READ_LE_UINT32(data.data()+4)!=22) return false;
	const uint groups=READ_LE_UINT32(data.data()+16), nodes=READ_LE_UINT32(data.data()+20);
	if (!groups || groups>256 || !nodes || nodes>4096 || uint64(60)+groups*80+nodes*96!=data.size()) return false;
	ChainDefinition parsed; parsed.callbackFlags48=READ_LE_UINT32(data.data()+8); parsed.callbackPriority50=READ_LE_UINT32(data.data()+12); parsed.attributes=READ_LE_UINT32(data.data()+24);
	float *values[]={&parsed.step,&parsed.gravityScale,&parsed.damping,&parsed.translationForce,&parsed.springScale,&parsed.windScale};
	for (uint i=0;i<6;++i) {
		*values[i]=READ_LE_FLOAT32(data.data()+28+i*4); if (!chainFloat(*values[i])) return false;
		parsed.iterations[i]=data[52+i];
	}
	if (!(parsed.step>0 && parsed.step<=1)) return false;
	uint first=0;
	for (uint g=0;g<groups;++g) {
		const byte *p=data.data()+60+g*80; ChainGroup group;
		group.first=first; group.count=READ_LE_UINT32(p);
		if (!group.count || group.count>256 || uint64(first)+group.count>nodes) return false;
		group.attributes=READ_LE_UINT32(p+4); group.collisionFilter=READ_LE_UINT32(p+8);
		group.categories[0]=READ_LE_UINT32(p+12); group.categories[1]=READ_LE_UINT32(p+16);
		if (!chainVector(p+32,group.gravity)) return false;
		for (uint i=0;i<7;++i) { group.parameters[i]=READ_LE_FLOAT32(p+48+i*4); if (!chainFloat(group.parameters[i])) return false; }
		first+=group.count; parsed.groups.push_back(group);
	}
	if (first!=nodes) return false;
	for (uint n=0;n<nodes;++n) {
		const byte *p=data.data()+60+groups*80+n*96; ChainNode node;
		node.animationId=p[0]; memcpy(node.flags,p+1,7);
		node.radius=READ_LE_FLOAT32(p+8); node.angleLimit=READ_LE_FLOAT32(p+80);
		node.parameters[0]=READ_LE_FLOAT32(p+84); node.parameters[1]=READ_LE_FLOAT32(p+88);
		if (node.animationId==255 || !(node.radius>=0 && node.radius<10000 && node.angleLimit>=0 && node.angleLimit<1000000) ||
		    !chainFloat(node.parameters[0]) || !chainFloat(node.parameters[1])) return false;
		for (uint r=0;r<4;++r) for (uint c=0;c<4;++c) {
			const float value=READ_LE_FLOAT32(p+16+(c*4+r)*4); if (!chainFloat(value)) return false;
			node.frame(r,c)=value;
		}
		if (fabsf(node.frame(3,0))>0.0001f || fabsf(node.frame(3,1))>0.0001f ||
		    fabsf(node.frame(3,2))>0.0001f || fabsf(node.frame(3,3)-1)>0.0001f) return false;
		parsed.nodes.push_back(node);
	}
	definition=parsed; error.clear(); return true;
}
bool decodeChainCollisions(const Common::Array<byte> &data,Common::Array<ChainCollision> &collisions,Common::String &error) {
	error="Unsupported or malformed CCL chain collisions";
	if (data.size()<16 || memcmp(data.data(),"CCL\0",4) || READ_LE_UINT32(data.data()+4)!=0x80618) return false;
	const uint count=READ_LE_UINT32(data.data()+8);
	if (count>4096 || uint64(16)+count*64!=data.size() || READ_LE_UINT32(data.data()+12)!=count*64) return false;
	Common::Array<ChainCollision> parsed;
	for (uint i=0;i<count;++i) {
		const byte *p=data.data()+16+i*64; ChainCollision collision;
		collision.attributes=READ_LE_UINT32(p); collision.boneA=READ_LE_UINT16(p+4); collision.boneB=READ_LE_UINT16(p+6); collision.type=p[8];
		collision.radius=READ_LE_FLOAT32(p+44);
		if (collision.boneA>=255 || (collision.type==1 && collision.boneB>=255) || collision.type>1 || !(collision.radius>=0 && collision.radius<10000) ||
		    !chainVector(p+16,collision.offsetA) || !chainVector(p+32,collision.offsetB)) return false;
		parsed.push_back(collision);
	}
	collisions=parsed; error.clear(); return true;
}
bool bindChainSkeleton(const ChainDefinition &definition,const Common::Array<PlayerBone> &bones,ChainBinding &binding,Common::String &error) {
	error="Chain node or collision bone is absent from the model";
	if (definition.groups.empty() || definition.nodes.empty() || bones.empty() || bones.size()>256) return false;
	int mapping[256]; for (uint i=0;i<256;++i) mapping[i]=-1;
	for (uint b=0;b<bones.size();++b) {
		if (bones[b].animationId==255 || mapping[bones[b].animationId]>=0 || (bones[b].parent!=255 && bones[b].parent>=b)) return false;
		mapping[bones[b].animationId]=b;
	}
	ChainBinding parsed; uint first=0;
	for (uint g=0;g<definition.groups.size();++g) {
		const ChainGroup &group=definition.groups[g];
		if (!group.count || group.first!=first || uint64(first)+group.count>definition.nodes.size()) return false;
		bool used[256]={};
		for (uint n=first;n<first+group.count;++n) {
			const uint id=definition.nodes[n].animationId; if (mapping[id]<0 || used[id]) return false;
			used[id]=true; parsed.nodes.push_back(mapping[id]);
		}
		first+=group.count;
	}
	if (first!=definition.nodes.size()) return false;
	for (uint i=0;i<definition.collisions.size();++i) {
		const ChainCollision &collision=definition.collisions[i];
		if (collision.type>1 || collision.boneA>=255 || mapping[collision.boneA]<0 ||
		    (collision.type==1 && (collision.boneB>=255 || mapping[collision.boneB]<0))) return false;
		parsed.collisionA.push_back(mapping[collision.boneA]);
		parsed.collisionB.push_back(mapping[collision.type==1 ? collision.boneB : collision.boneA]);
	}
	binding=parsed; error.clear(); return true;
}
static float chainProduct(float a,float b) { volatile float value=a*b; return value; }
static bool chainPointValid(const ChainPoint &point) {
	for (uint c=0;c<3;++c) if (!chainFloat(point.position.getData()[c]) || !chainFloat(point.previous.getData()[c])) return false;
	return point.length>=0 && point.length<1000000;
}
bool solveChainStretch(const ChainDefinition &definition,uint groupIndex,Common::Array<ChainPoint> &points) {
	if (groupIndex>=definition.groups.size() || definition.nodes.size()!=points.size()) return false;
	const ChainGroup &group=definition.groups[groupIndex]; const uint32 flags=group.attributes;
	if (!group.count || group.count>256 || uint64(group.first)+group.count>points.size()) return false;
	for (uint n=group.first;n<group.first+group.count;++n) {
		const ChainNode &node=definition.nodes[n];
		if (!chainPointValid(points[n]) || !chainFloat(node.parameters[0]) || !chainFloat(node.parameters[1])) return false;
	}
	Common::Array<ChainPoint> next=points;
	for (uint edge=1;edge<group.count;++edge) {
		const uint index=group.first+((flags&0x20000) ? group.count-edge : edge);
		ChainPoint &a=next[index-1], &b=next[index];
		const ChainNode &na=definition.nodes[index-1], &nb=definition.nodes[index];
		const Math::Vector3d delta=a.position-b.position;
		const float lengthSquared=chainProduct(a.length,a.length);
		const float denominator=(chainProduct(delta.y(),delta.y())+chainProduct(delta.x(),delta.x()))+(chainProduct(delta.z(),delta.z())+lengthSquared);
		if (!(denominator>0)) return false;
		// The original rational correction is not a normalized distance
		// projection. Replacing it with (distance-length)/distance differs.
		const float factor=lengthSquared/denominator-0.5f, coefficient=na.parameters[1];
		if ((flags&0x40000) && factor>=0) continue;
		Math::Vector3d correction, scaled;
		for (uint c=0;c<3;++c) {
			scaled.getData()[c]=chainProduct(delta.getData()[c],factor);
			correction.getData()[c]=chainProduct(coefficient,scaled.getData()[c]);
		}
		const bool pinnedA=na.flags[1]!=0, pinnedB=nb.flags[1]!=0;
		if (pinnedA && pinnedB) continue;
		if (pinnedA || (!pinnedB && (flags&0x1000))) {
			b.position-=correction; b.position-=correction;
		} else if (pinnedB) {
			a.position+=correction; a.position+=correction;
		} else {
			Math::Vector3d ca=correction, cb=correction;
			const float sum=na.parameters[0]+nb.parameters[0];
			if (sum!=0) {
				const float inverse=1/sum;
				const float wa=chainProduct(nb.parameters[0]+nb.parameters[0],inverse);
				const float wb=chainProduct(na.parameters[0]+na.parameters[0],inverse);
				for (uint c=0;c<3;++c) { ca.getData()[c]=chainProduct(wa,correction.getData()[c]); cb.getData()[c]=chainProduct(wb,correction.getData()[c]); }
			}
			if (!(flags&0x400)) { a.position+=ca; b.position-=cb; }
			else if (!(flags&0x20000)) {
				a.previous-=ca; b.previous-=ca;
				for (uint c=0;c<3;++c) b.position.getData()[c]-=chainProduct(coefficient+coefficient,scaled.getData()[c]);
			}
		}
	}
	for (uint n=group.first;n<group.first+group.count;++n) if (!chainPointValid(next[n])) return false;
	points=next; return true;
}
bool advanceChainForces(const ChainDefinition &definition,uint groupIndex,const ChainForceInput &input,Common::Array<ChainPoint> &points) {
	if (groupIndex>=definition.groups.size() || points.size()!=definition.nodes.size() ||
	    !(input.delta>0 && input.delta<=1 && input.previousDelta>0 && input.previousDelta<=1 && definition.step>0 && definition.step<=1) ||
	    (definition.attributes&(4|0x40))) return false;
	const ChainGroup &group=definition.groups[groupIndex];
	if (!group.count || group.count>256 || uint64(group.first)+group.count>points.size() || (group.attributes&0x200)) return false;
	const float controls[]={definition.gravityScale,definition.damping,definition.translationForce,definition.windScale,
		group.parameters[0],group.parameters[1],group.parameters[3],group.parameters[4]};
	for (float value:controls) if (!chainFloat(value)) return false;
	for (uint c=0;c<3;++c) if (!chainFloat(group.gravity.getData()[c]) || !chainFloat(input.wind.getData()[c])) return false;
	for (uint n=group.first;n<group.first+group.count;++n) if (!chainPointValid(points[n]) || !chainFloat(points[n].windScale)) return false;
	if (group.attributes&0x800) return true;
	Common::Array<ChainPoint> next=points;
	const float squared=chainProduct(input.delta,input.delta), ratio=input.delta/input.previousDelta;
	const float gravity=chainProduct(squared,definition.gravityScale);
	const float wind=chainProduct(definition.windScale,group.parameters[3]);
	float damping=chainProduct(1-definition.damping,1-group.parameters[0]);
	const bool scaled=(definition.attributes&0x200)!=0;
	if (scaled) damping=chainProduct(chainProduct(input.delta/definition.step,1-damping),0.5f);
	const float limit=chainProduct(input.delta,group.parameters[4]);
	Math::Vector3d transfer;
	for (uint offset=0;offset<group.count;++offset) {
		const uint n=group.first+offset; ChainPoint &point=next[n];
		point.beforeForces=point.position;
		if (definition.nodes[n].flags[1]) continue;
		if (offset==1 && definition.nodes[group.first].flags[1]) {
			ChainPoint &root=next[group.first];
			const float coefficient=1-chainProduct(definition.translationForce,group.parameters[1]);
			transfer=root.position-root.previous;
			for (uint c=0;c<3;++c) transfer.getData()[c]=chainProduct(transfer.getData()[c],coefficient);
			root.previous=root.position;
		}
		point.position+=transfer; point.previous+=transfer;
		Math::Vector3d displacement;
		for (uint c=0;c<3;++c) {
			const float velocity=point.position.getData()[c]-point.previous.getData()[c];
			const float acceleration=chainProduct(gravity,group.gravity.getData()[c]);
			float step;
			if (!scaled) step=chainProduct(chainProduct(velocity,ratio),damping)+acceleration;
			else step=chainProduct(chainProduct(chainProduct(velocity,1-damping),ratio)+acceleration,1/(1+damping));
			float external=0;
			if (wind!=0) {
				const float coefficient=chainProduct(chainProduct(chainProduct(wind,point.windScale),squared),0.5f);
				external=chainProduct(coefficient,input.wind.getData()[c]);
			}
			displacement.getData()[c]=step+external;
		}
		point.previous=point.position;
		if (group.attributes&0x2000) {
			const float distance=chainProduct(displacement.y(),displacement.y())+chainProduct(displacement.x(),displacement.x())+chainProduct(displacement.z(),displacement.z());
			if (distance!=0 && chainProduct(limit,limit)<distance) {
				const float scale=limit/sqrtf(distance);
				for (uint c=0;c<3;++c) displacement.getData()[c]=chainProduct(displacement.getData()[c],scale);
			}
		}
		point.position+=displacement;
	}
	for (uint n=group.first;n<group.first+group.count;++n) if (!chainPointValid(next[n])) return false;
	points=next; return true;
}
static bool chainPositionValid(const Math::Vector3d &position) {
	return chainFloat(position.x()) && chainFloat(position.y()) && chainFloat(position.z());
}
static float chainSquared(const Math::Vector3d &v) {
	return (chainProduct(v.y(),v.y())+chainProduct(v.x(),v.x()))+chainProduct(v.z(),v.z());
}
static float chainDot(const Math::Vector3d &a,const Math::Vector3d &b) {
	return (chainProduct(a.y(),b.y())+chainProduct(a.x(),b.x()))+chainProduct(a.z(),b.z());
}
static Math::Vector3d chainCross(const Math::Vector3d &a,const Math::Vector3d &b) {
	return Math::Vector3d(chainProduct(a.y(),b.z())-chainProduct(a.z(),b.y()),
		chainProduct(a.z(),b.x())-chainProduct(a.x(),b.z()),chainProduct(a.x(),b.y())-chainProduct(a.y(),b.x()));
}
static Math::Vector3d chainScaled(const Math::Vector3d &value,float scale) {
	return Math::Vector3d(chainProduct(value.x(),scale),chainProduct(value.y(),scale),chainProduct(value.z(),scale));
}
bool buildChainCapsules(const ChainDefinition &definition,const ChainBinding &binding,const Common::Array<Math::Matrix4> &bones,
		float scale,Common::Array<ChainCapsule> &capsules) {
	if (!(scale>0 && scale<1000) || definition.collisions.size()!=binding.collisionA.size() ||
	    definition.collisions.size()!=binding.collisionB.size()) return false;
	Common::Array<ChainCapsule> parsed;
	for (uint i=0;i<definition.collisions.size();++i) {
		const ChainCollision &collision=definition.collisions[i];
		if (collision.type>1 || binding.collisionA[i]>=bones.size() || binding.collisionB[i]>=bones.size() ||
		    !(collision.radius>=0 && collision.radius<10000) || !chainPositionValid(collision.offsetA) ||
		    (collision.type==1 && !chainPositionValid(collision.offsetB))) return false;
		ChainCapsule capsule; capsule.radius=chainProduct(scale,collision.radius);
		for (uint endpoint=0;endpoint<(collision.type==1 ? 2U : 1U);++endpoint) {
			const Math::Matrix4 &matrix=bones[endpoint ? binding.collisionB[i] : binding.collisionA[i]];
			for (uint r=0;r<4;++r) for (uint c=0;c<4;++c) if (!chainFloat(matrix(r,c))) return false;
			const Math::Vector3d offset=chainScaled(endpoint ? collision.offsetB : collision.offsetA,scale);
			Math::Vector3d point;
			for (uint c=0;c<3;++c) point.getData()[c]=((chainProduct(matrix(c,1),offset.y())+chainProduct(matrix(c,0),offset.x()))+
				chainProduct(matrix(c,2),offset.z()))+matrix(c,3);
			if (!chainPositionValid(point)) return false;
			if (endpoint) capsule.end=point; else capsule.start=point;
		}
		if (!collision.type) capsule.end=capsule.start;
		parsed.push_back(capsule);
	}
	capsules=parsed; return true;
}
bool chainCapsuleContact(const ChainCapsule &capsule,const Math::Vector3d &position,float radius,ChainContact &contact) {
	if (!chainPositionValid(capsule.start) || !chainPositionValid(capsule.end) || !chainPositionValid(position) ||
	    !(capsule.radius>=0 && capsule.radius<1000000 && radius>=0 && radius<1000000)) return false;
	const float epsilon=1.1920928955078125e-7f, coincidentThreshold=0.0010000000474974513f;
	const Math::Vector3d axis=capsule.end-capsule.start, relative=position-capsule.start;
	const float axisSquared=chainSquared(axis), combined=capsule.radius+radius;
	Math::Vector3d normal; float distance=0; bool hit;
	if (axisSquared<epsilon) {
		const float squared=chainSquared(relative); hit=squared<=chainProduct(combined,combined);
		normal=Math::Vector3d(1,0,0);
		if (squared>=coincidentThreshold) { distance=sqrtf(squared); normal=chainScaled(relative,1/distance); }
	} else {
		const Math::Vector3d unit=chainScaled(axis,1/sqrtf(axisSquared));
		float projection=MIN(chainDot(unit,relative),chainDot(unit,axis));
		if (projection<=0) projection=0; // Source selects positive zero at the lower endpoint.
		const Math::Vector3d residual=relative-chainScaled(unit,projection);
		const float squared=chainSquared(residual);
		const Math::Vector3d closest=capsule.start+chainScaled(unit,projection);
		normal=position-closest;
		if (squared<coincidentThreshold) normal=chainCross(chainCross(unit,normal),unit);
		const float length=sqrtf(chainSquared(normal));
		if (length>=epsilon) normal=chainScaled(normal,1/length);
		distance=sqrtf(squared); hit=distance-combined<=0;
	}
	ChainContact parsed; parsed.hit=hit; parsed.separation=distance-combined;
	parsed.point=position-chainScaled(normal,radius); parsed.normal=normal*-1;
	if (!chainPositionValid(parsed.point) || !chainPositionValid(parsed.normal) || !chainFloat(parsed.separation)) return false;
	contact=parsed; return true;
}
bool applyChainContact(const ChainDefinition &definition,uint groupIndex,uint nodeIndex,const Math::Vector3d &correction,ChainPoint &point) {
	if (groupIndex>=definition.groups.size() || nodeIndex>=definition.nodes.size() || !chainPointValid(point) || !chainPositionValid(correction)) return false;
	const ChainGroup &group=definition.groups[groupIndex];
	if (nodeIndex<group.first || uint64(nodeIndex)>=uint64(group.first)+group.count || !chainFloat(definition.reflectionScale) ||
	    !chainFloat(group.parameters[5]) || !chainFloat(group.parameters[6])) return false;
	if (definition.nodes[nodeIndex].flags[1]) return true;
	const float epsilon=1.1920928955078125e-7f, threshold=0.0010000000474974513f;
	ChainPoint next=point;
	Math::Vector3d velocity=next.position-next.previous;
	if (group.parameters[6]!=0 && chainDot(velocity,correction)<0) {
		Math::Vector3d normal=correction; float length=sqrtf(chainSquared(normal));
		if (length>=epsilon) normal=chainScaled(normal,1/length);
		Math::Vector3d tangent=chainCross(velocity,normal); length=sqrtf(chainSquared(tangent));
		if (length>=epsilon) tangent=chainScaled(tangent,1/length);
		const Math::Vector3d second=chainCross(tangent,normal), relative=next.previous-next.position;
		const float a=chainDot(second,relative), b=chainDot(normal,relative), c=chainDot(tangent,relative);
		const float coefficient=1-chainProduct(group.parameters[6],definition.reflectionScale);
		for (uint axis=0;axis<3;++axis) {
			float value=chainProduct(second.getData()[axis],a)+chainProduct(-b,normal.getData()[axis]);
			value+=chainProduct(tangent.getData()[axis],c); value+=next.position.getData()[axis]; value+=correction.getData()[axis];
			value+=chainProduct(coefficient,chainProduct(b,normal.getData()[axis]));
			next.previous.getData()[axis]=value;
		}
	}
	next.position+=correction;
	if (group.parameters[5]!=0) {
		velocity=next.position-next.previous;
		const float velocitySquared=chainSquared(velocity), correctionSquared=chainSquared(correction);
		if (velocitySquared>threshold && correctionSquared>threshold) {
			const float length=sqrtf(velocitySquared);
			const Math::Vector3d unit=chainScaled(velocity,1/length), normal=chainScaled(correction,1/sqrtf(correctionSquared));
			const float factor=1-fabsf(chainDot(normal,unit));
			if (factor>threshold) {
				const Math::Vector3d tangent=chainCross(chainCross(unit,normal),normal);
				const float inverse=1/sqrtf(chainSquared(tangent));
				const float magnitude=chainProduct(chainProduct(group.parameters[5],factor),length);
				for (uint axis=0;axis<3;++axis) next.previous.getData()[axis]-=chainProduct(chainProduct(tangent.getData()[axis],inverse),magnitude);
			}
		}
	}
	if (!chainPointValid(next)) return false;
	point=next; return true;
}
bool resolveChainBodyContacts(const ChainDefinition &definition,uint groupIndex,const Common::Array<ChainCapsule> &capsules,
		Common::Array<ChainPoint> &points) {
	if (groupIndex>=definition.groups.size() || points.size()!=definition.nodes.size() || capsules.size()!=definition.collisions.size()) return false;
	const ChainGroup &group=definition.groups[groupIndex];
	if (!group.count || group.count>256 || uint64(group.first)+group.count>points.size()) return false;
	for (uint n=group.first;n<group.first+group.count;++n) {
		const ChainNode &node=definition.nodes[n];
		if (!chainPointValid(points[n]) || !(node.radius>=0 && node.radius<10000) || (node.radius && node.flags[5]>1)) return false;
	}
	Common::Array<ChainPoint> next=points;
	for (uint n=group.first;n<group.first+group.count;++n) {
		const ChainNode &node=definition.nodes[n]; if (!node.radius || node.flags[5]!=1) continue;
		// 0x933c10 captures the sphere once per node, not after each body
		// capsule response. Preserve that ordering for overlapping colliders.
		const Math::Vector3d query=next[n].position;
		for (uint c=0;c<capsules.size();++c) {
			ChainContact contact; if (!chainCapsuleContact(capsules[c],query,node.radius,contact)) return false;
			if (!contact.hit) continue;
			next[n].contactFlags|=2;
			if (!applyChainContact(definition,groupIndex,n,chainScaled(contact.normal,contact.separation),next[n])) return false;
		}
	}
	points=next; return true;
}
bool resolveChainSelfContacts(const ChainDefinition &definition,uint groupIndex,float scale,Common::Array<ChainPoint> &points) {
	if (groupIndex>=definition.groups.size() || points.size()!=definition.nodes.size() || !(scale>0 && scale<1000)) return false;
	const ChainGroup &group=definition.groups[groupIndex];
	if (!group.count || group.count>256 || uint64(group.first)+group.count>points.size()) return false;
	for (uint n=group.first;n<group.first+group.count;++n) {
		const ChainNode &node=definition.nodes[n];
		if (!chainPointValid(points[n]) || !(node.radius>=0 && node.radius<10000) || !chainFloat(node.parameters[0]) ||
		    (node.radius && node.flags[5]>1)) return false;
	}
	Common::Array<ChainPoint> next=points;
	for (uint offset=0;offset+2<group.count;++offset) {
		const uint a=group.first+offset; const ChainNode &nodeA=definition.nodes[a];
		if (!nodeA.radius || nodeA.flags[5]!=1) continue;
		// 0x9357a0 snapshots the first sphere once, while each later sphere
		// reads its current position. Do not re-query a after each correction.
		ChainCapsule first; first.start=first.end=next[a].position; first.radius=chainProduct(scale,nodeA.radius);
		for (uint b=a+2;b<group.first+group.count;++b) {
			const ChainNode &nodeB=definition.nodes[b]; if (!nodeB.radius) continue;
			ChainContact contact;
			if (!chainCapsuleContact(first,next[b].position,chainProduct(scale,nodeB.radius),contact)) return false;
			if (!contact.hit) continue;
			next[a].contactFlags|=1; next[b].contactFlags|=1;
			const float sum=nodeB.parameters[0]+nodeA.parameters[0];
			const float ratio=sum!=0 ? nodeB.parameters[0]/sum : 0.5f;
			const float firstCorrection=chainProduct(contact.separation,ratio), secondCorrection=contact.separation-firstCorrection;
			const Math::Vector3d outward=contact.normal*-1;
			if (!nodeA.flags[1]) next[a].position+=chainScaled(outward,firstCorrection);
			if (!nodeB.flags[1]) next[b].position-=chainScaled(outward,secondCorrection);
		}
	}
	for (uint n=group.first;n<group.first+group.count;++n) if (!chainPointValid(next[n])) return false;
	points=next; return true;
}
bool finalizeChainFrames(const ChainDefinition &definition,uint groupIndex,const Math::Matrix4 &reference,
	bool normalizeReference,const Common::Array<ChainPoint> &points,Common::Array<ChainFrame> &frames) {
	if (groupIndex>=definition.groups.size() || points.size()!=definition.nodes.size() || frames.size()!=points.size() ||
	    (definition.attributes&0x1000)) return false;
	const ChainGroup &group=definition.groups[groupIndex];
	if (!group.count || group.count>256 || uint64(group.first)+group.count>points.size()) return false;
	for (uint r=0;r<4;++r) for (uint c=0;c<4;++c) if (!chainFloat(reference(r,c))) return false;
	for (uint n=group.first;n<group.first+group.count;++n) {
		if (!chainPointValid(points[n]) || !chainPositionValid(frames[n].restDirection) || !chainFloat(frames[n].currentLength)) return false;
		for (uint c=0;c<4;++c) if (!chainFloat(frames[n].rotation.getData()[c])) return false;
		for (uint r=0;r<4;++r) for (uint c=0;c<4;++c) if (!chainFloat(frames[n].frame(r,c))) return false;
	}
	Common::Array<ChainFrame> next=frames; Math::Matrix4 axes=reference;
	for (uint edge=1;edge<group.count;++edge) {
		const uint a=group.first+edge-1,b=a+1;
		const Math::Vector3d delta=points[b].position-points[a].position;
		const float length=sqrtf(chainSquared(delta)); next[b].currentLength=length;
		Math::Quaternion q;
		if (length>1.1920928955078125e-7f) {
			const Math::Vector3d &rest=frames[a].restDirection; Math::Vector3d direction;
			for (uint c=0;c<3;++c) direction.getData()[c]=(chainProduct(rest.y(),axes(c,1))+chainProduct(axes(c,0),rest.x()))+chainProduct(rest.z(),axes(c,2));
			if (normalizeReference) {
				const float squared=chainSquared(direction); if (!(squared>0)) return false;
				direction=chainScaled(direction,1/sqrtf(squared));
			}
			const Math::Vector3d target=chainScaled(delta,1/length);
			const float dot=chainDot(direction,target);
			if (dot>=-0.9990000128746033f) {
				const float s=sqrtf((dot+dot)+2); if (!(s>0)) return false;
				const Math::Vector3d xyz=chainScaled(chainCross(direction,target),1/s);
				q=Math::Quaternion(xyz.x(),xyz.y(),xyz.z(),chainProduct(s,0.5f));
			} else {
				Math::Vector3d axis(1,0,0);
				if (fabsf(direction.x())>=0.009999999776482582f) axis=fabsf(direction.y())<0.009999999776482582f ? Math::Vector3d(0,1,0) : Math::Vector3d(0,0,1);
				Math::Vector3d xyz=chainCross(direction,axis);
				const float squared=chainSquared(xyz); if (!(squared>0)) return false;
				xyz=chainScaled(xyz,1/sqrtf(squared));
				q=Math::Quaternion(xyz.x(),xyz.y(),xyz.z(),-4.371138828673793e-8f);
			}
		}
		next[a].rotation=q;
		// Preserve the source quaternion expansion and Y/X/Z addition order.
		// Generic quaternion/matrix helpers can normalize or reassociate it.
		const float x=q.x(),y=q.y(),z=q.z(),w=q.w(),xx=x+x,yy=y+y,zz=z+z;
		const float xw=chainProduct(xx,w),xs=chainProduct(xx,x);
		float rotation[3][3];
		rotation[0][0]=1-(chainProduct(zz,z)+chainProduct(yy,y));
		rotation[0][1]=chainProduct(yy,x)-chainProduct(zz,w);
		rotation[0][2]=chainProduct(zz,x)+chainProduct(yy,w);
		rotation[1][0]=chainProduct(yy,x)+chainProduct(zz,w);
		rotation[1][1]=1-(chainProduct(zz,z)+xs);
		rotation[1][2]=chainProduct(zz,y)-xw;
		rotation[2][0]=chainProduct(zz,x)-chainProduct(yy,w);
		rotation[2][1]=chainProduct(zz,y)+xw;
		rotation[2][2]=1-(chainProduct(yy,y)+xs);
		Math::Matrix4 transported=axes;
		for (uint r=0;r<3;++r) for (uint c=0;c<3;++c)
			transported(r,c)=(chainProduct(rotation[r][1],axes(1,c))+chainProduct(rotation[r][0],axes(0,c)))+chainProduct(rotation[r][2],axes(2,c));
		for (uint r=0;r<4;++r) for (uint c=0;c<3;++c) {
			if (!chainFloat(transported(r,c))) return false;
			next[a].frame(r,c)=transported(r,c);
		}
		if (!chainFloat(length)) return false;
		axes=transported;
	}
	const uint tail=group.first+group.count-1;
	if (group.count>1 && !definition.nodes[tail].flags[2]) {
		for (uint r=0;r<4;++r) for (uint c=0;c<3;++c) next[tail].frame(r,c)=next[tail-1].frame(r,c);
		next[tail].rotation=Math::Quaternion();
	}
	frames=next; return true;
}
} // namespace HD
} // namespace Reevengi
