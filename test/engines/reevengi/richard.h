#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "common/crc.h"
#include "engines/reevengi/hd/combat.h"
#include "engines/reevengi/hd/richard.h"
#include "engines/reevengi/hd/room.h"
class HDRichardTestSuite : public CxxTest::TestSuite {
public:
 Reevengi::HD::ProgressState rescueCheckpoint() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.health=501;p.poisonFlags=5;
  p.campaign.set(0,98);p.campaign.set(1,41);p.inventory.add(6);p.inventory.slots[1].ammunition=4;p.equippedWeapon=6;
  p.inventory.addKey(45,5);p.inventory.add(27);p.fuelCanteenCharges=2;p.inventory.addHandgun(7);p.takeEmblem();return p;
 }
 void testRebeccaTransferProtectsChrisAndUsesOriginal850AndFiniteLoadout() {
  using namespace Reevengi::HD;auto p=rescueCheckpoint();const auto before=p;
  TS_ASSERT(beginRebeccaRescuePlayer(p));TS_ASSERT_EQUALS(p.character,0U);TS_ASSERT_EQUALS(p.activePlayerSex(),2U);TS_ASSERT_EQUALS(p.activePlayerModel(),3U);
  TS_ASSERT_EQUALS(p.health,850U);TS_ASSERT_EQUALS(p.maxHealth,850U);TS_ASSERT(p.validPlayerHealth());TS_ASSERT_EQUALS(p.poisonFlags,0U);
  TS_ASSERT_EQUALS(p.inventory.count(3),1U);TS_ASSERT_EQUALS(p.handgunRounds(),15U);TS_ASSERT_EQUALS(p.inventory.count(33),1U);TS_ASSERT_EQUALS(p.inventory.count(6),0U);
  TS_ASSERT_EQUALS(p.rescueClock,7200.f);TS_ASSERT_EQUALS(p.equippedWeapon,3U);TS_ASSERT(!memcmp(p.rescuePlayer.inventory.slots,before.inventory.slots,sizeof(before.inventory.slots)));
  TS_ASSERT(!beginRebeccaRescuePlayer(p));TS_ASSERT(!p.campaign.get(0,69));
 }
 void testRebeccaDamageAndHealingCannotHealChrisOrConsumeHisEquipment() {
  using namespace Reevengi::HD;auto p=rescueCheckpoint();const auto before=p;TS_ASSERT(beginRebeccaRescuePlayer(p));p.health=200;
  CampaignRandom random;TS_ASSERT(useRecoveryItem(p,1,random));TS_ASSERT_EQUALS(p.health,850U);
  TS_ASSERT(restoreRebeccaRescuePlayer(p,true));TS_ASSERT_EQUALS(p.health,501U);TS_ASSERT_EQUALS(p.maxHealth,1400U);TS_ASSERT_EQUALS(p.poisonFlags,1U);
  TS_ASSERT_EQUALS(p.equippedWeapon,6U);TS_ASSERT_EQUALS(p.firearmRounds(6),4U);TS_ASSERT_EQUALS(p.fuelCanteenCharges,2U);TS_ASSERT_EQUALS(p.activePlayerModel(),0U);
  TS_ASSERT(!memcmp(p.inventory.slots,before.inventory.slots,sizeof(before.inventory.slots)));TS_ASSERT(!p.campaign.get(0,69));TS_ASSERT(!restoreRebeccaRescuePlayer(p,true));
 }
 void testActiveRebeccaDiskStateRetainsTheProtectedFullChrisBag() {
  using namespace Reevengi::HD;auto p=rescueCheckpoint();TS_ASSERT(beginRebeccaRescuePlayer(p));p.health=700;p.rescueClock=3210.5f;
  Common::Array<byte>d;Common::String e;TS_ASSERT(encodeProgress(p,d,e));ProgressState q;TS_ASSERT(decodeProgress(d,q,e));
  TS_ASSERT_EQUALS(q.health,700U);TS_ASSERT_EQUALS(q.rescueClock,3210.5f);TS_ASSERT_EQUALS(q.rescuePlayer.health,501U);TS_ASSERT_EQUALS(q.rescuePlayer.inventory.count(69),1U);
  TS_ASSERT(restoreRebeccaRescuePlayer(q,true));TS_ASSERT_EQUALS(q.inventory.count(69),1U);TS_ASSERT_EQUALS(q.inventory.count(27),1U);TS_ASSERT(encodeProgress(q,d,e));
  auto bad=p;bad.rescuePlayer.health=2000;TS_ASSERT(!encodeProgress(bad,d,e));bad=p;bad.rescuePlayer.active=false;TS_ASSERT(!encodeProgress(bad,d,e));
 }
 void testLegacy24MigratesWithoutInventingARescueAndDeadlineIsIndependent() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();Common::Array<byte>d;Common::String e;TS_ASSERT(encodeProgress(p,d,e));
  d.resize(39948);WRITE_LE_UINT16(d.data()+4,24);WRITE_LE_UINT16(d.data()+6,39948);Common::CRC32 crc;WRITE_LE_UINT32(d.data()+39944,crc.crcFast(d.data(),39944));
  TS_ASSERT(decodeProgress(d,p,e));TS_ASSERT(!p.rescuePlayer.active);TS_ASSERT_EQUALS(p.rescueClock,0.f);
  p=rescueCheckpoint();TS_ASSERT(beginRebeccaRescuePlayer(p));p.richardClock=100;
  TS_ASSERT(!advanceYawnRescueClock(p,30,true));TS_ASSERT_EQUALS(p.rescueClock,7200.f);TS_ASSERT(advanceYawnRescueClock(p,30,false));TS_ASSERT_EQUALS(p.rescueClock,7170.f);TS_ASSERT_EQUALS(p.richardClock,100.f);
  TS_ASSERT(advanceYawnRescueClock(p,8000,false));TS_ASSERT_EQUALS(p.rescueClock,0.f);TS_ASSERT_EQUALS(p.health,850U); // Original timeout scene owns death on return.
 }
 void testPoisonRescueSerumUsesItsSeparateOriginalStock() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.campaign.set(0,97);p.campaign.set(0,98);p.campaign.set(3,128);
  TS_ASSERT_EQUALS(medicalSerumPickupBit(p),128U);
  p.campaign.set(1,41);TS_ASSERT_EQUALS(medicalSerumPickupBit(p),129U);
  RoomPickup serum;serum.item=78;serum.quantity=1;serum.collectedBit=129;
  TS_ASSERT(pickupAvailable(serum,p));p.health=501;p.poisonFlags=4;
  TS_ASSERT(p.collectPickup(78,1,129));TS_ASSERT_EQUALS(p.inventory.count(78),1U);
  TS_ASSERT_EQUALS(p.health,501U);TS_ASSERT_EQUALS(p.poisonFlags,4U);TS_ASSERT(!p.campaign.get(0,69));
  TS_ASSERT(!pickupAvailable(serum,p));TS_ASSERT(!p.campaign.get(1,42));
 }
 void testRescueSerumCannotLeakIntoAnOrdinaryOrWaitingRichardVisit() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();RoomPickup serum;serum.item=78;serum.quantity=1;serum.collectedBit=129;
  TS_ASSERT(!pickupAvailable(serum,p));p.campaign.set(1,41);p.campaign.set(0,97);
  TS_ASSERT_EQUALS(medicalSerumPickupBit(p),128U);TS_ASSERT(!pickupAvailable(serum,p));
  p.campaign.set(0,99);TS_ASSERT_EQUALS(medicalSerumPickupBit(p),129U);TS_ASSERT(pickupAvailable(serum,p));
  p.campaign.set(1,42);TS_ASSERT_EQUALS(medicalSerumPickupBit(p),128U);TS_ASSERT(!pickupAvailable(serum,p));
 }
 void testMedicalChoicesPreserveDeclinesLimitTreatmentsAndRetainSavedVisit() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.health=411;p.poisonFlags=5;p.poisonClock=9.25f;
  TS_ASSERT_EQUALS(medicalEvent(p,true),kMedicalNone);TS_ASSERT(!finishMedicalTreatment(p,kMedicalIntroduction,true));
  p.campaign.set(0,98);TS_ASSERT_EQUALS(medicalEvent(p,true),kMedicalAftermath);
  p.campaign.set(0,64);TS_ASSERT_EQUALS(medicalEvent(p,true),kMedicalIntroduction);
  TS_ASSERT(finishMedicalTreatment(p,kMedicalIntroduction,false));TS_ASSERT(p.campaign.get(0,65));TS_ASSERT(p.campaign.get(0,77));
  TS_ASSERT_EQUALS(p.health,411U);TS_ASSERT_EQUALS(p.poisonFlags,5U);TS_ASSERT(!p.campaign.get(0,67));
  TS_ASSERT(!finishMedicalTreatment(p,kMedicalFirstTreatment,true));
  Common::Array<byte> bytes;Common::String error;ProgressState restored;
  TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT(restored.campaign.get(0,77));
  for (MedicalEvent event:{kMedicalFirstTreatment,kMedicalSecondTreatment,kMedicalLastTreatment}) {
   p.campaign.set(0,77,false);TS_ASSERT_EQUALS(medicalEvent(p,false),event);
   const auto before=p.campaign;TS_ASSERT(finishMedicalTreatment(p,event,false));TS_ASSERT_EQUALS(p.health,411U);TS_ASSERT_EQUALS(p.poisonFlags,5U);
   p.campaign=before;TS_ASSERT(finishMedicalTreatment(p,event,true));TS_ASSERT_EQUALS(p.health,1400U);TS_ASSERT_EQUALS(p.poisonFlags,0U);TS_ASSERT_EQUALS(p.poisonClock,9.25f);
   p.health=411;p.poisonFlags=5;
  }
  p.campaign.set(0,77,false);TS_ASSERT_EQUALS(medicalEvent(p,false),kMedicalSleeping);
  TS_ASSERT(!finishMedicalTreatment(p,kMedicalLastTreatment,true));TS_ASSERT_EQUALS(p.health,411U);
 }
 void testLaterRebeccaStoryBranchDoesNotReplayRichardsMedicalIntroduction() {
  using namespace Reevengi::HD;ProgressState p;p.startChris();p.campaign.set(0,98);p.campaign.set(0,64);
  TS_ASSERT_EQUALS(medicalEvent(p,true),kMedicalIntroduction);
	  p.campaign.set(1,41);TS_ASSERT(!medicalRichardPresent(p));TS_ASSERT_EQUALS(medicalEvent(p,true),kMedicalNone);
	  p.campaign.set(0,35);TS_ASSERT(!medicalRichardPresent(p));p.campaign.set(1,42);TS_ASSERT(medicalRichardPresent(p));
	  p.campaign.set(1,41,false);p.campaign.set(1,42,false);p.campaign.set(0,35,false);
  p.campaign.set(0,70);TS_ASSERT(!medicalRichardPresent(p));
  p.campaign.set(0,35);TS_ASSERT(medicalRichardPresent(p));p.campaign.set(3,96);TS_ASSERT(!medicalRichardPresent(p));
 }
 void testUnresolvedQuestTransfersTheOnwardDoorRegionToItsReminder() {
  using namespace Reevengi::HD;Common::Array<RoomDoor> doors;doors.resize(3);RoomDoor &door=doors[1];door.enabled=true;door.stage=2;door.room=14;
  for(const auto &p:{Math::Vector2d(450,50),Math::Vector2d(600,50),Math::Vector2d(600,160),Math::Vector2d(450,160)}) door.polygon.push_back(p);
  Common::Array<RoomEvent> events;events.resize(6);events[3].type=10;const auto originalDoors=doors;const auto originalEvents=events;
  ProgressState state;state.startChris();Common::String error;
  TS_ASSERT(bindRichardBarrier(state,doors,events,error));TS_ASSERT(!doors[1].enabled);TS_ASSERT(events[3].enabled);TS_ASSERT_EQUALS(events[3].areaType,18U);TS_ASSERT_EQUALS(events[3].polygon,originalDoors[1].polygon);
  for(uint outcome:{98U,99U}) {doors=originalDoors;events=originalEvents;state.startChris();state.campaign.set(0,outcome);TS_ASSERT(bindRichardBarrier(state,doors,events,error));TS_ASSERT(doors[1].enabled);TS_ASSERT_EQUALS(events[3].areaType,0U);}
  doors=originalDoors;events=originalEvents;events[3].type=4;TS_ASSERT(!bindRichardBarrier(state,doors,events,error));TS_ASSERT(doors[1].enabled);
 }
 void testOriginalCabinetSerumIsModelLessAndStoryGatedThroughCollection() {
  using namespace Reevengi::HD; Common::Array<RoomEvent> events; events.resize(5);
  RoomEvent &cabinet=events[4]; cabinet.enabled=true;cabinet.type=4;cabinet.areaType=17;
  cabinet.polygon.push_back(Math::Vector2d(120,-40));cabinet.polygon.push_back(Math::Vector2d(190,-40));cabinet.polygon.push_back(Math::Vector2d(190,120));cabinet.polygon.push_back(Math::Vector2d(120,120));
  Common::Array<RoomPickup> items; Common::String error; TS_ASSERT(bindRoomPickups(1,0,events,items,error));TS_ASSERT_EQUALS(items.size(),1U);
  if(items.empty()) return;
  TS_ASSERT(!items[0].hasModel);TS_ASSERT_EQUALS(items[0].item,78U);TS_ASSERT_EQUALS(items[0].collectedBit,128U);
  ProgressState p;p.startChris();TS_ASSERT(!pickupAvailable(items[0],p));TS_ASSERT(finishRichardEvent(p,kRichardEncounter));TS_ASSERT(pickupAvailable(items[0],p));
  p.campaign.set(0,99);TS_ASSERT(!pickupAvailable(items[0],p));p.campaign.set(0,99,false);p.campaign.set(3,128);TS_ASSERT(!pickupAvailable(items[0],p));
  cabinet.type=10;TS_ASSERT(!bindRoomPickups(1,0,events,items,error));TS_ASSERT(items.empty());
 }
 void testEncounterReminderRescueAndLateReturnConserveStoryOwnership() {
  using namespace Reevengi::HD; ProgressState p; p.startChris();
  TS_ASSERT_EQUALS(richardEvent(p,false),kRichardNone); TS_ASSERT_EQUALS(richardEvent(p,true),kRichardEncounter);
  TS_ASSERT(!finishRichardEvent(p,kRichardRescue)); TS_ASSERT(!p.campaign.get(1,116));
  TS_ASSERT(finishRichardEvent(p,kRichardEncounter)); TS_ASSERT_EQUALS(p.richardClock,7200); TS_ASSERT(richardWaiting(p));
  TS_ASSERT(!finishRichardEvent(p,kRichardEncounter)); TS_ASSERT(finishRichardEvent(p,kRichardReminder)); TS_ASSERT(!finishRichardEvent(p,kRichardReminder));
  TS_ASSERT(p.inventory.add(78)); TS_ASSERT_EQUALS(richardEvent(p,true),kRichardRescue);
  TS_ASSERT(finishRichardEvent(p,kRichardRescue)); TS_ASSERT_EQUALS(p.inventory.count(78),0U); TS_ASSERT(p.campaign.get(0,98)); TS_ASSERT(p.campaign.get(3,219));
  TS_ASSERT(!finishRichardEvent(p,kRichardDeath)); TS_ASSERT(!finishRichardEvent(p,kRichardRescue));
  p.startChris(); TS_ASSERT(finishRichardEvent(p,kRichardEncounter)); p.richardClock=0; TS_ASSERT(p.inventory.add(78));
  TS_ASSERT_EQUALS(richardEvent(p,true),kRichardNone); TS_ASSERT_EQUALS(richardEvent(p,false),kRichardDeath);
  TS_ASSERT(finishRichardEvent(p,kRichardDeath)); TS_ASSERT(p.campaign.get(0,99)); TS_ASSERT(!p.campaign.get(0,98)); TS_ASSERT(!p.campaign.get(3,219)); TS_ASSERT_EQUALS(p.inventory.count(78),1U);
 }
 void testGlobalRescueTimerPausesInBothSourceRoomsAndSurvivesSavedProgress() {
  using namespace Reevengi::HD; ProgressState p; p.startChris(); TS_ASSERT(finishRichardEvent(p,kRichardEncounter));
  TS_ASSERT(!advanceRichardClock(p,2,4,30,false)); TS_ASSERT(!advanceRichardClock(p,2,13,30,false)); TS_ASSERT(!advanceRichardClock(p,1,0,30,true));
  TS_ASSERT_EQUALS(p.richardClock,7200); TS_ASSERT(advanceRichardClock(p,1,0,0.75f,false)); TS_ASSERT_EQUALS(p.richardClock,7199.25f);
  Common::Array<byte> data; Common::String error; ProgressState restored;
  TS_ASSERT(encodeProgress(p,data,error)); TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT_EQUALS(restored.richardClock,7199.25f);
  TS_ASSERT(advanceRichardClock(restored,2,5,7200,false)); TS_ASSERT_EQUALS(restored.richardClock,0); TS_ASSERT(!advanceRichardClock(restored,1,0,1,false));
  data.resize(2620); WRITE_LE_UINT16(data.data()+4,11); WRITE_LE_UINT16(data.data()+6,2620); const Common::CRC32 crc;
  WRITE_LE_UINT32(data.data()+2616,crc.crcFast(data.data(),2616)); TS_ASSERT(decodeProgress(data,restored,error)); TS_ASSERT_EQUALS(restored.richardClock,0); TS_ASSERT(restored.campaign.get(0,97));
 }
 void testInvalidSavedTimerDoesNotReplaceProgressOrConjureASecondRescue() {
  using namespace Reevengi::HD; ProgressState p; p.startChris(); Common::Array<byte> data; Common::String error;
  TS_ASSERT(encodeProgress(p,data,error)); const auto valid=data; const Common::CRC32 crc;
  for (uint bits:{0x7fc00000U,0x7f800000U,0xbf800000U,0x45e10001U}) {
   data=valid; WRITE_LE_UINT32(data.data()+2616,bits); WRITE_LE_UINT32(data.data()+data.size()-4,crc.crcFast(data.data(),data.size()-4)); ProgressState retained; retained.health=777;
   TS_ASSERT(!decodeProgress(data,retained,error)); TS_ASSERT_EQUALS(retained.health,777U); TS_ASSERT_EQUALS(retained.richardClock,0);
  }
  p.health=0; TS_ASSERT(!finishRichardEvent(p,kRichardEncounter)); TS_ASSERT(!p.campaign.get(0,97));
 }
};
