#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/beecapture.h"
#include <limits>
class HDBeeCaptureTestSuite:public CxxTest::TestSuite {
 struct Owner:Reevengi::HD::BeeCaptureOwner {
  Reevengi::HD::BeeCaptureActor *bee,*player;
  bool bind=true,present=true,press=false,finished=false;
  Common::Array<Reevengi::HD::BeeCapturePeer> list;Common::Array<uint32> calls;uint resolves=0,loops=0;
  Owner(Reevengi::HD::BeeCaptureActor &b,Reevengi::HD::BeeCaptureActor &p):bee(&b),player(&p){bee->identity.low=0x80;bee->identity.high=0x10002;player->identity.low=0x60;player->identity.high=0x20001;}
  bool resolve(const Reevengi::HD::BeeCaptureIdentity &id,Reevengi::HD::BeeCaptureActor *&a)override{++resolves;if(!bind)return false;a=(!present ? nullptr:id.low==bee->identity.low ? bee:player);return true;}
  bool accept(Reevengi::HD::BeeCaptureActor &p,bool &ok)override{return Reevengi::HD::acceptBeePlayerCapture(p,*this,ok);}
  bool call(Reevengi::HD::BeeCaptureActor &p,const Reevengi::HD::BeeCaptureCall &c,Reevengi::HD::BeeCaptureReply &r)override{
   if(!bind)return false;calls.push_back(c.operation);
   if(c.operation==Reevengi::HD::kBeeCaptureMashInput)r.a=press;
   if(c.operation==Reevengi::HD::kBeeCaptureMotionTick)r.a=finished;
   if(c.operation==Reevengi::HD::kBeeCaptureCleanup){p.primary1430=1;p.busy13D8=0;p.timer13E0=0;}
   return true;
  }
  bool peers(const Reevengi::HD::BeeCaptureActor &,Common::Array<Reevengi::HD::BeeCapturePeer>&out)override{++loops;if(!bind)return false;out=list;return true;}
 };
public:
 void testBusyGateMeansPlayerDamageStateAndTruncatesTimer(){using namespace Reevengi::HD;bool busy=false;
  TS_ASSERT(beePlayerBusy(1,std::numeric_limits<float>::quiet_NaN(),busy));TS_ASSERT(busy);
  TS_ASSERT(beePlayerBusy(0,.9f,busy));TS_ASSERT(!busy);TS_ASSERT(beePlayerBusy(0,-.9f,busy));TS_ASSERT(!busy);
  TS_ASSERT(beePlayerBusy(0,-1,busy));TS_ASSERT(busy);TS_ASSERT(!beePlayerBusy(0,NAN,busy));TS_ASSERT(busy);
 }
 void testDamageUsesActualGameSelectorAndBeeType(){using namespace Reevengi::HD;
  TS_ASSERT_EQUALS(beeCaptureDamage(true,3,12,25),12);TS_ASSERT_EQUALS(beeCaptureDamage(true,3,12,200),100);
  TS_ASSERT_EQUALS(beeCaptureDamage(true,3,0x11,100),75);TS_ASSERT_EQUALS(beeCaptureDamage(true,2,12,100),100);
  TS_ASSERT_EQUALS(beeCaptureDamage(false,3,12,100),100);TS_ASSERT_EQUALS(beeCaptureDamage(true,3,12,-25),-12);
 }
 void testAcceptedRealLinkPublishesProfileNineAndPlayerControl(){using namespace Reevengi::HD;BeeCaptureActor b,p;Owner o(b,p);BeeCaptureManager m;m.bound=m.present=true;bool accepted=false;
  b.position=Math::Vector3d(3,4,5);b.capture.flags5C=4;p.model1530=4;p.capture.flags5C=0x2080;
  TS_ASSERT(requestBeePlayerCapture(b,p,m,o,accepted));TS_ASSERT(accepted);TS_ASSERT_EQUALS(m.slots[0],&b.capture);
  TS_ASSERT_EQUALS(b.capture.profile,9U);TS_ASSERT_EQUALS(b.capture.requestFlags60,7U);TS_ASSERT_EQUALS(b.capture.flags5C,3U);
  TS_ASSERT_EQUALS(p.primary1430,5U);TS_ASSERT_EQUALS(p.captureProfile1608,9U);TS_ASSERT_EQUALS(p.timer13E0,18000);
  TS_ASSERT_EQUALS(p.capture.flags5C,0x480U);TS_ASSERT_EQUALS(p.position,Math::Vector3d());TS_ASSERT_EQUALS(o.calls[0],uint32(kBeeCaptureGameFlagClear));
 }
 void testGameplayRejectionRetainsSourcePublicationButRegistersNoSlot(){using namespace Reevengi::HD;BeeCaptureActor b,p;Owner o(b,p);BeeCaptureManager m;m.bound=m.present=true;p.busy13D8=1;bool accepted=true;
  TS_ASSERT(requestBeePlayerCapture(b,p,m,o,accepted));TS_ASSERT(!accepted);TS_ASSERT(!m.slots[0]);
  TS_ASSERT_EQUALS(b.capture.state,0U);TS_ASSERT_EQUALS(p.capture.profile,9U);TS_ASSERT_EQUALS(p.primary1430,0U);TS_ASSERT_EQUALS(o.resolves,1U);
 }
 void testManagerConflictsUseGenerationHighWordAndReleaseActualOwner(){using namespace Reevengi::HD;BeeCaptureActor b,p;Owner o(b,p);BeeCaptureManager m;m.bound=m.present=true;BeeCaptureLink other;
  other.capturer=b.identity;other.capturer.high^=3;m.slots[0]=&other;bool accepted=true;
  TS_ASSERT(requestBeePlayerCapture(b,p,m,o,accepted));TS_ASSERT(!accepted);TS_ASSERT_EQUALS(o.resolves,0U);
  m.slots[0]=nullptr;TS_ASSERT(requestBeePlayerCapture(b,p,m,o,accepted));TS_ASSERT(accepted);
  TS_ASSERT(releaseBeeCapture(b.capture,m));TS_ASSERT(!m.slots[0]);TS_ASSERT_EQUALS(b.capture.state,0xffffffffU);TS_ASSERT_EQUALS(b.capture.flags5C&1,0U);
 }
 void testProfileZeroFallsIntoMotionTwentyFourAndPollsActualMash(){using namespace Reevengi::HD;BeeCaptureActor b,p;Owner o(b,p);BeeCaptureManager m;m.bound=m.present=true;bool accepted=false;
  TS_ASSERT(requestBeePlayerCapture(b,p,m,o,accepted));o.press=o.finished=true;p.queryFF4=0xff;p.capture.mash54=99;
  TS_ASSERT(advanceBeePlayerCapture9(p,o));TS_ASSERT_EQUALS(p.action1434,2U);TS_ASSERT_EQUALS(p.capture.mash54,1U);
  TS_ASSERT_EQUALS(p.queryFF4,0xf7U);TS_ASSERT_EQUALS(o.calls[0],uint32(kBeeCaptureQueryClear));TS_ASSERT_EQUALS(o.calls[1],uint32(kBeeCaptureMashInput));TS_ASSERT_EQUALS(o.calls[2],uint32(kBeeCaptureMotionTick));
 }
 void testNormalBeeEscapeNeedsThreeMashesPerActiveAttacker(){using namespace Reevengi::HD;BeeCaptureActor b,p;Owner o(b,p);BeeCaptureManager m;m.bound=m.present=true;bool accepted=false;TS_ASSERT(requestBeePlayerCapture(b,p,m,o,accepted));
  p.action1434=2;p.motionSource15EC=1;p.capture.mash54=2;p.frame1018=1;p.model1530=4;o.press=true;
  BeeCapturePeer peer;peer.queryFlags=1;peer.family=12;peer.primary=1;peer.action=1;o.list.push_back(peer);
  TS_ASSERT(advanceBeePlayerCapture9(p,o));TS_ASSERT_EQUALS(p.action1434,3U);TS_ASSERT_EQUALS(p.motionSource15EC,2U);TS_ASSERT_EQUALS(p.motionSource15F0,4U);TS_ASSERT_EQUALS(p.model1530,12U);TS_ASSERT_EQUALS(o.loops,2U);
 }
 void testFemaleBeesBlockEscapeUntilFiveReadyAndRecoveryAlwaysBroadcasts(){using namespace Reevengi::HD;BeeCaptureActor b,p;Owner o(b,p);BeeCaptureManager m;m.bound=m.present=true;bool accepted=false;TS_ASSERT(requestBeePlayerCapture(b,p,m,o,accepted));p.action1434=2;
  BeeCapturePeer peer;peer.queryFlags=1;peer.family=12;peer.setting=4;peer.flags1444=1;o.list.push_back(peer);
  TS_ASSERT(advanceBeePlayerCapture9(p,o));TS_ASSERT_EQUALS(p.action1434,2U);
  o.list.clear();peer.flags1444=0x201;for(uint i=0;i<5;++i)o.list.push_back(peer);
  TS_ASSERT(advanceBeePlayerCapture9(p,o));TS_ASSERT_EQUALS(p.action1434,3U);o.finished=true;
  TS_ASSERT(advanceBeePlayerCapture9(p,o));TS_ASSERT_EQUALS(p.primary1430,1U);TS_ASSERT_EQUALS(o.calls.back(),uint32(kBeeCaptureRecovery));
 }
 void testMissingBindingsNeverBecomeSuccessfulCaptureOrCleanup(){using namespace Reevengi::HD;BeeCaptureActor b,p;Owner o(b,p);BeeCaptureManager m;bool accepted=true;
  TS_ASSERT(!requestBeePlayerCapture(b,p,m,o,accepted));TS_ASSERT(accepted);m.bound=m.present=true;o.bind=false;
  TS_ASSERT(!requestBeePlayerCapture(b,p,m,o,accepted));TS_ASSERT(accepted);
 }
};
