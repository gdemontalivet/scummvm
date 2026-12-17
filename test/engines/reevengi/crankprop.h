/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/crankprop.h"
using namespace Reevengi::HD;
class CrankPropTestSuite:public CxxTest::TestSuite {
public:
 struct Host:CrankPropHost {
  CrankPropOwnerFields fields;Common::Array<uint> calls;bool present=true,secondPresent=true,allowed=true;uint resolves=0;bool query=false,removed=false;
  Host(){fields.parts110[1]=1U<<5;fields.queryFF4=2;fields.frame4EC=22.25f;}
  bool resolveCrankOwner(CabinNativeHandle,CrankPropOwnerFields &o,bool &p,Common::String &)override{calls.push_back(0);p=resolves++?secondPresent:present;o=fields;return allowed;}
  bool crankQuery2(bool v,Common::String &)override{calls.push_back(1);query=v;return allowed;}
  bool crankActorUpdate573040(Common::String &)override{calls.push_back(2);return allowed;}
  bool crankRemove3C(Common::String &)override{calls.push_back(3);removed=true;return allowed;}
 };
 void testCopiesActualModelFrameBeforeSecondLookupAndUpdate(){Common::String e;CrankPropState s;s.part1478=37;Host h;TS_ASSERT(synchronizeCrankProp680730(s,h,e));TS_ASSERT_EQUALS(s.frame4EC,22.25f);TS_ASSERT_EQUALS(s.previous4F0,22.25f);const uint expected[]={0,0,1,2};TS_ASSERT_EQUALS(h.calls.size(),4U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(h.calls[i],expected[i]);TS_ASSERT(h.query&&!h.removed);}
 void testClearedDrawableBitKeepsTheActorAndItsModelPhase(){Common::String e;CrankPropState s;s.part1478=37;Host h;h.fields.queryFF4=0;TS_ASSERT(synchronizeCrankProp680730(s,h,e));TS_ASSERT(!h.query&&!h.removed);TS_ASSERT_EQUALS(h.calls.back(),2U);}
 void testMissingPartOrOwnerRemovesRatherThanFreezingTheOldProp(){for(uint variant=0;variant<3;++variant){Common::String e;CrankPropState s;s.part1478=37;s.frame4EC=5;Host h;if(!variant)h.fields.parts110[1]=0;else if(variant==1)h.present=h.secondPresent=false;else h.secondPresent=false;TS_ASSERT(synchronizeCrankProp680730(s,h,e));TS_ASSERT(h.removed);TS_ASSERT_EQUALS(h.calls.back(),3U);TS_ASSERT_EQUALS(s.frame4EC,variant==1?5.f:22.25f);}}
 void testUnknownOwnerServiceDoesNotClaimRemovalOrAdvance(){Common::String e;CrankPropState s;s.part1478=37;s.frame4EC=5;Host h;h.allowed=false;TS_ASSERT(!synchronizeCrankProp680730(s,h,e));TS_ASSERT_EQUALS(s.frame4EC,5.f);TS_ASSERT_EQUALS(h.calls.size(),1U);TS_ASSERT(!h.removed);}
 void testOwnerBindPreservesUnrelatedPropFields(){CabinNativeLife life;life.handle.low=0x80000420;life.handle.high=0x10000;CrankPropState s;s.frame4EC=5;s.kind1480=1;bindPoolCrankProp680A10(s,life,37,1);TS_ASSERT_EQUALS(s.owner1470.token(),life.handle.token());TS_ASSERT_EQUALS(s.part1478,37U);TS_ASSERT_EQUALS(s.clip147C,1U);TS_ASSERT_EQUALS(s.kind1480,1U);TS_ASSERT_EQUALS(s.frame4EC,5.f);}
 void testConstructorCopiesPlacementButKeepsItsOwnModelScaleAndSerial(){Common::String e;CabinNativeLifeRegistry registry;CabinNativeSerial serial;CabinNativeLife life;cabinNativeConstructIdentity5F66C0(serial,life);cabinNativeIdentityBits(life,0xfffffc7fU,0x60);life.present=true;life.flags0C=2;CabinPlayerMotionRuntime motion;motion.bound=true;motion.character=1;motion.actor.position=Math::Vector3d(10,20,30);motion.actor.scale=Math::Vector3d(2,3,4);uint32 parts[2]={0,32},query=2;CrankPropPlayerBinding b;b.life=&life;b.motion=&motion;b.parts110=parts;b.queryFF4=&query;bool ok;TS_ASSERT(registry.register4EC3A0(life,&b,life.handle.low,0,ok,e)&&ok);NativeCrankProp prop(registry,serial,b,Common::Path(),Math::Vector3d(1,2,3),false,e);TS_ASSERT(prop.life.present);TS_ASSERT_EQUALS(serial.counter,2U);TS_ASSERT_EQUALS(prop.life.category(),6U);TS_ASSERT_EQUALS(prop.life.executionGroup(),19U);TS_ASSERT_EQUALS(prop.life.stateLow3(),1U);TS_ASSERT_EQUALS(prop.source.clip147C,1U);TS_ASSERT_EQUALS(prop.actor.position,Math::Vector3d(11,22,33));TS_ASSERT_EQUALS(prop.actor.scale,Math::Vector3d(1,1,1));TS_ASSERT_EQUALS(prop.life.query,0x2a2U);TS_ASSERT(!prop.visible());}
};
