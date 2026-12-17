/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/greenhouse.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/combat.h"
#include "common/endian.h"
class HDGreenhouseTestSuite : public CxxTest::TestSuite {
 Common::Array<Reevengi::HD::RoomEvent> events(){Common::Array<Reevengi::HD::RoomEvent> e;e.resize(12);for(auto &a:e){a.enabled=true;a.type=4;a.polygon={Math::Vector2d(-10,-10),Math::Vector2d(-10,10),Math::Vector2d(10,10),Math::Vector2d(10,-10)};}e[2].type=0;e[2].number=1;e[3].type=11;e[3].number=76;e[7].type=0;e[7].number=2;e[9].type=2;return e;}
public:
 void testOriginalTendrilDamageIsNonlethalAndHonorsPlayerOwnership(){
  using namespace Reevengi::HD;for(uint difficulty=0;difficulty<4;++difficulty){ProgressState p;p.startChris(difficulty);PlayerDamageState damage;CampaignRandom rng,expected=rng;expected.next();expected.next();
   const uint hp=p.health;TS_ASSERT(applyGreenhouseTendrilHit(p,damage,rng,4));TS_ASSERT_EQUALS(hp-p.health,difficulty==3 ? 10U:20U);TS_ASSERT_EQUALS(damage.reaction,0);TS_ASSERT_EQUALS(memcmp(&rng,&expected,sizeof(rng)),0);
   const auto saved=rng;TS_ASSERT(!applyGreenhouseTendrilHit(p,damage,rng,0));TS_ASSERT_EQUALS(memcmp(&rng,&saved,sizeof(rng)),0);
   for(uint health:{1U,5U,10U}){p.health=health;damage=PlayerDamageState();TS_ASSERT(applyGreenhouseTendrilHit(p,damage,rng,0));TS_ASSERT_EQUALS(p.health,1U);TS_ASSERT_EQUALS(damage.reaction,4);}
   p.health=0;damage=PlayerDamageState();const auto dead=rng;TS_ASSERT(!applyGreenhouseTendrilHit(p,damage,rng,0));TS_ASSERT_EQUALS(memcmp(&rng,&dead,sizeof(rng)),0);
  }
 }

