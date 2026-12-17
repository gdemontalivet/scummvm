/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNACTOR_H
#define REEVENGI_HD_YAWNACTOR_H
#include "common/scummsys.h"
#include "math/vector3d.h"
#include "math/vector4d.h"
namespace Reevengi { namespace HD {
// Source body10e0: current30/34, targets44/48, update count4c. The second
// scalar is retained separately; it is not the capsule's fixed upper extent38.
struct YawnBodyDimensions {
 float radius=50,offset=0,targetRadius=50,targetOffset=0;
 int32 updates=10;
};
// Complete46fcd0. Counts updates, not animation units; zero retains all fields.
// Refuses nonfinite arithmetic without publishing a partially changed shape.
bool advanceYawnBodyDimensions(YawnBodyDimensions &body);
struct YawnActorBaseState {
 uint32 boneIds[2]={0xffffffffU,0xffffffffU}; // Source1504/1508, constructor571650.
 Math::Vector4d points[2]; // Source1510/1520; preserve stale values on missing map.
 YawnBodyDimensions body;
};
class YawnActorBaseHost {
public:
 virtual ~YawnActorBaseHost() {}
 // Original animation-ID map488 -> current bone484+40 XYZ. Absence is a
 // successful missing mapping, distinct from an unavailable pose/query.
 virtual bool actorBaseBone(byte animationId,Math::Vector3d &point,bool &present)=0;
};
// Complete572730 for Yawn's actual vtable: B0=47ed70 returns false without
// writes; the following462c70 is also empty. Then sample two selected bones.
// Only IDffffffff is disabled; other IDs index the source map by their low byte.
// No motion, weapon registration or collision manager is inferred here.
bool advanceYawnActorBase(YawnActorBaseState &state,YawnActorBaseHost &host);
} }
#endif
