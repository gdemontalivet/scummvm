/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CROWROUTE_H
#define REEVENGI_HD_CROWROUTE_H
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
// Source actor1578..157d. A route remains cached while the live target moves;
// source4f02c0 replans on an obstructed segment or arrival at its destination.
struct CrowRouteState {
 byte flags=0;
 int current=-1,destination=-1,start=-1;
 bool cached=false,enabled=true;
};
struct CrowRouteFilter {
 // Source manager2c OR actor111e bit80 enables the inclusive hit-distance gate.
 bool limited=false;
 float range=0;
};
class CrowRouteQueries {
public:
 virtual ~CrowRouteQueries() {}
 // Source4f1230's area/body checks. Success is separate from obstruction.
 virtual bool required(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked)=0;
 // Source4d4c20. Endpoints already include the source's25-unit Y offset.
 virtual bool segment(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &point)=0;
};
// Source4f1230/4f1190 orchestration. Actors are the active source category5/6
// collision-shape iterator, not AEV inspection regions. The actor shape and
// typed room-ray backends remain caller-owned and preserve query ordering.
class CrowRouteObstructionQueries : public CrowRouteQueries {
 uint _room;
 CrowRouteFilter _filter;
public:
 CrowRouteObstructionQueries(uint room,const CrowRouteFilter &filter):_room(room),_filter(filter) {}
 virtual bool actors(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked)=0;
 bool required(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked)override;
};
// Original46ee30, used by470230 for actor-box faces. This is directed and
// retains the source's endpoint/coplanar and failed-edge output semantics.
// Invalid coordinates preserve the caller's hit flag and output.
bool intersectCrowRouteTriangle(const Math::Vector3d &a,const Math::Vector3d &b,const Math::Vector3d &c,
 const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &point);
// Source4f0110/4f14b0/4f0da0/4f02c0 for route slot0, as used by57f840.
// Original query backends are caller-owned. No floor projection is performed.
// Malformed input/query failure preserves state and output, although queries
// already issued to the caller cannot be rolled back.
bool selectCrowRoute(const RouteGraph &graph,uint room,const Math::Vector3d &position,const Math::Vector3d &playerFeet,
 const CrowRouteFilter &filter,CrowRouteQueries &queries,CrowRouteState &state,Math::Vector3d &waypoint);
// Source4f09f0, used by Yawn's target decision. This shares the actor1578..157d
// layout and nearest-point helper, but does NOT use crow resume4f02c0. Bit10
// retains the starting node; the destination is recalculated on each blocked
// request. The caller binds a snapshot of actor11c0/111e to the query owner.
// A null graph is absent; an empty graph still issues the initial query.
// State is visible during callbacks and restored if a query refuses.
bool selectCachedActorRoute(const RouteGraph *graph,uint room,const Math::Vector3d &position,const Math::Vector3d &target,
 CrowRouteQueries &queries,CrowRouteState &state,Math::Vector3d &waypoint);
} }
#endif
