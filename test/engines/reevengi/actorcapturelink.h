#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/actorcapturelink.h"
class HDActorCaptureLinkTestSuite:public CxxTest::TestSuite {
 using Fields=Reevengi::HD::ActorCaptureFields;
 struct Host:Reevengi::HD::ActorCaptureLinkHost {
  Fields *source=nullptr,*target=nullptr;bool bound=true;uint calls=0;
  bool resolveCapture(const Reevengi::HD::BeeCaptureIdentity&id,Reevengi::HD::ActorCaptureLinkView&out)override{
   ++calls;out=Reevengi::HD::ActorCaptureLinkView();if(!bound)return false;
   if(id.low==1&&source)out=Reevengi::HD::actorCaptureView(*source);if(id.low==2&&target)out=Reevengi::HD::actorCaptureView(*target);return true;
  }
 };
public:
 void testConstructorPreservesUnknownPhaseInsteadOfInventingOne(){Fields s;TS_ASSERT_EQUALS(s.link.state,0xffffffffU);TS_ASSERT_EQUALS(s.link.profile,0xffffffffU);TS_ASSERT_EQUALS(s.link.capturer.low,0xffffffffU);TS_ASSERT_EQUALS(s.link.captured.high,0xffff0000U);TS_ASSERT(!s.phase44Known);TS_ASSERT_EQUALS(s.link.flags5C,0U);}
 void testAllPendingNotificationsTransferOnceToActualFields(){
  using namespace Reevengi::HD;Fields s,d;s.link.captured.low=2;s.link.capturer.low=1;s.phase44Known=true;s.link.phase44=77;s.link.flags5C=0x800003fbU;s.parameter48=19;s.statusOn4C=1;s.statusOff50=2;d.statusOn4C=99;d.statusOff50=100;d.link.flags5C=0x40000000;Host h;h.source=&s;h.target=&d;Common::String e;
  TS_ASSERT(publishActorCaptureLink(actorCaptureView(s),h,e));TS_ASSERT_EQUALS(s.link.flags5C,0x80000001U);TS_ASSERT_EQUALS(d.link.flags5C,0x400fe800U);TS_ASSERT_EQUALS(d.link.phase44,77U);TS_ASSERT(d.phase44Known);TS_ASSERT_EQUALS(d.parameter48,19U);TS_ASSERT_EQUALS(d.statusOn4C,1U);TS_ASSERT_EQUALS(d.statusOff50,2U);TS_ASSERT_EQUALS(s.statusOn4C,0U);TS_ASSERT_EQUALS(s.statusOff50,0U);
  d.parameter48=38;TS_ASSERT(publishActorCaptureLink(actorCaptureView(s),h,e));TS_ASSERT_EQUALS(d.parameter48,38U);
 }
 void testSelfLinkUsesOnePayloadStorageAndClearsSourceStatus(){
  using namespace Reevengi::HD;Fields s;s.link.captured.low=1;s.link.capturer.low=1;s.phase44Known=true;s.link.phase44=7;s.link.flags5C=0x39;s.parameter48=42;s.statusOn4C=0x55;s.statusOff50=0xaa;Host h;h.source=&s;Common::String e;
  TS_ASSERT(publishActorCaptureLink(actorCaptureView(s),h,e));TS_ASSERT_EQUALS(s.link.phase44,7U);TS_ASSERT_EQUALS(s.parameter48,42U);TS_ASSERT_EQUALS(s.statusOn4C,0U);TS_ASSERT_EQUALS(s.statusOff50,0U);TS_ASSERT_EQUALS(s.link.flags5C,0xe001U);
 }
 void testMissingCapturedOwnerRetainsUnreadUnknownPhaseAndPendingPayload(){
  using namespace Reevengi::HD;Fields s;s.link.flags5C=0x418;s.parameter48=123;s.link.capturer.low=1;Host h;h.source=&s;Common::String e;
  TS_ASSERT(publishActorCaptureLink(actorCaptureView(s),h,e));TS_ASSERT_EQUALS(s.link.flags5C,0x18U);TS_ASSERT_EQUALS(s.parameter48,123U);TS_ASSERT(!s.phase44Known);TS_ASSERT_EQUALS(h.calls,2U);
 }
 void testUnknownReachedPhaseRefusesWithoutTransferringEarlierBits(){
  using namespace Reevengi::HD;Fields s,d;s.link.captured.low=2;s.link.flags5C=0xa;Host h;h.source=&s;h.target=&d;Common::String e;
  TS_ASSERT(!publishActorCaptureLink(actorCaptureView(s),h,e));TS_ASSERT_EQUALS(s.link.flags5C,0xaU);TS_ASSERT_EQUALS(d.link.flags5C,0U);
 }
 void testUnboundOwnerRefusesInsteadOfInventingAnEmptyComponent(){using namespace Reevengi::HD;Fields s;s.link.flags5C=0x12;s.parameter48=9;Host h;h.bound=false;Common::String e;TS_ASSERT(!publishActorCaptureLink(actorCaptureView(s),h,e));TS_ASSERT_EQUALS(s.link.flags5C,0x12U);TS_ASSERT_EQUALS(s.parameter48,9U);}
 void testMissingCapturerPreservesLatch(){using namespace Reevengi::HD;Fields s;s.link.flags5C=0x400;Host h;h.source=&s;Common::String e;TS_ASSERT(publishActorCaptureLink(actorCaptureView(s),h,e));TS_ASSERT_EQUALS(s.link.flags5C,0x400U);}
 void testParameterReplaceAndStatusOrRequestsAreSeparate(){using namespace Reevengi::HD;Fields s;requestActorCaptureParameter4E52B0(s,4);requestActorCaptureParameter4E52B0(s,9);requestActorCaptureStatus4E52C0(s,1,true);requestActorCaptureStatus4E52C0(s,4,true);requestActorCaptureStatus4E52C0(s,2,false);TS_ASSERT_EQUALS(s.parameter48,9U);TS_ASSERT_EQUALS(s.statusOn4C,5U);TS_ASSERT_EQUALS(s.statusOff50,2U);TS_ASSERT_EQUALS(s.link.flags5C,0x30U);}
};
