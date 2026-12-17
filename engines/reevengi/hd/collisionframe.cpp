/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionframe.h"
namespace Reevengi { namespace HD {
// The source performs separate SSE multiplies/adds. Keep those roundings on
// hosts that otherwise contract the expressions into fused multiply-adds.
static float product(float a,float b) {volatile float value=a*b;return value;}
static float triple(float a,float b,float c) {return product(product(a,b),c);}
CollisionTransform::CollisionTransform() {
	for(uint i=0;i<16;++i)value[i]=(i%5)==0 ? 1:0;
}
static bool validTransform(const CollisionTransform &m) {
	for(float v:m.value)if(!(v>=-1000000 && v<=1000000))return false;
	return true;
}
static bool frameInverse(const CollisionTransform &m,bool full,CollisionTransform &inverse) {
	const float *a=m.value;float *b=inverse.value;
	if(!full) {
		for(uint row=0;row<3;++row)for(uint col=0;col<3;++col)b[row*4+col]=a[col*4+row];
		for(uint col=0;col<3;++col)b[12+col]=-((product(a[12],a[col*4])+product(a[13],a[col*4+1]))+product(a[14],a[col*4+2]));
		b[3]=b[7]=b[11]=0;b[15]=1;
	} else {
		float cofactors[16];
		for(uint row=0;row<4;++row)for(uint col=0;col<4;++col) {
			float t[9];uint n=0;
			for(uint r=0;r<4;++r)if(r!=row)for(uint c=0;c<4;++c)if(c!=col)t[n++]=a[r*4+c];
			const float determinant=((((triple(t[8],t[4],t[0])+triple(t[6],t[5],t[1]))+triple(t[7],t[2],t[3]))-triple(t[2],t[4],t[6]))-triple(t[7],t[5],t[0]))-triple(t[8],t[1],t[3]);
			cofactors[col*4+row]=(row+col)&1 ? -determinant:determinant;
		}
		// Preserve the source's shared products and summation order for the
		// four determinant cofactors; reassociation changes near-singular frames.
		const float x=product(a[11],a[6]),y=product(a[7],a[10]),z=product(a[7],a[9]),w=product(a[14],a[11]);
		const float u=product(a[2],a[11]),v=product(a[3],a[10]),p=product(a[3],a[9]),q=product(a[2],a[15]);
		const float r=product(a[1],a[6]),s=product(a[2],a[7]),t=product(a[3],a[6]),h=product(a[3],a[5]);
		cofactors[0]=((((triple(a[15],a[10],a[5])+product(a[13],x))+product(a[14],z))-product(y,a[13]))-product(w,a[5]))-triple(a[15],a[6],a[9]);
		cofactors[1]=product(q,a[9])-((((product(a[15],product(a[1],a[10]))+product(u,a[13]))+product(a[14],p))-product(v,a[13]))-product(a[1],w));
		cofactors[2]=((((product(a[15],r)+product(s,a[13]))+product(a[14],h))-product(t,a[13]))-triple(a[1],a[14],a[7]))-product(q,a[5]);
		cofactors[3]=product(u,a[5])-((((product(a[11],r)+product(s,a[9]))+product(a[10],h))-product(t,a[9]))-product(a[1],y));
		const float determinant=((product(a[12],cofactors[3])+product(a[8],cofactors[2]))+product(a[0],cofactors[0]))+product(a[4],cofactors[1]);
		if(determinant==0)inverse=CollisionTransform();
		else {const float scale=1.f/determinant;for(uint i=0;i<16;++i)b[i]=product(cofactors[i],scale);}
	}
	return validTransform(inverse);
}
bool assignCollisionFrame(CollisionFrame &frame,const CollisionTransform *matrix,
		byte stationaryHint,bool automatic,uint &status) {
	CollisionFrame next=frame;uint code=0;
	if(!matrix) {
		code=frame.transformed ? (frame.stationary ? 2:4):0;
		next.transformed=false;next.stationary=1;
		for(uint i=0;i<3;++i)next.matrix[i]=next.inverse[i]=CollisionTransform();
	} else {
		if(!validTransform(*matrix))return false;
		byte hint=stationaryHint,stationary=hint;
		if(automatic) {
			if(!hint) {
				hint=1;
				for(uint i=0;i<16;++i)if(!(fabsf(matrix->value[i]-frame.matrix[0].value[i])<=1.1920928955078125e-7f)){hint=0;break;}
			}
			stationary=frame.autoHold|hint;
		}
		if(!frame.transformed)code=stationary ? 1:3;
		else if(frame.stationary && !stationary)code=5;
		else if(!frame.stationary && stationary)code=6;
		next.transformed=true;next.stationary=stationary;
		if(stationary) {
			if(!hint)next.autoHold=0;
			next.matrix[0]=*matrix;
			if(!frameInverse(*matrix,next.fullInverse,next.inverse[0]))return false;
			for(uint i=1;i<3;++i){next.matrix[i]=next.matrix[0];next.inverse[i]=next.inverse[0];}
		} else {
			next.matrix[2]=frame.matrix[0];next.inverse[2]=frame.inverse[0];next.matrix[0]=*matrix;
			for(uint i=0;i<16;++i)next.matrix[1].value[i]=product(matrix->value[i]-next.matrix[2].value[i],.5f)+next.matrix[2].value[i];
			if(!frameInverse(next.matrix[0],next.fullInverse,next.inverse[0]) || !frameInverse(next.matrix[1],next.fullInverse,next.inverse[1]))return false;
		}
	}
	frame=next;status=code;return true;
}
static bool transformedBounds(const CollisionBox &local,const CollisionTransform &matrix,CollisionBox &world) {
	const auto center=(local.maximum+local.minimum)*.5f,extent=local.maximum-center;
	const float *m=matrix.value;float length[3];Math::Vector3d basis[3];
	for(uint i=0;i<3;++i) {
		const float *row=m+i*4;
		const float squared=(product(row[0],row[0])+product(row[1],row[1]))+(product(row[3],row[3])+product(row[2],row[2]));
		length[i]=sqrtf(squared);
		if(!(length[i]>0))return false;
		const float scale=1.f/length[i];basis[i]=Math::Vector3d(product(row[0],scale),product(row[1],scale),product(row[2],scale));
	}
	const Math::Vector3d scaled(product(extent.x(),length[0]),product(extent.y(),length[1]),product(extent.z(),length[2]));
	Math::Vector3d origin;
	for(uint a=0;a<3;++a)origin.getData()[a]=(product(center.y(),basis[1].getData()[a])+product(center.x(),basis[0].getData()[a]))+(product(center.z(),basis[2].getData()[a])+m[12+a]);
	for(uint corner=0;corner<8;++corner) {
		Math::Vector3d point;
		for(uint a=0;a<3;++a)point.getData()[a]=((product(corner&1 ? scaled.x():-scaled.x(),basis[0].getData()[a])+product(corner&2 ? scaled.y():-scaled.y(),basis[1].getData()[a]))+product(corner&4 ? scaled.z():-scaled.z(),basis[2].getData()[a]))+origin.getData()[a];
		if(!corner)world.minimum=world.maximum=point;
		else for(uint a=0;a<3;++a){world.minimum.getData()[a]=MIN(world.minimum.getData()[a],point.getData()[a]);world.maximum.getData()[a]=MAX(world.maximum.getData()[a],point.getData()[a]);}
	}
	return true;
}
bool collisionFrameBounds(const CollisionBox &local,const CollisionFrame &frame,CollisionBox &world) {
	for(uint a=0;a<3;++a)if(!(local.minimum.getData()[a]>=-1000000 && local.maximum.getData()[a]<=1000000 && local.minimum.getData()[a]<=local.maximum.getData()[a]))return false;
	CollisionBox next=local;
	if(frame.transformed) {
		if(!validTransform(frame.matrix[0]) || !transformedBounds(local,frame.matrix[0],next))return false;
		if(!frame.stationary) {
			CollisionBox previous;if(!validTransform(frame.matrix[2]) || !transformedBounds(local,frame.matrix[2],previous))return false;
			for(uint a=0;a<3;++a){next.minimum.getData()[a]=MIN(next.minimum.getData()[a],previous.minimum.getData()[a]);next.maximum.getData()[a]=MAX(next.maximum.getData()[a],previous.maximum.getData()[a]);}
		}
	}
	world=next;return true;
}
} }