 void testPlantFacingReachAndFixedSectionsMatchTheOriginalRoom(){
  using namespace Reevengi::HD;const auto root=greenhouseOrigin(0);
  TS_ASSERT(greenhousePlayerClose(0,root+Math::Vector3d(0,0,199.99f),false));
  TS_ASSERT(!greenhousePlayerClose(0,root+Math::Vector3d(0,0,200),false));
  TS_ASSERT(!greenhousePlayerClose(0,root+Math::Vector3d(0,201,0),false));
  TS_ASSERT(!greenhousePlayerClose(0,root+Math::Vector3d(0,0,-100),false));
  TS_ASSERT(!greenhousePlayerClose(0,root+Math::Vector3d(100,0,100),false));
  TS_ASSERT(greenhousePlayerClose(0,root+Math::Vector3d(99,0,100),false));
  TS_ASSERT(!greenhousePlayerClose(0,root+Math::Vector3d(0,0,100),true));
  for(uint i:{2U,7U,8U})TS_ASSERT(!greenhousePlayerClose(i,greenhouseOrigin(i),false));
  const auto r=greenhouseOrigin(6);TS_ASSERT(greenhousePlayerClose(6,r+Math::Vector3d(100,0,100),false));
 }
 void testPlantActivationAttackSelectionAndRecoveryUseOriginalClips(){
  using namespace Reevengi::HD;Common::Array<MotionClip> clips;clips.resize(40);for(auto &c:clips){c.frames=41;c.loopFrame=0;}
  clips[15].frames=23;GreenhouseSection part;CampaignRandom random;const auto old=random;const auto far=Math::Vector3d(300,0,0);
  TS_ASSERT(advanceGreenhouseSection(part,0,clips,1,far,false,random));TS_ASSERT_EQUALS(part.state,0U);TS_ASSERT_EQUALS(memcmp(&old,&random,sizeof(old)),0);
  const auto near=greenhouseOrigin(0)+Math::Vector3d(0,0,100);
  TS_ASSERT(advanceGreenhouseSection(part,0,clips,1,near,false,random));TS_ASSERT_EQUALS(part.motion,15U);
  TS_ASSERT(advanceGreenhouseSection(part,0,clips,1,near,false,random));TS_ASSERT_EQUALS(part.state,2U);TS_ASSERT_EQUALS(memcmp(&old,&random,sizeof(old)),0);
  auto expected=random;const uint selected=expected.nextByte()%3==0 ? 22:21;
  TS_ASSERT(advanceGreenhouseSection(part,0,clips,1,near,false,random));TS_ASSERT_EQUALS(part.motion,selected);TS_ASSERT_EQUALS(part.frame,5);TS_ASSERT_EQUALS(memcmp(&expected,&random,sizeof(expected)),0);
  for(uint i=0;i<40;++i)TS_ASSERT(advanceGreenhouseSection(part,0,clips,1,far,true,random));
  TS_ASSERT_EQUALS(part.state,1U);TS_ASSERT_EQUALS(part.motion,9U);
 }
 void testPlantBusyAndMalformedUpdatesPreserveOwnership(){
  using namespace Reevengi::HD;Common::Array<MotionClip> clips;clips.resize(40);for(auto &c:clips){c.frames=268;c.loopFrame=0;}
  GreenhouseSection part;part.state=1;part.phase=1;part.motion=9;CampaignRandom random;const auto before=random;
  TS_ASSERT(advanceGreenhouseSection(part,0,clips,1,greenhouseOrigin(0),true,random));TS_ASSERT_EQUALS(part.state,1U);
  const auto frame=part.frame;TS_ASSERT(!advanceGreenhouseSection(part,0,clips,0,Math::Vector3d(),false,random));TS_ASSERT_EQUALS(part.frame,frame);TS_ASSERT_EQUALS(memcmp(&before,&random,sizeof(before)),0);
  part=GreenhouseSection();part.motion=2;for(uint i=0;i<300;++i)TS_ASSERT(advanceGreenhouseSection(part,2,clips,1,Math::Vector3d(),false,random));TS_ASSERT_EQUALS(part.state,0U);TS_ASSERT_EQUALS(memcmp(&before,&random,sizeof(before)),0);
 }
 void testWaterSpriteUsesSceneDepthWithoutWritingIt(){
  using namespace Reevengi::HD;GreenhouseWater water;GreenhouseWaterAtlas atlas;atlas.texture.width=atlas.texture.height=2;atlas.texture.pixels.resize(4);for(auto &p:atlas.texture.pixels)p=0x80ffffff;Common::Array<Common::Rect> cells;cells.push_back(Common::Rect(0,0,2,2));atlas.banks.push_back(cells);water.atlases.push_back(atlas);
  GreenhouseWaterLayer layer;layer.type=2;layer.billboard=true;layer.position=Math::Vector3d(0,50,0);layer.rotation=Math::Vector4d(0,0,0,1);layer.width=layer.height=30;water.layers[0].push_back(layer);
  RoomCamera camera={};camera.position[1]=50;camera.position[2]=200;camera.target[1]=50;camera.fovY=45;RoomProjection projection(camera,64,64);
  Graphics::Surface image;image.create(64,64,Graphics::PixelFormat::createFormatRGBA32());const uint32 base=image.format.RGBToColor(16,16,16);image.fillRect(image.getRect(),base);Common::Array<float> depth;depth.resize(4096);for(auto &z:depth)z=0;
  drawGreenhouseWater(water,0,10,image,projection,depth);TS_ASSERT_EQUALS(READ_UINT32(image.getBasePtr(32,32)),base);
  for(auto &z:depth)z=1;drawGreenhouseWater(water,0,10,image,projection,depth);TS_ASSERT_DIFFERS(READ_UINT32(image.getBasePtr(32,32)),base);for(auto z:depth)TS_ASSERT_EQUALS(z,1);image.free();
 }
 void testOriginalMaskIsBlockedUntilChemicalAndRedValve(){using namespace Reevengi::HD;ProgressState p;p.startChris();auto e=events();Common::String error;Common::Array<RoomPickup> pickups;TS_ASSERT(bindRoomPickups(1,12,e,pickups,error));TS_ASSERT_EQUALS(pickups.size(),6U);TS_ASSERT(configureGreenhouseEvents(e,p,error));TS_ASSERT(!e[8].enabled);TS_ASSERT(e[9].enabled);TS_ASSERT(!pickupAvailable(pickups[5],p));TS_ASSERT(!runGreenhouseValve(p,true));TS_ASSERT(!p.campaign.get(1,103));TS_ASSERT(p.inventory.add(76));TS_ASSERT(!addGreenhouseChemical(p,0));TS_ASSERT(addGreenhouseChemical(p,1));TS_ASSERT(!p.inventory.count(76));TS_ASSERT(!addGreenhouseChemical(p,1));TS_ASSERT(runGreenhouseValve(p,true));TS_ASSERT(p.campaign.get(1,103));TS_ASSERT(!p.campaign.get(1,102));TS_ASSERT(configureGreenhouseEvents(e,p,error));TS_ASSERT(e[8].enabled);TS_ASSERT(!e[9].enabled);TS_ASSERT(pickupAvailable(pickups[5],p));while(p.inventory.add(34)){}TS_ASSERT(!p.collectPickup(126,1,199));TS_ASSERT(!p.campaign.get(3,199));p.inventory.remove(1);TS_ASSERT(p.collectPickup(126,1,199));TS_ASSERT(!p.collectPickup(126,1,199));}
 void testGreenValvePoisonsHerbsButDoesNotPreventLaterRedSolution(){using namespace Reevengi::HD;ProgressState p;p.startChris();auto e=events();Common::Array<RoomPickup> pickups;Common::String error;TS_ASSERT(bindRoomPickups(1,12,e,pickups,error));p.inventory.add(76);TS_ASSERT(addGreenhouseChemical(p,1));TS_ASSERT(runGreenhouseValve(p,false));TS_ASSERT(p.campaign.get(1,102));TS_ASSERT(!p.campaign.get(1,103));TS_ASSERT(configureGreenhouseEvents(e,p,error));for(uint i=0;i<5;++i)TS_ASSERT(!pickupAvailable(pickups[i],p));TS_ASSERT(!e[8].enabled);TS_ASSERT(runGreenhouseValve(p,true));TS_ASSERT(pickupAvailable(pickups[5],p));Common::Array<byte> bytes;ProgressState restored;TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT(restored.campaign.get(1,101));TS_ASSERT(restored.campaign.get(1,102));TS_ASSERT(restored.campaign.get(1,103));TS_ASSERT(!restored.inventory.count(76));}
 void testMalformedProfileAndWrongItemLeaveStateUnchanged(){using namespace Reevengi::HD;ProgressState p;p.startChris();TS_ASSERT(!addGreenhouseChemical(p,0));TS_ASSERT_EQUALS(p.inventory.count(2),1U);TS_ASSERT(!p.campaign.get(1,101));auto e=events();e[3].number=77;Common::String error;TS_ASSERT(!configureGreenhouseEvents(e,p,error));TS_ASSERT(e[8].enabled);}
};
