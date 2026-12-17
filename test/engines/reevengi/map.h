#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/map.h"
#include "common/endian.h"
class HDMapTestSuite : public CxxTest::TestSuite {
 Common::Array<byte> image(){
  Common::Array<byte> b;b.resize(0x1c000);memset(b.data(),0,b.size());
  WRITE_LE_UINT16(b.data(),0x5a4d);WRITE_LE_UINT32(b.data()+60,64);WRITE_LE_UINT32(b.data()+64,0x4550);WRITE_LE_UINT16(b.data()+68,0x14c);WRITE_LE_UINT16(b.data()+70,2);WRITE_LE_UINT16(b.data()+84,64);WRITE_LE_UINT16(b.data()+88,0x10b);WRITE_LE_UINT32(b.data()+116,0x400000);
  WRITE_LE_UINT32(b.data()+164,0x830000);WRITE_LE_UINT32(b.data()+168,0x10000);WRITE_LE_UINT32(b.data()+172,0x200);
  WRITE_LE_UINT32(b.data()+204,0x8c8000);WRITE_LE_UINT32(b.data()+208,0x8000);WRITE_LE_UINT32(b.data()+212,0x10200);
  const uint counts[]={0,0,37,35,32,25,25};for(uint i=0;i<7;++i)WRITE_LE_UINT32(b.data()+0x760+i*4,counts[i]);
  const uint pairs[][2]={{0x10f,0x11e},{0x117,0x121},{0x20f,0x211},{0x302,0x30e},{0x305,0x31e},{0x30b,0x310},{0x314,0x31f},{0x319,0x31d},{0x406,0x418}};
  const uint contexts[][3]={{0x103,0x105,0x104},{0x103,0x103,0x104},{0x103,0x10f,0x104},{0x103,0x112,0x104},{0x103,0x11e,0x104},{0x103,0x21c,0x221},{0x109,0x109,0x113},{0x111,0x111,0x11d},{0x40d,0x40d,0x417},{0x40d,0x410,0x415}};
  const uint joined[][3]={{0x103,0x104,0x122},{0x109,0x113,0x123},{0x111,0x11d,0x124}};
  for(uint i=0;i<9;++i)for(uint j=0;j<2;++j)WRITE_LE_UINT32(b.data()+0xa20+i*8+j*4,pairs[i][j]);
  for(uint i=0;i<10;++i)for(uint j=0;j<3;++j)WRITE_LE_UINT32(b.data()+0x780+i*12+j*4,contexts[i][j]);
  for(uint i=0;i<3;++i)for(uint j=0;j<3;++j)WRITE_LE_UINT32(b.data()+0xa68+i*12+j*4,joined[i][j]);
  for(uint i=0;i<35;++i)WRITE_LE_UINT32(b.data()+0xd190+i*4,1);
  for(uint i=0;i<154;++i){byte *p=b.data()+0x11000+i*96;WRITE_LE_FLOAT32(p+16,8);WRITE_LE_FLOAT32(p+20,8);WRITE_LE_UINT32(p+28,2);WRITE_LE_UINT32(p+88,100);WRITE_LE_UINT32(p+92,120);}
  for(uint i=0;i<27;++i){byte *p=b.data()+0x8d8+i*12;WRITE_LE_UINT32(p,0x101);WRITE_LE_UINT32(p+4,2);WRITE_LE_UINT32(p+8,0xc305f8);}
  WRITE_LE_FLOAT32(b.data()+0x7f8,395);WRITE_LE_UINT32(b.data()+0x7fc,0x21d);WRITE_LE_FLOAT32(b.data()+0x800,0);WRITE_LE_UINT32(b.data()+0x804,0x101);
  return b;
 }
public:
 void testSourceJoinedContextAndPairAliasesRunBeforeHeightAndDoNotRequirePlayer(){
  using namespace Reevengi::HD;MapData d;Common::String error;TS_ASSERT(decodeMapData(image(),d,error));CampaignFlags flags;MapRoomContext context;context.stage=1;context.room=5;
  TS_ASSERT_EQUALS(d.aliasRoom(0x103,true,flags,context,false,0),0x104U);
  flags.set(5,d.get(1,34)->flag);TS_ASSERT_EQUALS(d.aliasRoom(0x103,true,flags,context,false,0),0x122U);
  TS_ASSERT_EQUALS(d.aliasRoom(0x103,false,flags,context,false,0),0xffffffffU);
  TS_ASSERT_EQUALS(d.aliasRoom(0x406,true,flags,context,false,0),0xffffffffU);
  flags.set(5,d.get(4,24)->flag);TS_ASSERT_EQUALS(d.aliasRoom(0x406,true,flags,context,false,0),0x418U);
 }
 void testContextEntryAliasIsNotReappliedAgainstItsOwnNewContextEveryFrame(){
  using namespace Reevengi::HD;MapData d;Common::String error;TS_ASSERT(decodeMapData(image(),d,error));CampaignFlags flags;MapRoomContext context;
  context.stage=1;context.room=5;d.visit(flags,1,3,0,&context,true);TS_ASSERT_EQUALS(context.stage,1U);TS_ASSERT_EQUALS(context.room,4U);
  for(uint i=0;i<10;++i){d.visit(flags,1,3,0,&context);TS_ASSERT_EQUALS(context.room,4U);TS_ASSERT_EQUALS(d.locate(1,3,0,flags,&context),d.get(1,4));}
  TS_ASSERT(!flags.get(5,d.get(1,3)->flag));
 }
 void testShelfLayoutRefreshUsesOnlyBankFiveAndSurvivesFurtherVisits(){
  using namespace Reevengi::HD;MapData d;Common::String error;TS_ASSERT(decodeMapData(image(),d,error));CampaignFlags flags;MapRoomContext context;d.visit(flags,4,6,0,&context,true);const auto before=flags;bool changed=false;
  TS_ASSERT(d.refreshRoomLayout(flags,4,6,context,changed));TS_ASSERT(changed);TS_ASSERT(!flags.get(5,d.get(4,6)->flag));TS_ASSERT(flags.get(5,d.get(4,24)->flag));TS_ASSERT_EQUALS(context.room,24U);
  TS_ASSERT(flags.get(7,d.get(4,6)->flag));TS_ASSERT(!d.visible(flags,*d.get(4,6)));TS_ASSERT(d.visible(flags,*d.get(4,24)));
  for(uint bank=0;bank<8;++bank)if(bank!=5)for(uint bit=0;bit<CampaignFlags::capacity(bank);++bit)TS_ASSERT_EQUALS(flags.get(bank,bit),before.get(bank,bit));
  d.visit(flags,4,6,0,&context);TS_ASSERT(!flags.get(5,d.get(4,6)->flag));TS_ASSERT_EQUALS(d.locate(4,6,0,flags,&context),d.get(4,24));
  MapRoomContext restored;d.visit(flags,4,6,0,&restored,true);TS_ASSERT_EQUALS(restored.room,24U);TS_ASSERT(!flags.get(5,d.get(4,6)->flag));
  const auto retained=flags;changed=true;TS_ASSERT(d.refreshRoomLayout(flags,4,5,context,changed));TS_ASSERT(!changed);TS_ASSERT_SAME_DATA(flags.words,retained.words,sizeof(flags.words));
 }
 void testCabinMapRevealsCourtyardRecordsWithoutExploringThemOrAdjacentAreas(){
  using namespace Reevengi::HD;auto b=image();
  // Original CC8E00 map304 mask16: r300/301/302/304/305/311..314.
  const uint rooms[]={0,1,2,4,5,17,18,19,20};
  for(uint room:rooms)WRITE_LE_UINT32(b.data()+0x11000+(72+room)*96+64,16);
  WRITE_LE_UINT32(b.data()+0x11000+(72+3)*96+64,8);
  MapData d;Common::String error;TS_ASSERT(decodeMapData(b,d,error));CampaignFlags flags;
  flags.set(3,502);d.visit(flags,3,20);TS_ASSERT(d.revealCourtyard(flags));
  for(uint room:rooms){const auto *record=d.get(3,room);TS_ASSERT(record);TS_ASSERT(d.visible(flags,*record));TS_ASSERT_EQUALS(d.explored(flags,*record),room==20);}
  TS_ASSERT(!d.visible(flags,*d.get(3,3)));TS_ASSERT(!d.visible(flags,*d.get(4,0)));TS_ASSERT(flags.get(3,502));TS_ASSERT(!flags.get(3,468));
  d.rooms.clear();const auto before=flags;TS_ASSERT(!d.revealCourtyard(flags));TS_ASSERT_SAME_DATA(before.words,flags.words,sizeof(flags.words));
 }
 void testFloorPlanUsesOneScaleAndCentersWithinBothMenuAspectRatios(){
  using namespace Reevengi::HD;const Common::Rect bounds(40,300,960,690);
  for(uint height:{450U,600U}){const Common::Rect viewport(28,100,772,height-76);MapViewTransform view;TS_ASSERT(fitMapView(bounds,viewport,view));const auto fitted=view.rectangle(bounds);
   TS_ASSERT(fitted.left>=viewport.left);TS_ASSERT(fitted.top>=viewport.top);TS_ASSERT(fitted.right<=viewport.right);TS_ASSERT(fitted.bottom<=viewport.bottom);
   TS_ASSERT_DELTA(float(fitted.width())/fitted.height(),float(bounds.width())/bounds.height(),.02f);
   auto center=view.point(Math::Vector2d(500,495));TS_ASSERT_DELTA(center.getX(),400,.01f);TS_ASSERT_DELTA(center.getY(),(viewport.top+viewport.bottom)*.5f,.01f);
   const auto x=view.point(Math::Vector2d(140,300)),y=view.point(Math::Vector2d(40,400)),origin=view.point(Math::Vector2d(40,300));TS_ASSERT_DELTA(x.getX()-origin.getX(),y.getY()-origin.getY(),.0001f);
  }
  MapViewTransform view;view.scale=7;TS_ASSERT(!fitMapView(Common::Rect(),Common::Rect(0,0,800,450),view));TS_ASSERT_EQUALS(view.scale,7);
 }

