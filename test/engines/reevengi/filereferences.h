/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/filereferences.h"
class HDFileReferencesTestSuite:public CxxTest::TestSuite {
 Reevengi::HD::GameMessage message(uint id,const char *label,const char *text){Reevengi::HD::GameMessage m;m.id=id;m.label=label;m.text=text;return m;}
public:
 void testManualRealSurvivalConditionUsesGameModeAndRequiresOwner(){using namespace Reevengi::HD;
  Common::Array<GameMessage> m;m.push_back(message(0,"manual","<FC 7 1 normal survival>"));m.push_back(message(1,"normal","Normal"));m.push_back(message(2,"survival","Real Survival"));
  CampaignFlags flags;Common::String text="retained",error;
  TS_ASSERT(!resolveFileReferences(m,"manual",flags,text,error));TS_ASSERT_EQUALS(text,"retained");
  TS_ASSERT(resolveFileReferences(m,"manual",flags,text,error,0));TS_ASSERT_EQUALS(text,"Normal");
  TS_ASSERT(resolveFileReferences(m,"manual",flags,text,error,4));TS_ASSERT_EQUALS(text,"Real Survival");
 }
 void testFileLayoutPreservesControllerMeaningAndRejectsUnknownTags(){using namespace Reevengi::HD;Common::String text,error;
  TS_ASSERT(formatFileText("<CNTR>Manual<PAGE>Press <SIZE 32><ICN2 STATUS></SIZE>.<INDT 1>Mix.",text,error));
  Common::Array<Common::String> pages;TS_ASSERT(messagePages(text,pages));TS_ASSERT_EQUALS(pages.size(),2U);TS_ASSERT_EQUALS(pages[1],"Press [Inventory].  Mix.");
  for(const char *bad:{"<SIZE 32>Unclosed","</SIZE>Unopened","<SIZE 31>Wrong","<ICN2 unknown>","<INDT 2>","<SIZE 32><SIZE 32>Nested</SIZE></SIZE>"}){
   text="retained";TS_ASSERT(!formatFileText(bad,text,error));TS_ASSERT_EQUALS(text,"retained");
  }
 }
 void testNestedOriginalAliasesSelectFullOrTornLetterWithoutChangingFlags(){using namespace Reevengi::HD;Common::Array<GameMessage> messages;
  messages.push_back(message(8,"mes8","<GM mes28>"));messages.push_back(message(28,"mes28","<CNTR>Researcher's Will<PAGE><FC 0x05 490 full torn>"));
  messages.push_back(message(37,"full","Full first<PAGE>Full second"));messages.push_back(message(52,"torn","Torn intro<PAGE><GM tail>"));messages.push_back(message(38,"tail","Legible tail"));
  ProgressState p;p.startChris();Common::String text,error;TS_ASSERT(resolveFileReferences(messages,"mes8",p.campaign,text,error));TS_ASSERT_EQUALS(text,"<CNTR>Researcher's Will<PAGE>Full first<PAGE>Full second");
  TS_ASSERT(!p.campaign.get(3,490));p.campaign.set(3,490);TS_ASSERT(resolveFileReferences(messages,"mes8",p.campaign,text,error));TS_ASSERT_EQUALS(text,"<CNTR>Researcher's Will<PAGE>Torn intro<PAGE>Legible tail");TS_ASSERT(p.campaign.get(3,490));
 }
 void testMissingCyclicMalformedAndUnknownConditionRefuseTransactionally(){using namespace Reevengi::HD;CampaignFlags flags;Common::String out="retained",error;Common::Array<GameMessage> m;
  m.push_back(message(0,"self","<GM self>"));m.push_back(message(1,"missing","<GM absent>"));m.push_back(message(2,"unknown","<FC 0x03 0 self self>"));m.push_back(message(3,"overflow","<FC 5 42949672960 self self>"));m.push_back(message(4,"extra","<GM self extra>"));m.push_back(message(5,"unterminated","<GM self"));
  for(const char *label:{"self","missing","unknown","overflow","extra","unterminated"}){TS_ASSERT(!resolveFileReferences(m,label,flags,out,error));TS_ASSERT_EQUALS(out,"retained");}
 }
 void testRepeatedNonRecursiveReferencesAndUnrelatedMarkupArePreserved(){using namespace Reevengi::HD;CampaignFlags flags;Common::String out,error;Common::Array<GameMessage> m;
  m.push_back(message(0,"root","<GM leaf><PAGE><GM leaf>"));m.push_back(message(1,"leaf","<CNTR>Readable<OC>"));TS_ASSERT(resolveFileReferences(m,"root",flags,out,error));TS_ASSERT_EQUALS(out,"<CNTR>Readable<OC><PAGE><CNTR>Readable<OC>");
 }
 void testOriginalCharacterAndStoryBranchesDoNotGrantBarryOrFileFlags(){using namespace Reevengi::HD;
  for(uint bits=0;bits<32;++bits){ProgressState p;p.startChris();p.character=1;p.campaign.set(0,98,bits&1);p.campaign.set(0,99,bits&2);p.campaign.set(0,139,bits&4);p.campaign.set(1,9,bits&8);p.campaign.set(0,64,bits&16);
   const uint expected=!(bits&1) ? (bits&4 ? 208:0):(bits&2)&&!(bits&4)&&!(bits&8) ? 0:228;
   TS_ASSERT_EQUALS(specimenFileItem(p),expected);TS_ASSERT(!p.campaign.get(3,482));TS_ASSERT(!p.campaign.get(3,490));TS_ASSERT_EQUALS(p.campaign.get(0,64),bool(bits&16));
   p.character=0;TS_ASSERT_EQUALS(specimenFileItem(p),208U);p.campaign.set(3,482);TS_ASSERT_EQUALS(specimenFileItem(p),0U);p.campaign.set(3,482,false);p.campaign.set(3,490);TS_ASSERT_EQUALS(specimenFileItem(p),0U);
  }
 }
};
