/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/gallery.h"
class HDGalleryTestSuite : public CxxTest::TestSuite {
public:
 void testOriginalSixSwitchTruthTableAndPictureResources(){using namespace Reevengi::HD;
  const uint initial=0x7e;TS_ASSERT(!gallerySolution(initial));
  for(uint p=0;p<3;++p){TS_ASSERT_EQUALS(galleryColor(initial,p),0U);uint front=initial,back=initial;TS_ASSERT(toggleGallerySwitch(front,p,false));TS_ASSERT_EQUALS(galleryColor(front,p),1U);TS_ASSERT(toggleGallerySwitch(back,p,true));TS_ASSERT_EQUALS(galleryColor(back,p),2U);TS_ASSERT(toggleGallerySwitch(front,p,true));TS_ASSERT_EQUALS(galleryColor(front,p),3U);}
  uint s=initial;toggleGallerySwitch(s,0,false);toggleGallerySwitch(s,1,true);toggleGallerySwitch(s,2,true);TS_ASSERT_EQUALS(s,0x2cU);TS_ASSERT(gallerySolution(s));
  uint solutions=0;for(uint bits=0;bits<64;++bits)solutions+=gallerySolution(bits<<1);TS_ASSERT_EQUALS(solutions,1U);
  TS_ASSERT_EQUALS(galleryPictureModel(0,0),111U);TS_ASSERT_EQUALS(galleryPictureModel(0,1),112U);TS_ASSERT_EQUALS(galleryPictureModel(1,2),109U);TS_ASSERT_EQUALS(galleryPictureModel(2,2),117U);TS_ASSERT_EQUALS(galleryPictureModel(2,3),118U);TS_ASSERT_EQUALS(galleryPictureModel(3,0),0U);
 }
 void testMaskOwnershipAndSolvedStateUseExistingCampaignSave(){using namespace Reevengi::HD;
  Common::Array<RoomEvent> e;e.resize(8);for(uint i=0;i<4;++i){e[i].type=10;e[i].number=i;}e[4].number=1;e[6].type=2;e[7].type=4;for(uint i=0;i<4;++i)e[7].polygon.push_back(Math::Vector2d(i,0));Common::String error;
  TS_ASSERT(configureGalleryEvents(e,false,error));TS_ASSERT(e[4].enabled);TS_ASSERT(e[6].enabled);TS_ASSERT(!e[5].enabled);
  Common::Array<RoomPickup> items;TS_ASSERT(bindRoomPickups(1,0x17,e,items,error));TS_ASSERT_EQUALS(items.size(),1U);if(items.empty())return;
  TS_ASSERT_EQUALS(items[0].item,128U);TS_ASSERT_EQUALS(items[0].collectedBit,323U);
  ProgressState p;p.startChris();TS_ASSERT(pickupAvailable(items[0],p));p.campaign.set(1,147);TS_ASSERT(configureGalleryEvents(e,true,error));TS_ASSERT(!e[4].enabled);TS_ASSERT(!e[6].enabled);TS_ASSERT(e[7].enabled);
  TS_ASSERT(p.collectPickup(128,1,323));TS_ASSERT(!pickupAvailable(items[0],p));Common::Array<byte> bytes;ProgressState q;TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,q,error));TS_ASSERT(q.campaign.get(1,147));TS_ASSERT(q.campaign.get(3,323));TS_ASSERT_EQUALS(q.inventory.count(128),1U);TS_ASSERT(!q.campaign.get(1,52));
  TS_ASSERT_EQUALS(galleryScreen(5,true),10U);TS_ASSERT_EQUALS(galleryScreen(4,true),11U);TS_ASSERT_EQUALS(galleryScreen(5,false),5U);
 }
};
