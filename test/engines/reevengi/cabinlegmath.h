#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinlegmath.h"
#include <cmath>
#include <cstring>
using namespace Reevengi::HD;
class CabinLegNumericTest : public CxxTest::TestSuite {
 static CabinLegMatrix identity(){CabinLegMatrix m;m.words[0]=m.words[5]=m.words[10]=m.words[15]=1;return m;}
 struct Trig : CabinLegPackedXYOwner {unsigned calls=0,failAt=0;bool packedXY(float a,float b,float(&o)[4])override{if(++calls==failAt)return false;o[0]=std::sin(a);o[1]=std::cos(a);o[2]=std::sin(b);o[3]=std::cos(b);return true;}};
public:
 void testTriangleReachAndSourceSignedZeros(){CabinLegTriangle t;t.flags=0x100;cabinLegTriangle8F9820(1,1,CabinLegPoint(3,0,0),false,t);TS_ASSERT_EQUALS(t.flags,0x102u);TS_ASSERT_EQUALS(t.first.words[0],1.0f);TS_ASSERT_EQUALS(t.second.words[12],1.0f);unsigned bits;std::memcpy(&bits,&t.first.words[4],4);TS_ASSERT_EQUALS(bits,0x80000000u);}
 void testDegenerateFrameKeepsBasisAndCopiesAllOriginWords(){CabinLegMatrix m;for(unsigned i=0;i<16;++i)m.words[i]=float(10+i);CabinLegPoint p(5,6,7,-0.0f);cabinLegUpFrame7C3D10(m,CabinLegPoint(),CabinLegPoint(0,1,0),p);for(unsigned i=0;i<12;++i)TS_ASSERT_EQUALS(m.words[i],float(10+i));TS_ASSERT_EQUALS(m.words[12],5.0f);unsigned b;std::memcpy(&b,&m.words[15],4);TS_ASSERT_EQUALS(b,0x80000000u);}
 void testJointFrameUsesSourceZAxisInsteadOfX(){CabinLegMatrix m;cabinLegJointFrame7C4210(m,CabinLegPoint(0,0,1),CabinLegPoint(1,0,0),CabinLegPoint(5,6,7,1));TS_ASSERT_EQUALS(m.words[0],1.0f);TS_ASSERT_EQUALS(m.words[5],1.0f);TS_ASSERT_EQUALS(m.words[10],1.0f);TS_ASSERT_EQUALS(m.words[15],1.0f);}
 void testMissingTrigRefusesWithoutPretendingLimitsApplied(){CabinLegMatrix m=identity(),r=identity();bool changed=true;TS_ASSERT(!cabinLegLimitNoHistory8FFA30(m,r,-120,160,nullptr,changed));TS_ASSERT(changed);TS_ASSERT_EQUALS(m.words[0],1.0f);}
 void testSecondConstraintFailurePreservesWholeNumericState(){CabinLegThreeJoint s;s.firstLength=s.secondLength=1;s.firstOriginal=identity();s.firstWorld.words[0]=17;s.secondWorld.words[5]=37;s.flags=0x100;Trig trig;trig.failAt=2;TS_ASSERT(!cabinLegThreeJoint8F9820(s,CabinLegPoint(1,0,0),identity(),&trig));TS_ASSERT_EQUALS(trig.calls,2u);TS_ASSERT_EQUALS(s.firstWorld.words[0],17.0f);TS_ASSERT_EQUALS(s.secondWorld.words[5],37.0f);TS_ASSERT_EQUALS(s.flags,0x100u);}
 void testDifferentHistoryOrBehaviorModeNeedsItsRealOwner(){CabinLegThreeJoint s;s.jointLimitMode=0;s.firstWorld.words[0]=17;Trig trig;TS_ASSERT(!cabinLegThreeJoint8F9820(s,CabinLegPoint(1,0,0),identity(),&trig));TS_ASSERT_EQUALS(trig.calls,0u);TS_ASSERT_EQUALS(s.firstWorld.words[0],17.0f);s.jointLimitMode=1;s.behaviorMode=1;TS_ASSERT(!cabinLegThreeJoint8F9820(s,CabinLegPoint(1,0,0),identity(),&trig));TS_ASSERT_EQUALS(trig.calls,0u);}
};
