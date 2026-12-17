/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_MOVABLEPUSHPOSTSOURCE_H
#define REEVENGI_HD_MOVABLEPUSHPOSTSOURCE_H
#include "engines/reevengi/hd/movablepushsource.h"
#include "engines/reevengi/hd/push.h"
namespace Reevengi { namespace HD {
// Exact68D6E0 snapshot. motion uses the SECOND4EC600 lookup's reader/sex;
// player represents the first retained handle. Original may retain the first
// pointer even if second lookup returns null. Sourcevalid clocks only.
struct MovablePushFrame {
 MovablePushPlayer player;
 uint32 phase=0;
 PushMotionSample motion;
 bool secondPlayerPresent=true;
};
struct MovablePushPostHost:MovablePushAdmissionHost {
 // Six independent originalplayer virtual50(-1) reads, in sourceorder.
 virtual void playerMatrix(float (&matrix)[16])=0;
 //4719D0 alwaysinitializesout toend; returnboolean is ignored by68D6E0.
 // Preserve literal4719D0 selection: it re-squares the prior squared distance;
 // this is not a corrected generic nearest-hit query.
 virtual void probeActorSegment4719d0(const Math::Vector3d &start,const Math::Vector3d &end,uint32 argument,Math::Vector3d &out)=0;
 virtual void releasePlayer6a4960()=0;
};
Math::Vector3d originalMovablePlayerProbePoint(const float (&matrix)[16],int side,bool forward);
// Full68D6E0 controlflow with existing sourceverified motionprefix. Returns
// false only if the bounded native prefix rejects a malformed inputsnapshot.
// Queries mustsynchronize the actor's moved world/shape/registry before testing.
bool originalMovablePushFrame(MovablePushActor &actor,const MovablePushFrame &frame,MovablePushPostHost &host);
struct MovableContactCandidate {
 void *actor=nullptr;
 int32 health=0;
 Math::Vector3d position;
 float halfZ=0;
};
struct MovableActorContactHost {
 virtual ~MovableActorContactHost(){}
 //791A10(7FFFFFFF,3FFFFFFF,0,0,10,0,1,1,0,1),
 //then791DF0(group1,attr800,bucket1,1),beforeanyyaw/actor read.
 virtual void beginFilter()=0;
 virtual float actorYaw()=0; //78D2B0 actor, calledtwice (quadrant then sincos).
 virtual void originalSinCos(float yaw,float &sinYaw,float &cosYaw)=0;
 virtual void beginCategory4()=0; //4EB680(4,FFFFFFFF,0,1).
 virtual bool currentCandidate(MovableContactCandidate &candidate)=0;
 virtual uint32 candidateQueryFlags(void *actor)=0; //4760B0,calledagain afterfloorchecks.
 virtual uint32 floor499740(const Math::Vector3d &position)=0;
 virtual void nextCategory4()=0; //4EBDE0.
 //4712E0 is a nested WHOLE category4 iterator, independent of outercandidate.
 virtual bool bodySegment4712e0(const Math::Vector3d &start,const Math::Vector3d &end,uint32 argument)=0;
 virtual bool sceneSegment4d4e60(const Math::Vector3d &start,const Math::Vector3d &end)=0;
 virtual void endFilter46a520()=0;
};
struct MovableProbeActorHost {
 virtual ~MovableProbeActorHost(){}
 virtual void beginCategories5And6()=0; //4EB650(5,6,FFFFFFFF,0,1).
 virtual bool currentProbeActor(void *&actor)=0;
 virtual uint32 probeActorQueryFlags(void *actor)=0; //4760B0&1.
 virtual bool intersect470230(void *actor,const Math::Vector3d &start,const Math::Vector3d &end,uint32 argument,Math::Vector3d &point)=0;
 virtual void nextProbeActor()=0; //4EBDE0.
};
// Full4719D0 iterator/selection, including its unusual storedDistanceSquared²
// comparison. Later farther hits can replace earlier nearer ones; preserve it.
bool originalMovableProbeActorSegment(const Math::Vector3d &start,const Math::Vector3d &end,uint32 argument,Math::Vector3d &out,MovableProbeActorHost &host);
// Full68CCC0 eligibleouteractor traversal/shortcircuit/queryorder. Actual
// intersection andfilter/iterator machinery remain explicit nativehostowners.
bool originalMovableActorContacts(const MovablePushActor &actor,const MovablePushBox &box,uint32 direction,MovableActorContactHost &host);
} }
#endif
