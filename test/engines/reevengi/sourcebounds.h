/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/sourcebounds.h"
#include "common/endian.h"
#include <cmath>
using namespace Reevengi::HD;
class SourceModelBoundsTest:public CxxTest::TestSuite {
 static Common::Array<byte> header(){Common::Array<byte>d;d.resize(128,0);memcpy(d.data(),"MOD",3);WRITE_LE_UINT16(d.data()+4,210);return d;}
public:
 void testOriginalHeaderFieldsDoNotUseSelectedVertexExtents(){
  auto d=header();for(uint i=0;i<12;++i)WRITE_LE_FLOAT32(d.data()+64+i*4,float(i+1));
  SourceModelBounds b;Common::String e;TS_ASSERT(decodeSourceModelBounds210(d,b,e));
  for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(b.sphere[i],float(i+1));
  for(uint i=0;i<3;++i){TS_ASSERT_EQUALS(b.minimum[i],float(i+5));TS_ASSERT_EQUALS(b.maximum[i],float(i+9));}
 }
 void testOriginalMinMaxWIsDiscarded(){
  auto d=header();WRITE_LE_FLOAT32(d.data()+0x5c,NAN);WRITE_LE_FLOAT32(d.data()+0x6c,INFINITY);
  SourceModelBounds b;Common::String e;TS_ASSERT(decodeSourceModelBounds210(d,b,e));TS_ASSERT_EQUALS(b.minimum[0],0.f);TS_ASSERT_EQUALS(b.maximum[2],0.f);
 }
 void testMalformedOrNonfiniteRefusalKeepsPreviousOwner(){
  auto d=header();SourceModelBounds b;b.sphere[0]=17;b.minimum[1]=23;Common::String e;
  WRITE_LE_FLOAT32(d.data()+0x40,NAN);TS_ASSERT(!decodeSourceModelBounds210(d,b,e));TS_ASSERT_EQUALS(b.sphere[0],17.f);TS_ASSERT_EQUALS(b.minimum[1],23.f);
  WRITE_LE_FLOAT32(d.data()+0x40,1);WRITE_LE_UINT16(d.data()+4,211);TS_ASSERT(!decodeSourceModelBounds210(d,b,e));TS_ASSERT_EQUALS(b.sphere[0],17.f);
  d.resize(127);TS_ASSERT(!decodeSourceModelBounds210(d,b,e));TS_ASSERT_EQUALS(b.minimum[1],23.f);
 }
};
