/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinlegheight.h"
using namespace Reevengi::HD;
class CabinLegHeightTest:public CxxTest::TestSuite{
 struct Player:CabinLegHeightPlayer{CabinLegMatrix root;uint reads=0;bool root50(CabinLegMatrix&o,Common::String&)override{o=root;return true;}bool position44(float&o,Common::String&)override{o=reads++?12.f:10.f;return true;}Player(){root.words[0]=root.words[5]=root.words[10]=root.words[15]=1;root.words[12]=30;root.words[14]=50;}};
 struct Scene:CabinLegGroundOwner{CabinLegGroundQuery q;bool refusal=false;int outcome=1;uint calls=0;bool query(const CabinLegGroundQuery&in,CabinLegGroundHit&hit)override{++calls;q=in;hit.outcome=outcome;hit.point.y=17;return !refusal;}};
public:
 void testHeightUsesTheSourceOffsetRayAndCurrentActorPosition(){Player p;Scene s;float height=99;Common::String e;TS_ASSERT(cabinLegHeight6802E0(true,&p,&s,height,e));TS_ASSERT_EQUALS(height,5.f);TS_ASSERT_EQUALS(p.reads,2U);TS_ASSERT_EQUALS(s.q.upper.x,30.f);TS_ASSERT_EQUALS(s.q.upper.z,43.f);TS_ASSERT_EQUALS(s.q.upper.y,40.f);TS_ASSERT_EQUALS(s.q.lower.y,10.f);TS_ASSERT_EQUALS(s.q.upper.w,0.f);TS_ASSERT_EQUALS(s.q.options,0U);TS_ASSERT_EQUALS(s.q.triangleMask,0x8000U);}
 void testKnownNullPlayerIsSourceZeroWithoutAQuery(){Scene s;float height=99;Common::String e;TS_ASSERT(cabinLegHeight6802E0(true,nullptr,&s,height,e));TS_ASSERT_EQUALS(height,0.f);TS_ASSERT_EQUALS(s.calls,0U);}
 void testMissingGeometryCannotMasqueradeAsAZeroHeight(){Player p;float height=99;Common::String e;TS_ASSERT(!cabinLegHeight6802E0(true,&p,nullptr,height,e));TS_ASSERT_EQUALS(height,99.f);Scene s;s.refusal=true;TS_ASSERT(!cabinLegHeight6802E0(true,&p,&s,height,e));TS_ASSERT_EQUALS(height,99.f);TS_ASSERT(!cabinLegHeight6802E0(false,nullptr,&s,height,e));TS_ASSERT_EQUALS(height,99.f);}
 void testNoHitDoesNotReadOrApplyASecondActorHeight(){Player p;Scene s;s.outcome=0;float height=99;Common::String e;TS_ASSERT(cabinLegHeight6802E0(true,&p,&s,height,e));TS_ASSERT_EQUALS(height,0.f);TS_ASSERT_EQUALS(p.reads,1U);}
};
