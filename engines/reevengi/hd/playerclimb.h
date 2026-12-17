/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_PLAYERCLIMB_H
#define REEVENGI_HD_PLAYERCLIMB_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
// Shared concrete player fields used by6A52D0/6A2180/6A2730. The native
// adapter imports/exports these aliases from its CURRENT player owner;
// this object never selects a room, invents a ladder, or owns a second HP.
struct PlayerClimbState {
 Math::Vector3d position,anchor1C20,direction1C10;
 float yaw=0,targetYaw1C48=0,alignClock18A0=0,distance15AC=0,speed15B0=0;
 uint primary1430=1,action1434=0,phase1438=0,parameter143C=0;
 uint32 busy13D8=0,queryFF4=0,remaining1C98=0,character1580=0,field1594=0;
 float directionW1C1C=0;
 byte floorReady1884=1;
};
enum PlayerClimbOperation {
 kPlayerClimbMotion,kPlayerClimbMotionFlags,kPlayerClimbQueryAnd,
 kPlayerClimbQueryOr,kPlayerClimbController,kPlayerClimbGameFlagClear,
 kPlayerClimbBodyShape,kPlayerClimbSound
};
struct PlayerClimbRequest {
 PlayerClimbOperation operation;
 uint32 a=0,b=0,c=0,d=0;
 explicit PlayerClimbRequest(PlayerClimbOperation op):operation(op){}
};
class PlayerClimbHost {
public:
 virtual ~PlayerClimbHost() {}
 // Actual motion assignment/flag writes, live query publication, controller
 // selection,4EE110 GLOBAL2C bit5,46FEC0 and positional bank1 audio.
 // Publish the current state aliases BEFORE each callback leaf: model and
 // audio services may read the current physical actor position/yaw.
 virtual bool climbCall(PlayerClimbState &,const PlayerClimbRequest &)=0;
 //487770 numeric frame crossing, distinct from MSL command bit masks.
 virtual bool climbMarker(uint frame,bool &crossed)=0;
 // Run487290 synchronization FIRST, then return the actual primary slot's
 // status byte+6.7FDEE0 tests(status&5);7FDED0 tests(status&4).
 virtual bool climbModelStatus(uint16 &status)=0;
};
// Actual6A52D0 input vector is X,targetYaw,Z. Y anchor is the current rootY.
// Signed height is already the source AEV conversion result; no world-unit
// inference, floor transfer, movie flag, or synthesized completion occurs.
bool requestPlayerClimb(PlayerClimbState &,const Math::Vector3d &request,int32 signedHeight,PlayerClimbHost &);
// Exact shared up/down actions12/13. A room may alter original offsets or
// flags as in the source; actual model/root/clock execution stays mandatory.
// Caller owns pause, interruption, actor lifetime and imported model pose.
bool advancePlayerClimb(PlayerClimbState &,uint packedRoom,float units,PlayerClimbHost &);
} }
#endif
