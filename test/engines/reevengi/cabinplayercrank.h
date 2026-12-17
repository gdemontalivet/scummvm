/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinplayercontrol.h"
#include "engines/reevengi/hd/poolcrank.h"
using namespace Reevengi::HD;
class PlayerCrankEquipmentTestSuite:public CxxTest::TestSuite {
public:
 struct Actor:CabinPlayerOwnedActor {
  uint32 flags=0x81;uint removals=0;
  uint32 flags11D0()const override{return flags;}
  bool writeFlags11D0(uint32 v,Common::String &)override{flags=v;return true;}
  uint32 primaryPart11D4()const override{return 12;}
  uint32 secondaryPart11D8()const override{return 30;}
  bool removeVirtual3C(Common::String &)override{++removals;return true;}
  bool refreshVirtual48(Common::String &)override{return false;}
  bool refreshVirtual4C(Common::String &)override{return false;}
  bool refreshVirtual8C(Common::String &)override{return false;}
 };
 struct Host:CabinPlayerControlHost {
  Actor weapon,prop;Common::Array<uint> calls;bool factory=true,allocated=true,hex=false;uint32 published[2]={};
  bool resolve(CabinPlayerOwnerHandle h,CabinPlayerOwnedActor *&a,Common::String &)override{calls.push_back(0);a=h.low==1?&weapon:h.low==2?&prop:nullptr;return true;}
  bool publishParts(const uint32(&w)[2],Common::String &)override{calls.push_back(1);published[0]=w[0];published[1]=w[1];return true;}
  bool assign(uint32,uint32,uint32,uint32,Common::String &)override{return false;}
  bool restoreSavedWeapon(uint32,uint32,CabinPlayerControlState&,Common::String &)override{return false;}
  bool admitReset(const CabinPlayerControlState&,Common::String &)override{calls.push_back(5);return false;}
  CabinPlayerLeg1570 *leg1570()override{return nullptr;}
  CabinPlayerChain1574 *chain1574()override{return nullptr;}
  bool synchronousModelPass(CabinPlayerControlState&,Common::String &)override{return false;}
  bool reposeWithoutClock(CabinPlayerControlState&,Common::String &)override{return false;}
  bool verticalCacheMove681070(CabinPlayerControlState&,float,Common::String &)override{return false;}
  bool createCrankProp(CabinPlayerControlState&,bool h,CabinPlayerOwnerHandle &out,bool &created,Common::String &)override{calls.push_back(3);hex=h;out.low=3;created=allocated;return factory;}
  bool disableCrankSolver1990(Common::String &)override{calls.push_back(4);return true;}
 };
 static CabinPlayerControlState player(){CabinPlayerControlState s;s.partsKnown=s.contextCf2e84Known=s.contextCf2e84Present=true;s.parts110[0]=1|(1U<<12);s.parts110[1]=0;s.weapon15D4.low=1;s.held1D64.low=2;s.script.querySpatialBindingKnown=true;s.script.queryFF4=2;return s;}
 void testSourcePropModesHideWeaponPublishPartsAndRetirePreviousProp(){for(uint mode=2;mode<=3;++mode){Common::String e;Host h;auto s=player();TS_ASSERT(cabinPlayerEquipment6A4C50(s,mode,h,e));TS_ASSERT_EQUALS(h.weapon.flags,0xb1U);TS_ASSERT_EQUALS(h.prop.removals,1U);TS_ASSERT_EQUALS(s.parts110[0],1U|(1U<<23));TS_ASSERT_EQUALS(s.parts110[1],1U<<5);TS_ASSERT_EQUALS(s.held1D64.low,3U);TS_ASSERT_EQUALS(h.hex,mode==3);TS_ASSERT_EQUALS(s.equipmentMode1C9C,mode);TS_ASSERT_EQUALS(h.calls.back(),3U);}}
 void testRepeatedModeKeepsActualPropAndItsLifetime(){Common::String e;Host h;auto s=player();s.equipmentMode1C9C=2;TS_ASSERT(cabinPlayerEquipment6A4C50(s,2,h,e));TS_ASSERT(h.calls.empty());TS_ASSERT_EQUALS(s.held1D64.low,2U);TS_ASSERT_EQUALS(h.prop.removals,0U);}
 void testMissingFactoryRefusesAfterReachedSourceSideEffects(){Common::String e;Host h;h.factory=false;auto s=player();TS_ASSERT(!cabinPlayerEquipment6A4C50(s,2,h,e));TS_ASSERT_EQUALS(s.equipmentMode1C9C,0U);TS_ASSERT_EQUALS(h.weapon.flags,0xb1U);TS_ASSERT_EQUALS(h.prop.removals,1U);TS_ASSERT_EQUALS(s.held1D64.low,0xffffffffU);}
 void testActualNullAllocationPreservesTheHandleWhenContextIsAbsent(){Common::String e;Host h;h.allocated=false;auto s=player();s.contextCf2e84Present=false;TS_ASSERT(cabinPlayerEquipment6A4C50(s,2,h,e));TS_ASSERT_EQUALS(s.equipmentMode1C9C,2U);TS_ASSERT_EQUALS(s.held1D64.low,2U);TS_ASSERT_EQUALS(h.prop.removals,0U);}
 void testFinishRestoresWeaponAndOffsetsBeforeRequiredNormalReset(){Common::String e;Host h;auto s=player();s.equipmentMode1C9C=2;s.crankOffset1A00=Math::Vector4d(1,2,3,4);s.crankOffset1A20=Math::Vector4d(5,6,7,8);h.weapon.flags=0xb1;s.bodyProfileKnown=true;s.radius1894=30;s.lower189C=20;s.leg1570Known=s.chain1574Known=true;CabinPlayerCondition health;health.health=health.maxHealth=1400;
  TS_ASSERT(!cabinPlayerFinishCrank6A5190(s,health,h,e));TS_ASSERT_EQUALS(s.equipmentMode1C9C,0U);TS_ASSERT_EQUALS(h.prop.removals,1U);TS_ASSERT_EQUALS(h.weapon.flags,0x81U);TS_ASSERT_EQUALS(s.parts110[0],1U|(1U<<12)|(1U<<30));TS_ASSERT_EQUALS(s.parts110[1],0U);TS_ASSERT_EQUALS(s.crankOffset1A00,Math::Vector4d());TS_ASSERT_EQUALS(s.crankOffset1A20,Math::Vector4d());TS_ASSERT_EQUALS(h.calls[h.calls.size()-2],4U);TS_ASSERT_EQUALS(h.calls.back(),5U);TS_ASSERT_EQUALS(s.script.queryFF4,6U);
 }
 struct ModelBridge:PoolCrankMotionBridge {
  ModelBridge(const CabinPlayerAssets&a,CabinPlayerMotionRuntime&m):PoolCrankMotionBridge(a,m){}
  bool align6818C0(const Math::Vector3d&,float,Common::String &)override{return false;}
  bool writePosition40(const Math::Vector3d&,Common::String &)override{return false;}
  bool writeYaw78DF50(float,Common::String &)override{return false;}
  bool clearQuery4(Common::String &)override{return false;}
  bool equipment6A4C50(uint32,Common::String &)override{return false;}
 };
 void testReverseCacheReadsPrimaryModelEndWithoutWrapperOrClockSubstitution(){CabinPlayerAssets a;CabinPlayerMotionRuntime m;m.bound=true;m.model.slots[0].end=37;m.controller.end=88;ModelBridge h(a,m);Common::String e;float value=0;TS_ASSERT(h.cachedEnd4F4(value,e));TS_ASSERT_EQUALS(value,37.f);TS_ASSERT_EQUALS(m.clockSteps,0ULL);TS_ASSERT_EQUALS(m.controller.end,88.f);}
};