 void testOwnedExecutableLayoutIsBoundedAndFailuresAreTransactional(){using namespace Reevengi::HD;MapData d;Common::String error;auto b=image();TS_ASSERT(decodeMapData(b,d,error));TS_ASSERT_EQUALS(d.rooms.size(),154U);TS_ASSERT_EQUALS(d.get(1,6)->flag,6U);TS_ASSERT_EQUALS(d.get(2,2)->flag,39U);TS_ASSERT_EQUALS(d.get(5,24)->flag,153U);TS_ASSERT(!d.get(0,0));TS_ASSERT(!d.get(2,35));TS_ASSERT_EQUALS(d.stageFor(0,2),1U);
  WRITE_LE_UINT32(b.data()+0x11000+80,1000);TS_ASSERT(!decodeMapData(b,d,error));TS_ASSERT_EQUALS(d.rooms.size(),154U);TS_ASSERT_EQUALS(d.rooms[0].source.left,0);b=image();WRITE_LE_UINT32(b.data()+0x11000+16,0x7fc00000);TS_ASSERT(!decodeMapData(b,d,error));b=image();b.resize(0x17000);TS_ASSERT(!decodeMapData(b,d,error));b=image();WRITE_LE_UINT32(b.data()+172,0xfffffff0);TS_ASSERT(!decodeMapData(b,d,error));}
 void testVisitedAndOwnedMapBitsStayIndependentOfInventoryAndOtherBanks(){using namespace Reevengi::HD;MapData d;Common::String error;TS_ASSERT(decodeMapData(image(),d,error));CampaignFlags flags;const auto &r=*d.get(1,6);TS_ASSERT(!d.visible(flags,r));d.visit(flags,1,6);TS_ASSERT(d.explored(flags,r));TS_ASSERT(d.visible(flags,r));TS_ASSERT(!flags.get(3,6));TS_ASSERT(flags.get(7,6));flags.set(7,5);TS_ASSERT(d.visible(flags,*d.get(1,5)));TS_ASSERT(!d.explored(flags,*d.get(1,5)));d.visit(flags,9,1000);TS_ASSERT_EQUALS(flags.words[0],0U);}
 void testHeightBoundariesSelectAndRetainBothStairwellFloors(){using namespace Reevengi::HD;MapData d;Common::String error;TS_ASSERT(decodeMapData(image(),d,error));CampaignFlags flags;
  TS_ASSERT_EQUALS(d.locate(1,1,394.999f,flags),d.get(1,1));TS_ASSERT_EQUALS(d.locate(1,1,395,flags),d.get(2,29));TS_ASSERT_EQUALS(d.locate(1,1,401,flags),d.get(2,29));
  d.visit(flags,1,1,0);d.visit(flags,1,1,400);TS_ASSERT(d.explored(flags,*d.get(1,1)));TS_ASSERT(d.explored(flags,*d.get(2,29)));TS_ASSERT(!d.explored(flags,*d.get(1,2)));
  auto b=image();WRITE_LE_UINT32(b.data()+0x8e0,0xffffffff);TS_ASSERT(!decodeMapData(b,d,error));TS_ASSERT_EQUALS(d.locate(1,1,400,flags),d.get(2,29));b=image();WRITE_LE_UINT32(b.data()+0x7f8,0x7fc00000);TS_ASSERT(!decodeMapData(b,d,error));
 }
 void testFirstFloorMapKeepsCombinedRoomOutlinesAndDoesNotInventVisits(){using namespace Reevengi::HD;MapData d;Common::String error;auto b=image();for(uint i=0;i<37;++i)WRITE_LE_UINT32(b.data()+0x11000+i*96+64,1);TS_ASSERT(decodeMapData(b,d,error));CampaignFlags flags;d.visit(flags,1,34);d.visit(flags,1,3);TS_ASSERT(d.revealMansionFirstFloor(flags));TS_ASSERT(d.visible(flags,*d.get(1,34)));TS_ASSERT(!d.visible(flags,*d.get(1,3)));TS_ASSERT(!d.visible(flags,*d.get(1,4)));TS_ASSERT(d.visible(flags,*d.get(1,5)));TS_ASSERT(!d.explored(flags,*d.get(1,5)));TS_ASSERT(!d.visible(flags,*d.get(2,2)));}
 void testMapUsesAuthoredProjectionAndDistinctFloorRoomRecords(){using namespace Reevengi::HD;MapRoom r;r.x=431;r.y=474;r.originX=86;r.originY=-93;r.scaleX=8.85f;r.scaleY=8;r.source=Common::Rect(0,0,184,256);auto p=r.position(Math::Vector3d(100,400,-100));TS_ASSERT_EQUALS(p.getX(),530.f);TS_ASSERT_EQUALS(p.getY(),555.f);TS_ASSERT_EQUALS(r.bounds().width(),172);TS_ASSERT_EQUALS(r.bounds().height(),205);TS_ASSERT_EQUALS(r.position(Math::Vector3d(100,0,-100)),p);}
 void testMapAcquisitionUsesOriginalBitMaskWithoutMarkingRoomsExplored(){
  using namespace Reevengi::HD;auto b=image();WRITE_LE_UINT32(b.data()+0x11000+39*96+64,4);WRITE_LE_UINT32(b.data()+0x11000+42*96+64,5);WRITE_LE_UINT32(b.data()+0x11000+40*96+64,2);
  MapData d;Common::String error;TS_ASSERT(decodeMapData(b,d,error));CampaignFlags flags;flags.set(3,38);TS_ASSERT(d.revealMansionSecondFloor(flags));TS_ASSERT(flags.get(7,39));TS_ASSERT(flags.get(7,42));TS_ASSERT(!flags.get(7,40));TS_ASSERT(!flags.get(5,39));TS_ASSERT(flags.get(3,38));
  d.rooms.clear();const auto before=flags;TS_ASSERT(!d.revealMansionSecondFloor(flags));TS_ASSERT_SAME_DATA(before.words,flags.words,sizeof(flags.words));
 }
};
