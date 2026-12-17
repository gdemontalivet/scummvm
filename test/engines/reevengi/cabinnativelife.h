/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinnativelife.h"
using namespace Reevengi::HD;
class NativeActorLifeTestSuite:public CxxTest::TestSuite {
public:
 void testActualEnumerationKeepsCategoryLevelOrderAndFirstStateAsymmetry(){
  CabinNativeLifeRegistry r;CabinNativeLife a[4];Common::String e;bool ok;
  const uint categories[]={4,3,3,6},levels[]={2,1,1,0},states[]={1,3,3,2};
  for(uint i=0;i<4;++i){a[i].present=true;a[i].flags0C=states[i];TS_ASSERT(r.register4EC3A0(a[i],&a[i],0x80000400+(i<<10)+(categories[i]<<5),levels[i],ok,e)&&ok);}
  Common::Array<CabinNativeLifeBinding> out;
  TS_ASSERT(r.enumerate4EB650(3,6,0xffffffff,0,true,out,e));TS_ASSERT_EQUALS(out.size(),3U);
  if(out.size()==3){TS_ASSERT_EQUALS(out[0].owner,&a[1]);TS_ASSERT_EQUALS(out[1].owner,&a[0]);TS_ASSERT_EQUALS(out[2].owner,&a[3]);}
  TS_ASSERT(r.enumerate4EB650(3,6,0xffffffff,a[1].handle.low,true,out,e));TS_ASSERT_EQUALS(out.size(),3U);
  if(out.size()==3)TS_ASSERT_EQUALS(out[0].owner,&a[2]);
  TS_ASSERT(r.enumerate4EB650(3,6,2,0,true,out,e));TS_ASSERT_EQUALS(out.size(),2U);
  if(out.size()==2){TS_ASSERT_EQUALS(out[0].owner,&a[1]);TS_ASSERT_EQUALS(out[1].owner,&a[3]);}
 }
 void testSharedSerialAndSourceConstructorBits(){CabinNativeSerial serial;CabinNativeLife a,b;a.flags0C=0x10001;cabinNativeConstructIdentity5F66C0(serial,a);cabinNativeConstructIdentity5F66C0(serial,b);TS_ASSERT_EQUALS(serial.counter,2U);TS_ASSERT_EQUALS(a.handle.low,0x800007e0U);TS_ASSERT_EQUALS(b.handle.low,0x80000be0U);TS_ASSERT_EQUALS(a.flags0C,0x10001U);cabinNativeIdentityBits(a,0xfffffcdfU,0xc0);TS_ASSERT_EQUALS(a.category(),6U);serial.counter=0xffffffff;TS_ASSERT_EQUALS(cabinNativeNextSerial4EC850(serial),0x200000U);TS_ASSERT_EQUALS(serial.counter,0U);}
 void testCachedAndFallbackResolutionUseSourceStateAndSerial(){CabinNativeLifeRegistry r;CabinNativeLife a;a.present=true;a.flags0C=1;bool ok;Common::String e;TS_ASSERT(r.register4EC3A0(a,&a,0x80000420,2,ok,e)&&ok);auto cached=a.handle;TS_ASSERT_EQUALS(r.resolve4EC610(cached).owner,&a);cached.high=0xffff0000;cached.low^=31;TS_ASSERT_EQUALS(r.resolve4EC610(cached).owner,&a);for(uint state=0;state<8;++state){a.flags0C=(a.flags0C&~7U)|state;TS_ASSERT_EQUALS(bool(r.resolve4EC610(cached).life),state==1||state==2);}}
 void testDeferredRemovalImmediatelyInvalidatesResolutionAndRecyclesAtTail(){CabinNativeLifeRegistry r;CabinNativeLife a;a.present=true;a.flags0C=1;bool ok;Common::String e;TS_ASSERT(r.register4EC3A0(a,&a,0x80000420,0,ok,e)&&ok);const auto h=a.handle;cabinNativeMarkRemovedFlags5356A0(a);TS_ASSERT_EQUALS(a.stateLow3(),3U);TS_ASSERT(!r.resolve4EC610(h).life);TS_ASSERT(r.unregister4EC260(a,e));TS_ASSERT_EQUALS(r.freeCount(),64U);TS_ASSERT_EQUALS(r.freeOrder().back(),0U);TS_ASSERT_EQUALS(a.handle.high,h.high);}
 void testFullSourceManagerAndInvalidCategoryDoNotInventHandles(){CabinNativeLifeRegistry r;CabinNativeLife a[65];Common::String e;for(uint i=0;i<65;++i){a[i].present=true;a[i].flags0C=1;bool ok=true;TS_ASSERT(r.register4EC3A0(a[i],&a[i],0x80000420+(i<<10),0,ok,e));TS_ASSERT_EQUALS(ok,i<64);}TS_ASSERT_EQUALS(a[64].handle.high,0xffff0000U);bool ok=true;TS_ASSERT(r.register4EC3A0(a[64],&a[64],0xffffffff,0,ok,e));TS_ASSERT(!ok);TS_ASSERT_EQUALS(r.freeCount(),0U);}
 void testInvalidAndDuplicateRegistrationsPreserveTheManager(){CabinNativeLifeRegistry r;CabinNativeLife a;a.present=true;a.flags0C=1;Common::String e;bool ok;TS_ASSERT(!r.register4EC3A0(a,&a,0x80000420,-1,ok,e));TS_ASSERT_EQUALS(r.freeCount(),64U);TS_ASSERT(r.register4EC3A0(a,&a,0x80000420,0,ok,e)&&ok);TS_ASSERT(!r.register4EC3A0(a,&a,a.handle.low,0,ok,e));TS_ASSERT_EQUALS(r.freeCount(),63U);}
};
