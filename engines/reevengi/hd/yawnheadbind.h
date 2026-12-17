/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNHEADBIND_H
#define REEVENGI_HD_YAWNHEADBIND_H
#include "engines/reevengi/hd/yawn.h"
namespace Reevengi { namespace HD {
struct YawnHeadBindNode {
 Math::Matrix4 world,parentWorld;
 bool parentPresent=false;
};
class YawnHeadBindHost {
public:
 virtual ~YawnHeadBindHost() {}
 // Actual map488 -> node484 (stride160), and7C7BE0 parent of that node.
 // Matrices are CURRENT world matrices at the call, including the actor root;
 // raw source matrix20/24/28 maps to logical(0,2)/(1,2)/(2,2). Missing mapFF
 // is a successful absent result, distinct from an unavailable model owner.
 virtual bool headBindNode(byte animationId,YawnHeadBindNode &node,bool &present)=0;
 // Actual78D2B0 actor Euler.Y; independent of the procedural front heading.
 virtual bool headBindPhysicalHeading(float &heading)=0;
};
// Exact Y component of source6C41F0's Y-X-Z matrix decomposition. Gimbal
// branches at matrix(1,2)<=-1 or>=1 returnY0; this is not arbitrary root yaw.
bool sourceYawnHeadMatrixYaw(const Math::Matrix4 &world,float &yaw);
// Original5D5170. Zero resets only angle slots16..48. Increasing head capture
// includes both OLD and NEW IDs; equal/decreasing skips capture but still
// derives heading from the new node's parent-current position. Missing nodes
// retain prior angle/heading. Owner refusal preserves the supplied states.
bool bindYawnHead(YawnDamageState &damage,YawnFrontState &front,uint head,YawnHeadBindHost &host);
} }
#endif
