#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/items.h"

class HDItemRulesTestSuite : public CxxTest::TestSuite {
	Common::Array<byte> fixture() {
		Common::Array<byte> d; d.resize(0x26200); memset(d.data(),0,d.size());
		WRITE_LE_UINT16(d.data(),0x5a4d); WRITE_LE_UINT32(d.data()+60,0x80);
		WRITE_LE_UINT32(d.data()+0x80,0x4550); WRITE_LE_UINT16(d.data()+0x84,0x14c); WRITE_LE_UINT16(d.data()+0x86,3);
		WRITE_LE_UINT16(d.data()+0x94,0x60); WRITE_LE_UINT16(d.data()+0x98,0x10b); WRITE_LE_UINT32(d.data()+0xb4,0x400000);
		WRITE_LE_UINT32(d.data()+0x104,0x8c0000); WRITE_LE_UINT32(d.data()+0x108,0x6000); WRITE_LE_UINT32(d.data()+0x10c,0x200);
		WRITE_LE_UINT32(d.data()+0x12c,0x820000); WRITE_LE_UINT32(d.data()+0x130,0x10000); WRITE_LE_UINT32(d.data()+0x134,0x6200);
		WRITE_LE_UINT32(d.data()+0x154,0x830000); WRITE_LE_UINT32(d.data()+0x158,0x10000); WRITE_LE_UINT32(d.data()+0x15c,0x16200);
		const uint fileBits[4][7]={{492,483,507,499,500,501,510},{481,509,480,482,490,486},{491,484,485,502,496,497,506},{488,508,489,487,498}};
		const uint fileSlots[4][7]={{0,1,2,3,3,3,4},{0,1,2,3,3,4},{0,1,2,3,3,3,4},{0,1,2,3,4}};
		for(uint group=0;group<4;++group){
			const uint count=group==1 ? 6:group==3 ? 5:7,offset=0xc760+group*0x70;
			WRITE_LE_UINT32(d.data()+0x16200+0xc910+group*8,0xc30000+offset);
			WRITE_LE_UINT32(d.data()+0x16200+0xc914+group*8,count);
			for(uint i=0;i<count;++i){byte *row=d.data()+0x16200+offset+i*16;const uint slot=fileSlots[group][i];
				WRITE_LE_UINT32(row,fileBits[group][i]);WRITE_LE_UINT32(row+4,slot);WRITE_LE_UINT32(row+8,11+group*5+slot);WRITE_LE_UINT32(row+12,35+group*5+slot);
			}
		}
		const uint keyItems[] = {0,43,44,45,46,47,48,49,50,54,55,62,63,110,0xffffffffU,0xffffffffU,0xffffffffU,0xffffffffU,0xffffffffU,0xffffffffU,30,0xffffffffU,0xffffffffU};
		for (uint i = 0; i < 23; ++i) {
			WRITE_LE_UINT32(d.data()+0x6200+0xff20+i*4,keyItems[i]);
			WRITE_LE_UINT32(d.data()+0x6200+0x3330+i*4,i);
			WRITE_LE_UINT32(d.data()+0x6200+0x3390+i*4,20+i);
		}
		const uint ids[] = {34,35,39};
		for (uint i = 0; i < 3; ++i) {
			byte *p = d.data()+0x200+0x11d0+ids[i]*144;
			WRITE_LE_UINT32(p,10+i); WRITE_LE_UINT32(p+4,20+i); WRITE_LE_UINT32(p+80,16);
			if (i < 2) { WRITE_LE_UINT32(p+84,1); WRITE_LE_UINT32(p+88,0xcc0800+i*16); }
		}
		WRITE_LE_UINT32(d.data()+0xa00,35); WRITE_LE_UINT32(d.data()+0xa04,39);
		WRITE_LE_UINT32(d.data()+0xa10,34); WRITE_LE_UINT32(d.data()+0xa14,39);
		return d;
	}
public:
 void testFileCatalogCollectionAndVariantPrioritySurviveSaveWithoutBagSlots(){
  using namespace Reevengi::HD;ItemRules rules;Common::String error;TS_ASSERT(decodeItemRules(fixture(),rules,error));TS_ASSERT_EQUALS(rules.fileMenu.size(),25U);
  ProgressState p;p.startChris();TS_ASSERT(rules.collectedFiles(p.campaign).empty());
  for(const auto &entry:rules.fileMenu)p.campaign.set(3,entry.collectedBit);
  const Inventory bag=p.inventory;auto files=rules.collectedFiles(p.campaign);TS_ASSERT_EQUALS(files.size(),20U);
  TS_ASSERT_EQUALS(files[8],28U);TS_ASSERT_EQUALS(files[11],11U);TS_ASSERT_EQUALS(files[13],23U);
  p.campaign.set(3,497,false);TS_ASSERT_EQUALS(rules.collectedFiles(p.campaign)[13],24U);
  p.campaign.set(3,496,false);TS_ASSERT_EQUALS(rules.collectedFiles(p.campaign)[13],29U);
  p.campaign.set(3,490,false);TS_ASSERT_EQUALS(rules.collectedFiles(p.campaign)[8],8U);
  Common::Array<byte> bytes;ProgressState restored;TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));
  TS_ASSERT_EQUALS(rules.collectedFiles(restored.campaign),rules.collectedFiles(p.campaign));TS_ASSERT_EQUALS(memcmp(bag.slots,p.inventory.slots,sizeof(bag.slots)),0);
 }
 void testMalformedFileCatalogCannotPublishPartialItemRules(){
  using namespace Reevengi::HD;
  for(uint mode=0;mode<5;++mode){auto d=fixture();byte *row=d.data()+0x16200+0xc760;
   if(mode==0)WRITE_LE_UINT32(d.data()+0x16200+0xc914,17);
   if(mode==1)WRITE_LE_UINT32(row,CampaignFlags::capacity(3));
   if(mode==2)WRITE_LE_UINT32(row+4,5);
   if(mode==3)WRITE_LE_UINT32(row+16,READ_LE_UINT32(row));
   if(mode==4)WRITE_LE_UINT32(row+8,99);
   ItemRules rules;Common::String error;TS_ASSERT(!decodeItemRules(d,rules,error));TS_ASSERT(rules.items.empty());TS_ASSERT(rules.fileMenu.empty());
  }
 }
 void testRuntimeLastBooksRevealTheirOwnMedalsInAFullBagAndSave(){
  using namespace Reevengi::HD;ItemRules rules;rules.items.resize(133);auto &cover=rules.items[32];cover.name=142;cover.description=236;cover.flags=0x8000;
  ItemRecipe recipe;recipe.other=129;recipe.result=71;cover.recipes.push_back(recipe);auto &score=rules.items[71];score.name=233;score.description=236;score.flags=0x8000;
  rules.items[51].name=184;rules.items[52].name=186;Common::String error;TS_ASSERT(initializeRuntimeItemRules(rules,error));
  for(uint i=0;i<2;++i){const auto *book=rules.get(91+i);TS_ASSERT(book);TS_ASSERT_EQUALS(book->name,284+i*2);TS_ASSERT_EQUALS(book->examineMessage,288U);
   ProgressState p;p.startChris();p.inventory=Inventory();p.inventory.capacity=1;TS_ASSERT(p.inventory.add(91+i));p.campaign.set(3,364);p.health=350;
   for(float yaw:{0.f,float(M_PI/2),float(M_PI)}){TS_ASSERT(!rules.examine(p,0,91+i,0,yaw));TS_ASSERT_EQUALS(p.inventory.count(91+i),1U);}
   TS_ASSERT(!rules.examine(p,1,91+i,0,-float(M_PI/2)));TS_ASSERT(rules.examine(p,0,91+i,0,-float(M_PI/2)));
   TS_ASSERT_EQUALS(p.inventory.count(51+i),1U);TS_ASSERT_EQUALS(p.inventory.count(91+i),0U);TS_ASSERT_EQUALS(p.health,350U);TS_ASSERT(p.campaign.get(3,364));TS_ASSERT(!p.campaign.get(2,584));
   Common::Array<byte> bytes;ProgressState restored;TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,restored,error));TS_ASSERT_EQUALS(restored.inventory.count(51+i),1U);TS_ASSERT(restored.campaign.get(3,364));
  }
 }
 void testMalformedLastBookPlaceholderRefusesAllRuntimePublication(){
  using namespace Reevengi::HD;ItemRules rules;rules.items.resize(133);auto &cover=rules.items[32];cover.name=142;cover.description=236;cover.flags=0x8000;
  ItemRecipe recipe;recipe.other=129;recipe.result=71;cover.recipes.push_back(recipe);auto &score=rules.items[71];score.name=233;score.description=236;score.flags=0x8000;
  rules.items[92].description=7;Common::String error;TS_ASSERT(!initializeRuntimeItemRules(rules,error));
  TS_ASSERT(!rules.get(91));TS_ASSERT(!rules.get(115));TS_ASSERT(!rules.get(129));TS_ASSERT_EQUALS(rules.items[92].description,7U);
 }
 void testTopAndSpineInspectionUseTheirOriginalRotatedFaceBasis(){
  using namespace Reevengi::HD;ItemRules rules;rules.items.resize(133);rules.items[101].name=303;rules.items[101].examineDirection=2;rules.items[92].name=286;rules.items[92].examineDirection=5;
  TS_ASSERT(rules.canExamine(101,float(M_PI/2),0));TS_ASSERT(!rules.canExamine(101,float(M_PI/2),float(M_PI)));TS_ASSERT(!rules.canExamine(101,float(M_PI/2),float(M_PI/2)));
  TS_ASSERT(rules.canExamine(92,0,-float(M_PI/2)));TS_ASSERT(!rules.canExamine(92,0,float(M_PI/2)));TS_ASSERT(!rules.canExamine(92,float(M_PI/2),0));
 }
 void testFirstAidBoxLidReplacesItsOwnSlotWithoutHealingOrNeedingFreeSpace(){
  using namespace Reevengi::HD;ItemRules rules;rules.items.resize(133);auto &cover=rules.items[32];cover.name=142;cover.description=236;cover.flags=0x8000;ItemRecipe recipe;recipe.other=129;recipe.result=71;cover.recipes.push_back(recipe);auto &score=rules.items[71];score.name=233;score.description=236;score.flags=0x8000;rules.items[33].name=146;Common::String error;
  TS_ASSERT(initializeRuntimeItemRules(rules,error));const auto *box=rules.get(101);TS_ASSERT(box);TS_ASSERT_EQUALS(box->name,303U);TS_ASSERT_EQUALS(box->examineResult,33U);TS_ASSERT_EQUALS(box->examineMessage,305U);
  ProgressState p;p.startChris();p.inventory=Inventory();p.inventory.capacity=1;TS_ASSERT(p.inventory.add(101));p.health=350;
  TS_ASSERT(!rules.examine(p,0,101,0,0));TS_ASSERT_EQUALS(p.inventory.count(101),1U);TS_ASSERT(rules.examine(p,0,101,float(M_PI/2),0));TS_ASSERT_EQUALS(p.inventory.count(33),1U);TS_ASSERT_EQUALS(p.health,350U);TS_ASSERT_EQUALS(p.inventory.count(101),0U);
 }
	void testEasternDoorWearIsDirectionalAndSavedWithoutChangingDifficulty() {
		using namespace Reevengi::HD;
		for (uint difficulty = 0; difficulty < 4; ++difficulty) {
			ProgressState state; state.startChris(); state.supplyDifficulty = difficulty;
			for (uint uses = 0; uses < 3; ++uses) {
				TS_ASSERT_EQUALS(eastDoorAction(1,10,2,7,state),kEastDoorOrdinary);
				TS_ASSERT_EQUALS(eastDoorAction(2,7,1,24,state),kEastDoorOrdinary);
				TS_ASSERT_EQUALS(eastDoorAction(2,7,1,10,state),uses < 2 ? kEastDoorWarning : kEastDoorBroken);
				Common::Array<byte> bytes; Common::String error; ProgressState restored;
				TS_ASSERT(encodeProgress(state,bytes,error)); TS_ASSERT(decodeProgress(bytes,restored,error));
				TS_ASSERT_EQUALS(eastDoorAction(2,7,1,10,restored),eastDoorAction(2,7,1,10,state));
				TS_ASSERT_EQUALS(restored.supplyDifficulty,difficulty);
				TS_ASSERT_EQUALS(recordEastDoorPassage(state),uses < 2);
			}
			TS_ASSERT(state.campaign.get(1,355)); TS_ASSERT(state.campaign.get(1,356));
		}
	}
	void testEasternDoorRepairRequiresOriginalStoryGateAndAcknowledgement() {
		using namespace Reevengi::HD; ProgressState state; state.startChris();
		TS_ASSERT(!acknowledgeEastDoorRepair(state));
		TS_ASSERT(recordEastDoorPassage(state)); TS_ASSERT(recordEastDoorPassage(state));
		state.campaign.set(4,240); state.campaign.set(4,14,false);
		TS_ASSERT(!acknowledgeEastDoorRepair(state));
		state.campaign.set(3,69);
		TS_ASSERT_EQUALS(eastDoorAction(2,7,1,10,state),kEastDoorRepair);
		TS_ASSERT(!recordEastDoorPassage(state)); TS_ASSERT(acknowledgeEastDoorRepair(state));
		TS_ASSERT(!acknowledgeEastDoorRepair(state)); TS_ASSERT(state.campaign.get(4,14));
		TS_ASSERT(!state.campaign.get(4,240)); TS_ASSERT(state.campaign.get(1,357));
		TS_ASSERT_EQUALS(eastDoorAction(2,7,1,10,state),kEastDoorOrdinary);
		Common::Array<byte> bytes; Common::String error; ProgressState restored;
		TS_ASSERT(encodeProgress(state,bytes,error)); TS_ASSERT(decodeProgress(bytes,restored,error));
		TS_ASSERT_EQUALS(eastDoorAction(2,7,1,10,restored),kEastDoorOrdinary);
		restored.startChris(); TS_ASSERT_EQUALS(eastDoorAction(2,7,1,10,restored),kEastDoorWarning);
	}
	void testRuntimeMusicPagesInitializeWithoutGrantingItemsAndCombineBothWays() {
		using namespace Reevengi::HD;ItemRules rules;rules.items.resize(133);Common::String error;
		ItemDefinition &cover=rules.items[32];cover.name=142;cover.description=236;cover.flags=0x8000;
		ItemRecipe recipe;recipe.other=129;recipe.result=71;cover.recipes.push_back(recipe);
		ItemDefinition &score=rules.items[71];score.name=233;score.description=236;score.flags=0x8000;
		TS_ASSERT(initializeRuntimeItemRules(rules,error));
        const auto *control=rules.get(110);TS_ASSERT(control);TS_ASSERT_EQUALS(control->name,343U);TS_ASSERT_EQUALS(control->description,344U);TS_ASSERT_EQUALS(control->flags,1U);TS_ASSERT_EQUALS(control->examineType,1U);TS_ASSERT(control->recipes.empty());
        TS_ASSERT_EQUALS(rules.get(129)->name,392U);TS_ASSERT_EQUALS(rules.get(129)->description,395U);
  for(uint direction=0;direction<2;++direction){Inventory bag;bag.capacity=2;TS_ASSERT(bag.add(116));TS_ASSERT(bag.add(117));
   TS_ASSERT(rules.combine(bag,direction,1-direction));TS_ASSERT_EQUALS(bag.count(118),1U);TS_ASSERT_EQUALS(bag.count(116),0U);TS_ASSERT_EQUALS(bag.count(117),0U);TS_ASSERT(!rules.combine(bag,0,1));}
  TS_ASSERT_EQUALS(rules.get(115)->name,353U);TS_ASSERT_EQUALS(rules.get(118)->description,362U);
		const auto retained=rules.items[129];TS_ASSERT(!initializeRuntimeItemRules(rules,error));TS_ASSERT_EQUALS(rules.items[129].name,retained.name);
		for(uint direction=0;direction<2;++direction) {
			ProgressState p;p.startChris();p.inventory.capacity=2;p.inventory.slots[0]=InventorySlot();TS_ASSERT(p.inventory.add(32));TS_ASSERT(p.inventory.add(129));p.campaign.set(3,65);
			TS_ASSERT(rules.combine(p.inventory,direction,1-direction));TS_ASSERT_EQUALS(p.inventory.count(71),1U);TS_ASSERT_EQUALS(p.inventory.count(32),0U);TS_ASSERT_EQUALS(p.inventory.count(129),0U);TS_ASSERT(p.campaign.get(3,65));
			Common::Array<byte> bytes;ProgressState loaded;TS_ASSERT(encodeProgress(p,bytes,error));TS_ASSERT(decodeProgress(bytes,loaded,error));TS_ASSERT_EQUALS(loaded.inventory.count(71),1U);
			TS_ASSERT(!rules.combine(p.inventory,0,1));TS_ASSERT_EQUALS(p.inventory.count(71),1U);
		}
	}
	void testCollarButtonAndCoinUseSameFullBagSlotWithoutGrantingAcquisitionFlags() {
		using namespace Reevengi::HD; ItemRules rules; Common::String error;
		TS_ASSERT(decodeItemRules(fixture(),rules,error));
		rules.items[24].name=122; rules.items[24].examineType=4; rules.items[24].examineDirection=0; rules.items[24].examineResult=23; rules.items[24].examineMessage=124;
		rules.items[23].name=118; rules.items[23].examineType=2; rules.items[23].examineDirection=1; rules.items[23].examineResult=29; rules.items[23].examineMessage=121;
		rules.items[29].name=130;
		ProgressState state; state.inventory.capacity=2; state.inventory.add(24); state.inventory.add(34);
		TS_ASSERT(!rules.examine(state,0,24,0,float(M_PI))); TS_ASSERT_EQUALS(state.inventory.slots[0].item,24U);
		TS_ASSERT(rules.examine(state,0,24,0,0)); TS_ASSERT_EQUALS(state.inventory.slots[0].item,23U);
		TS_ASSERT(!rules.examine(state,0,23,0,0)); TS_ASSERT(rules.examine(state,0,23,0,float(M_PI)));
		TS_ASSERT_EQUALS(state.inventory.slots[0].item,29U); TS_ASSERT_EQUALS(state.inventory.slots[1].item,34U);
		TS_ASSERT(!state.campaign.get(3,215)); TS_ASSERT(!state.campaign.get(1,112)); TS_ASSERT(!state.campaign.get(6,46));
		Common::Array<byte> bytes; ProgressState restored; TS_ASSERT(encodeProgress(state,bytes,error)); TS_ASSERT(decodeProgress(bytes,restored,error));
		TS_ASSERT_EQUALS(restored.inventory.slots[0].item,29U);
	}
	void testSpecialButtonHandlerRejectsForeignOrCorruptCollarMetadata() {
		using namespace Reevengi::HD; ItemRules rules; Common::String error; TS_ASSERT(decodeItemRules(fixture(),rules,error));
		rules.items[24].name=122; rules.items[24].examineType=4; rules.items[24].examineDirection=0; rules.items[24].examineResult=23; rules.items[24].examineMessage=124; rules.items[23].name=118;
		for (uint fault=0;fault<5;++fault) {
			ItemRules copy=rules; ProgressState state; state.inventory.add(24);
			if (fault==0) copy.items[24].examineResult=34;
			if (fault==1) copy.items[24].examineMessage=123;
			if (fault==2) copy.items[24].examineDirection=6;
			if (fault==3) state.inventory.slots[0].quantity=2;
			if (fault==4) copy.items[23].name=0;
			TS_ASSERT(!copy.examine(state,0,24,0,0)); TS_ASSERT_EQUALS(state.inventory.slots[0].item,24U);
		}
	}
	void testBookKeyExtractionUsesTheSameFullBagSlotAndRetainsTheFileInSaves() {
		using namespace Reevengi::HD; ItemRules rules; Common::String error;
		TS_ASSERT(decodeItemRules(fixture(),rules,error));
		rules.items[22].name=114; rules.items[22].examineType=8; rules.items[22].examineDirection=1;
		rules.items[45].name=160;
		ProgressState state; state.inventory.capacity=2; state.inventory.add(22); state.inventory.add(34); state.campaign.set(3,106);
		TS_ASSERT(!rules.examine(state,0,22,0,0)); TS_ASSERT(!state.campaign.get(3,507));
		TS_ASSERT(rules.examine(state,0,22,0,float(M_PI)));
		TS_ASSERT_EQUALS(state.inventory.slots[0].item,45U); TS_ASSERT_EQUALS(state.inventory.slots[0].uses,4);
		TS_ASSERT_EQUALS(state.inventory.slots[1].item,34U); TS_ASSERT(!state.inventory.count(22));
		TS_ASSERT(state.campaign.get(3,106)); TS_ASSERT(state.campaign.get(3,507)); TS_ASSERT(!state.campaign.get(6,45));
		TS_ASSERT(!rules.examine(state,0,22,0,float(M_PI)));
		Common::Array<byte> bytes; ProgressState loaded; TS_ASSERT(encodeProgress(state,bytes,error));
		TS_ASSERT(decodeProgress(bytes,loaded,error)); TS_ASSERT(loaded.campaign.get(3,507));
		TS_ASSERT_EQUALS(loaded.inventory.slots[0].uses,4);
	}
	void testBookExtractionRefusesMalformedOwnershipAndAlreadyObtainedKeysWithoutMutation() {
		using namespace Reevengi::HD; ItemRules rules; Common::String error;
		TS_ASSERT(decodeItemRules(fixture(),rules,error));
		rules.items[22].name=114; rules.items[22].examineType=8; rules.items[22].examineDirection=1; rules.items[45].name=160;
		for (uint fault=0;fault<8;++fault) {
			ItemRules copy=rules; ProgressState state; state.inventory.add(22);
			if (fault==0) state.inventory.slots[0].quantity=2;
			if (fault==1) state.inventory.slots[0].uses=1;
			if (fault==2) state.campaign.set(3,507);
			if (fault==3) state.inventory.addKey(45,4);
			if (fault==4) { state.itemBox.slots[0].item=45; state.itemBox.slots[0].quantity=1; state.itemBox.slots[0].uses=4; }
			if (fault==5) copy.items[45].name=0;
			if (fault==6) copy.items[22].examineResult=45;
			if (fault==7) copy.items[22].examineDirection=6;
			const bool flag=state.campaign.get(3,507);
			TS_ASSERT(!copy.examine(state,0,22,0,float(M_PI)));
			TS_ASSERT_EQUALS(state.inventory.slots[0].item,22U); TS_ASSERT_EQUALS(state.campaign.get(3,507),flag);
		}
	}
	void testExaminationReplacesSameSlotInFullBagAndPreservesProgress() {
		using namespace Reevengi::HD;
		Common::Array<byte> bytes=fixture(); byte *record=bytes.data()+0x200+0x11d0+34*144;
		WRITE_LE_UINT32(record+92,2); WRITE_LE_UINT32(record+96,6); WRITE_LE_UINT32(record+100,39); WRITE_LE_UINT32(record+104,29);
		ItemRules rules; Common::String error; TS_ASSERT(decodeItemRules(bytes,rules,error));
		TS_ASSERT_EQUALS(rules.get(34)->examineResult,39U); TS_ASSERT_EQUALS(rules.get(34)->examineMessage,29U);
		ProgressState state; state.inventory.capacity=2; state.inventory.add(34); state.inventory.add(35); state.campaign.set(3,105);
		TS_ASSERT(rules.examine(state,0,34,0,1.0f));
		TS_ASSERT_EQUALS(state.inventory.slots[0].item,39U); TS_ASSERT_EQUALS(state.inventory.slots[1].item,35U);
		TS_ASSERT_EQUALS(state.inventory.count(34),0U); TS_ASSERT(state.campaign.get(3,105));
		Common::Array<byte> save; TS_ASSERT(encodeProgress(state,save,error)); ProgressState loaded;
		TS_ASSERT(decodeProgress(save,loaded,error)); TS_ASSERT_EQUALS(loaded.inventory.count(39),1U); TS_ASSERT(loaded.campaign.get(3,105));
		TS_ASSERT(!rules.examine(state,0,34,0,0)); TS_ASSERT_EQUALS(state.inventory.count(39),1U);
	}
	void testExaminationRejectsWrongOrientationStaleSlotAndSpecialHandlers() {
		using namespace Reevengi::HD;
		ItemRules rules; Common::String error; TS_ASSERT(decodeItemRules(fixture(),rules,error));
		ItemDefinition &d=rules.items[34]; d.examineType=2; d.examineDirection=1; d.examineResult=39; d.examineMessage=29;
		ProgressState state; state.inventory.add(34);
		TS_ASSERT(!rules.examine(state,0,34,0,0)); TS_ASSERT(!rules.examine(state,1,34,0,float(M_PI)));
		TS_ASSERT(!rules.examine(state,0,35,0,float(M_PI))); TS_ASSERT_EQUALS(state.inventory.count(34),1U);
		TS_ASSERT(!rules.canExamine(34,0,1001));
		state.inventory.slots[0].quantity=2; TS_ASSERT(!rules.examine(state,0,34,0,float(M_PI))); TS_ASSERT_EQUALS(state.inventory.count(34),2U);
		state.inventory.slots[0].quantity=1; d.examineResult=0; TS_ASSERT(!rules.examine(state,0,34,0,float(M_PI)));
		d.examineResult=39; d.examineType=8; TS_ASSERT(!rules.examine(state,0,34,0,float(M_PI))); TS_ASSERT_EQUALS(state.inventory.count(34),1U);
		d.examineType=2; TS_ASSERT(rules.examine(state,0,34,0,float(M_PI)));
	}
	void testIdentificationUsesExaminedBankWithoutChangingSlotMetadata() {
		using namespace Reevengi::HD;
		ItemRules rules; Common::String error; TS_ASSERT(decodeItemRules(fixture(),rules,error));
		rules.items[45].name=10; rules.items[45].examineType=1; rules.items[45].examineDirection=1;
		ProgressState state; state.inventory.addKey(45,3);
		TS_ASSERT(!rules.examine(state,0,45,0,0)); TS_ASSERT(!state.campaign.get(6,45));
		TS_ASSERT(rules.examine(state,0,45,0,float(M_PI))); TS_ASSERT(state.campaign.get(6,45)); TS_ASSERT_EQUALS(state.inventory.slots[0].uses,3);
		Common::Array<byte> save; TS_ASSERT(encodeProgress(state,save,error)); ProgressState loaded;
		TS_ASSERT(decodeProgress(save,loaded,error)); TS_ASSERT(loaded.campaign.get(6,45)); TS_ASSERT_EQUALS(loaded.inventory.slots[0].uses,3);
	}
	void testDoorCodesMaskCharacterBitAndUsePersistentUnlockBank() {
		using namespace Reevengi::HD;
		ItemRules rules; Common::String error; TS_ASSERT(decodeItemRules(fixture(),rules,error));
		TS_ASSERT_EQUALS(rules.doorKeys.size(),23U); TS_ASSERT_EQUALS(rules.doorKeys[3].item,45U);
		ProgressState state; state.startChris();
		TS_ASSERT_EQUALS(rules.door(0,0,state).action,kDoorOpen); TS_ASSERT_EQUALS(rules.door(128,0,state).action,kDoorOpen);
		TS_ASSERT_EQUALS(rules.door(134,19,state).action,kDoorLocked); TS_ASSERT_EQUALS(rules.door(134,19,state).message,6U);
		TS_ASSERT_EQUALS(rules.door(129,4,state).message,1U); TS_ASSERT_EQUALS(rules.door(127,4,state).action,kDoorLocked);
		uint discard = 99; TS_ASSERT(rules.unlockDoor(21,12,state,discard)); TS_ASSERT_EQUALS(discard,0U);
		TS_ASSERT(state.campaign.get(4,12)); TS_ASSERT_EQUALS(rules.door(22,12,state).action,kDoorOpen);
		TS_ASSERT_EQUALS(rules.door(22,13,state).action,kDoorLocked);
		TS_ASSERT_EQUALS(rules.door(3,256,state).action,kDoorLocked);
	}
	void testPermanentKeyTracksUsesAndDoesNotDiscardWithoutAChoice() {
		using namespace Reevengi::HD;
		ItemRules rules; Common::String error; TS_ASSERT(decodeItemRules(fixture(),rules,error));
		ProgressState state; state.startChris(); TS_ASSERT(state.inventory.addKey(45,2));
		TS_ASSERT_EQUALS(rules.door(3,2,state).message,35U); // Generic unexamined Mansion Key text.
		state.campaign.set(6,45); TS_ASSERT_EQUALS(rules.door(3,2,state).message,23U);
		uint discard = 0; TS_ASSERT(rules.unlockDoor(3,2,state,discard));
		TS_ASSERT_EQUALS(state.inventory.slots[1].uses,1); TS_ASSERT_EQUALS(discard,0U);
		TS_ASSERT(!rules.unlockDoor(3,2,state,discard)); TS_ASSERT_EQUALS(state.inventory.slots[1].uses,1);
		TS_ASSERT(rules.unlockDoor(3,1,state,discard)); TS_ASSERT_EQUALS(discard,45U);
		TS_ASSERT_EQUALS(state.inventory.count(45),1U); TS_ASSERT_EQUALS(state.inventory.slots[1].uses,0);
		TS_ASSERT(state.inventory.valid()); TS_ASSERT(state.inventory.remove(1)); TS_ASSERT(state.inventory.valid());
		TS_ASSERT_EQUALS(rules.door(3,2,state).action,kDoorOpen); TS_ASSERT_EQUALS(rules.door(3,3,state).action,kDoorLocked);
	}
	void testOldKeysConsumeOneAndStoryReleaseDoesNotInventAnItem() {
		using namespace Reevengi::HD;
		ItemRules rules; Common::String error; TS_ASSERT(decodeItemRules(fixture(),rules,error));
		ProgressState state; state.startChris(); TS_ASSERT(state.inventory.add(44,2,999));
		TS_ASSERT_EQUALS(rules.door(129,4,state).action,kDoorConfirmSmallKey);
		uint discard = 0; TS_ASSERT(rules.unlockDoor(129,4,state,discard)); TS_ASSERT_EQUALS(state.inventory.count(44),1U);
		TS_ASSERT(rules.unlockDoor(2,5,state,discard)); TS_ASSERT_EQUALS(state.inventory.count(44),0U); TS_ASSERT_EQUALS(discard,0U);
		TS_ASSERT_EQUALS(rules.door(129,4,state).action,kDoorOpen); TS_ASSERT_EQUALS(rules.door(129,6,state).action,kDoorLocked);
		TS_ASSERT_EQUALS(rules.door(19,7,state).action,kDoorLocked); state.campaign.set(1,0xda);
		TS_ASSERT(rules.unlockDoor(19,7,state,discard)); TS_ASSERT(state.campaign.get(4,7)); TS_ASSERT_EQUALS(discard,0U);
	}
	void testOriginalLayoutMetadataAndDirectionalRecipes() {
		using namespace Reevengi::HD;
		ItemRules rules; Common::String error;
		TS_ASSERT(decodeItemRules(fixture(),rules,error)); TS_ASSERT(error.empty()); TS_ASSERT_EQUALS(rules.items.size(),133U);
		TS_ASSERT(!rules.get(0)); TS_ASSERT(!rules.get(999)); TS_ASSERT(!rules.get(22));
		TS_ASSERT_EQUALS(rules.get(34)->name,10U); TS_ASSERT_EQUALS(rules.get(35)->description,21U);
		TS_ASSERT_EQUALS(rules.get(34)->recipes[0].result,39U);
	}
	void testCombinesAtomicallyInFullBagInBothDirections() {
		using namespace Reevengi::HD;
		ItemRules rules; Common::String error; TS_ASSERT(decodeItemRules(fixture(),rules,error));
		for (uint reverse = 0; reverse < 2; ++reverse) {
			Inventory bag; bag.capacity = 2; TS_ASSERT(bag.add(34)); TS_ASSERT(bag.add(35));
			TS_ASSERT(rules.combine(bag,reverse,1-reverse)); TS_ASSERT(bag.valid());
			TS_ASSERT_EQUALS(bag.slots[reverse].item,0U); TS_ASSERT_EQUALS(bag.slots[1-reverse].item,39U);
			TS_ASSERT_EQUALS(bag.count(34),0U); TS_ASSERT_EQUALS(bag.count(35),0U); TS_ASSERT_EQUALS(bag.count(39),1U);
			TS_ASSERT(!rules.combine(bag,0,1));
		}
	}
	void testRefusalsDoNotConsumeOrDuplicateAnything() {
		using namespace Reevengi::HD;
		for (uint mode = 0; mode < 8; ++mode) {
			ItemRules rules; Common::String error; TS_ASSERT(decodeItemRules(fixture(),rules,error));
			Inventory bag; bag.add(34); bag.add(35);
			if (mode == 0) rules.items[34].recipes.clear();
			if (mode == 1) rules.items[34].recipes[0].flags = 4;
			if (mode == 2) rules.items[34].recipes[0].limit = 255;
			if (mode == 3) rules.items[34].flags |= 0x20;
			if (mode == 4) rules.items[35].examineType = 9;
			if (mode == 5) bag.slots[0].quantity = 2;
			if (mode == 6) rules.items[39].name = 0;
			if (mode == 7) bag.slots[0].item = 22;
			const Inventory before = bag;
			TS_ASSERT(!rules.combine(bag,0,1));
			TS_ASSERT_EQUALS(bag.slots[0].item,before.slots[0].item); TS_ASSERT_EQUALS(bag.slots[0].quantity,before.slots[0].quantity);
			TS_ASSERT_EQUALS(bag.slots[1].item,before.slots[1].item); TS_ASSERT_EQUALS(bag.slots[1].quantity,before.slots[1].quantity);
			TS_ASSERT(!rules.combine(bag,0,0)); TS_ASSERT(!rules.combine(bag,0,99));
		}
	}
	void testMalformedPortableExecutableAndTablesRejectPartialState() {
		using namespace Reevengi::HD;
		for (uint mode = 0; mode < 18; ++mode) {
			Common::Array<byte> d = fixture(); const uint record = 0x200+0x11d0+34*144;
			if (mode == 0) WRITE_LE_UINT32(d.data()+60,0xffffffff);
			if (mode == 1) d[0] = 0;
			if (mode == 2) WRITE_LE_UINT16(d.data()+0x86,27);
			if (mode == 3) WRITE_LE_UINT16(d.data()+0x98,0x20b);
			if (mode == 4) WRITE_LE_UINT32(d.data()+0xb4,0xffffffff);
			if (mode == 5) WRITE_LE_UINT32(d.data()+0x10c,0xfffffff0);
			if (mode == 6) WRITE_LE_UINT32(d.data()+0x108,0xffffff00);
			if (mode == 7) WRITE_LE_UINT32(d.data()+record+84,33);
			if (mode == 8) WRITE_LE_UINT32(d.data()+record+88,0xffffffff);
			if (mode == 9) WRITE_LE_UINT32(d.data()+record,4096);
			if (mode == 10) WRITE_LE_UINT32(d.data()+0xa04,133);
			if (mode == 11) WRITE_LE_UINT32(d.data()+0xa0c,0x10000);
			if (mode == 12) WRITE_LE_UINT32(d.data()+0x6200+0xff20+3*4,133);
			if (mode == 13) WRITE_LE_UINT32(d.data()+0x6200+0x3390+3*4,4096);
			if (mode == 14) WRITE_LE_UINT32(d.data()+0x130,0x3300);
			if (mode >= 15) WRITE_LE_UINT32(d.data()+record+92,2);
			if (mode == 15) WRITE_LE_UINT32(d.data()+record+96,7);
			if (mode == 16) WRITE_LE_UINT32(d.data()+record+100,133);
			if (mode == 17) WRITE_LE_UINT32(d.data()+record+104,4096);
			ItemRules rules; rules.items.resize(1); Common::String error;
			TS_ASSERT(!decodeItemRules(d,rules,error)); TS_ASSERT(rules.items.empty()); TS_ASSERT(!error.empty());
		}
	}
};
