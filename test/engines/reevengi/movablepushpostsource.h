/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "common/array.h"
#include "common/str.h"
#include "engines/reevengi/hd/movablepushpostsource.h"
class HDMovablePushPostSourceTestSuite:public CxxTest::TestSuite {
 struct Post:Reevengi::HD::MovablePushPostHost {
  Common::String trace;uint matrix=0,segment=0;bool qa=false,qb=false,qc=true,translated=false;
  float distances[3]={50,50,50};Math::Vector3d starts[3],ends[3];
  void playerMatrix(float (&m)[16]){trace+='M';for(uint i=0;i<16;++i)m[i]=0;m[0]=m[5]=m[10]=m[15]=1;if(translated)m[12]=10.f*matrix;++matrix;}
  void probeActorSegment4719d0(const Math::Vector3d &s,const Math::Vector3d &e,uint32 arg,Math::Vector3d &out){trace+='S';starts[segment]=s;ends[segment]=e;out=s+Math::Vector3d(0,0,distances[segment++]);TS_ASSERT_EQUALS(arg,1U);}
  bool query471c20(const Reevengi::HD::MovablePushActor&){trace+='A';return qa;}
  bool query471b10(const Reevengi::HD::MovablePushActor&){trace+='B';return qb;}
  bool actorContacts68ccc0(uint32){trace+='C';return qc;}
  bool lateralFacing68dfa0(uint32){return true;}
  void requestPlayerYaw(float){}
  void enterPlayerPush(uint32,uint32,uint32){}
  void releasePlayer6a4960(){trace+='R';}
 };
 struct Candidate {
  uint first=5,second=5;int hp=100;uint floor=8;bool hit=true,scene0=false,scene1=false;
 };
 struct Contacts:Reevengi::HD::MovableActorContactHost {
  Common::Array<Candidate> candidates;Common::String trace;uint index=0,flag=0,floor=0,ray=0,yaws=0;
  void beginFilter(){trace+='F';}
  float actorYaw(){trace+='Y';++yaws;return 0;}
  void originalSinCos(float,float &s,float &c){trace+='T';s=0;c=1;}
  void beginCategory4(){trace+='I';}
  bool currentCandidate(Reevengi::HD::MovableContactCandidate &out){trace+='U';if(index>=candidates.size())return false;out.actor=(void*)(uintptr_t(index)+1);out.health=candidates[index].hp;out.position=Math::Vector3d(1000,400,1000);out.halfZ=20;return true;}
  uint32 candidateQueryFlags(void*){trace+='Q';return flag++ ? candidates[index].second:candidates[index].first;}
  uint32 floor499740(const Math::Vector3d&){trace+='D';return floor++ ? 8:candidates[index].floor;}
  void nextCategory4(){trace+='N';++index;flag=floor=ray=0;}
  bool bodySegment4712e0(const Math::Vector3d&,const Math::Vector3d&,uint32 arg){trace+='B';TS_ASSERT_EQUALS(arg,3U);return candidates[index].hit;}
  bool sceneSegment4d4e60(const Math::Vector3d&,const Math::Vector3d&){trace+='S';return ray++ ? candidates[index].scene1:candidates[index].scene0;}
  void endFilter46a520(){trace+='X';}
 };
 struct Probe:Reevengi::HD::MovableProbeActorHost {
  struct Hit{uint flags=1;bool hit=true;Math::Vector3d point;};
  Common::Array<Hit> hits;uint index=0;Common::String trace;
  void beginCategories5And6(){trace+='I';}
  bool currentProbeActor(void *&actor){trace+='U';if(index>=hits.size())return false;actor=(void*)(uintptr_t(index)+1);return true;}
  uint32 probeActorQueryFlags(void*){trace+='Q';return hits[index].flags;}
  bool intersect470230(void*,const Math::Vector3d&,const Math::Vector3d&,uint32 arg,Math::Vector3d &out){trace+='T';TS_ASSERT_EQUALS(arg,1U);out=hits[index].point;return hits[index].hit;}
  void nextProbeActor(){trace+='N';++index;}
 };
 void setup(Reevengi::HD::MovablePushActor &a,Reevengi::HD::MovablePushFrame &f){
  a.position=Math::Vector3d(1000,400,1000);a.units=1;a.dwell=17;a.controller=2;a.direction=3;f.player.action=7;f.phase=3;f.motion.frame=13;f.motion.frames=40;f.motion.stage=2;f.motion.room=12;
 }
public:
 void testThreeExactRootProbesFetchSixIndependentMatricesAndKeepBoundaryContact(){
  using namespace Reevengi::HD;MovablePushActor a;MovablePushFrame f;setup(a,f);Post h;h.translated=true;
  TS_ASSERT(originalMovablePushFrame(a,f,h));TS_ASSERT_EQUALS(h.trace,"MMSMMSMMSABC");TS_ASSERT_EQUALS(h.matrix,6U);TS_ASSERT_EQUALS(h.segment,3U);
  TS_ASSERT_EQUALS(h.starts[0],Math::Vector3d(40,30,0));TS_ASSERT_EQUALS(h.ends[0],Math::Vector3d(30,30,100));
  TS_ASSERT_EQUALS(h.starts[1],Math::Vector3d(0,30,0));TS_ASSERT_EQUALS(h.ends[1],Math::Vector3d(-10,30,100));
  TS_ASSERT_EQUALS(h.starts[2],Math::Vector3d(50,30,0));TS_ASSERT_EQUALS(h.ends[2],Math::Vector3d(40,30,100));
  TS_ASSERT_EQUALS(a.controller,2U);TS_ASSERT_EQUALS(a.direction,3U);TS_ASSERT_EQUALS(a.dwell,17);TS_ASSERT_DELTA(a.position.x(),1004.6986694335938f,.00001f);
 }
 void testClosestOfAllThreeProbesAndPostmovementShortCircuitOrder(){
  using namespace Reevengi::HD;
  for(uint closest=0;closest<3;++closest){MovablePushActor a;MovablePushFrame f;setup(a,f);Post h;for(float &d:h.distances)d=50.001f;h.distances[closest]=50;
   TS_ASSERT(originalMovablePushFrame(a,f,h));TS_ASSERT_EQUALS(h.trace,"MMSMMSMMSABC");TS_ASSERT_EQUALS(a.controller,2U);
  }
  for(uint refusal=0;refusal<4;++refusal){MovablePushActor a;MovablePushFrame f;setup(a,f);Post h;
   if(!refusal)for(float &d:h.distances)d=50.001f;
   if(refusal==1)h.qa=true;if(refusal==2)h.qb=true;if(refusal==3)h.qc=false;
   TS_ASSERT(originalMovablePushFrame(a,f,h));const char *suffix[]={"R","AR","ABR","ABCR"};TS_ASSERT_EQUALS(h.trace,Common::String("MMSMMSMMS")+suffix[refusal]);
   TS_ASSERT_EQUALS(a.direction,0U);TS_ASSERT_EQUALS(a.controller,1U);TS_ASSERT_EQUALS(a.dwell,17);
  }
 }
 void testAbsencePhaseAndExternalMovementHaveDifferentSourceExitSemantics(){
  using namespace Reevengi::HD;MovablePushActor a;MovablePushFrame f;setup(a,f);Post h;f.player.present=false;
  TS_ASSERT(originalMovablePushFrame(a,f,h));TS_ASSERT(h.trace.empty());TS_ASSERT_EQUALS(a.controller,2U);TS_ASSERT_EQUALS(a.dwell,17);
  f.player.present=true;a.flags=0x100;TS_ASSERT(originalMovablePushFrame(a,f,h));TS_ASSERT_EQUALS(h.trace,"R");TS_ASSERT_EQUALS(a.controller,1U);TS_ASSERT_EQUALS(a.direction,3U);TS_ASSERT_EQUALS(a.dwell,0);
  setup(a,f);a.flags=0;f.player.action=1;h=Post();TS_ASSERT(originalMovablePushFrame(a,f,h));TS_ASSERT(h.trace.empty());TS_ASSERT_EQUALS(a.direction,0U);TS_ASSERT_EQUALS(a.controller,1U);TS_ASSERT_EQUALS(a.dwell,17);
  setup(a,f);f.phase=1;h=Post();TS_ASSERT(originalMovablePushFrame(a,f,h));TS_ASSERT(h.trace.empty());TS_ASSERT_EQUALS(a.controller,2U);
  setup(a,f);f.secondPlayerPresent=false;h=Post();TS_ASSERT(originalMovablePushFrame(a,f,h));TS_ASSERT_EQUALS(h.trace,"MMSMMSMMSABC");TS_ASSERT_EQUALS(a.position,Math::Vector3d(1000,400,1000));
 }
 void testNoEligibleActorMakesNoSceneRayAndAlwaysClosesQueryContext(){
  using namespace Reevengi::HD;MovablePushActor a;a.position=Math::Vector3d(1000,400,1000);Contacts h;
  TS_ASSERT(originalMovableActorContacts(a,originalR20cStatueBox(),4,h));TS_ASSERT_EQUALS(h.trace,"FYYTIUX");TS_ASSERT_EQUALS(h.yaws,2U);
  Candidate c;c.first=0;h=Contacts();h.candidates.push_back(c);TS_ASSERT(originalMovableActorContacts(a,originalR20cStatueBox(),4,h));TS_ASSERT_EQUALS(h.trace,"FYYTIUQNUX");
  c=Candidate();c.hp=0;h=Contacts();h.candidates.push_back(c);TS_ASSERT(originalMovableActorContacts(a,originalR20cStatueBox(),4,h));TS_ASSERT_EQUALS(h.trace,"FYYTIUQNUX");
  c=Candidate();c.floor=7;h=Contacts();h.candidates.push_back(c);TS_ASSERT(originalMovableActorContacts(a,originalR20cStatueBox(),4,h));TS_ASSERT_EQUALS(h.trace,"FYYTIUQDDNUX");
 }
 void testActorEligibilityBodyAndSceneQueriesPreserveTraversalAndShortCircuit(){
  using namespace Reevengi::HD;MovablePushActor a;a.position=Math::Vector3d(1000,400,1000);
  for(uint mode=0;mode<4;++mode){Contacts h;Candidate c;if(!mode)c.second=0;if(mode==1)c.hit=false;if(mode==2)c.scene0=true;if(mode==3)c.scene1=true;h.candidates.push_back(c);
   TS_ASSERT_EQUALS(originalMovableActorContacts(a,originalR20cStatueBox(),4,h),mode<2);
   const char *tail[]={"NUX","BNUX","BSX","BSSX"};TS_ASSERT_EQUALS(h.trace,Common::String("FYYTIUQDDQ")+tail[mode]);
  }
  Contacts h;Candidate disabled;disabled.first=0;h.candidates.push_back(disabled);Candidate blocked;blocked.scene1=true;h.candidates.push_back(blocked);
  TS_ASSERT(!originalMovableActorContacts(a,originalR20cStatueBox(),4,h));TS_ASSERT_EQUALS(h.trace,"FYYTIUQNUQDDQBSSX");
 }
 void testProbeActorSelectionPreservesSourceSquaredAgainOrderEffect(){
  using namespace Reevengi::HD;
  // Original4719D0 snapshots: a later60-unit hit replaces an earlier40-unit
  // hit because the stored1600 is squaredagain, rather than kept as a min.
  for(uint reverse=0;reverse<2;++reverse){Probe h;Probe::Hit first,second;
   first.point=Math::Vector3d(reverse ? 60:40,0,0);second.point=Math::Vector3d(reverse ? 40:60,0,0);h.hits.push_back(first);h.hits.push_back(second);Math::Vector3d out;
   TS_ASSERT(originalMovableProbeActorSegment(Math::Vector3d(),Math::Vector3d(100,0,0),1,out,h));
   TS_ASSERT_EQUALS(out.x(),reverse ? 40:60);TS_ASSERT_EQUALS(h.trace,"IUQTNUQTNU");
  }
 }
 void testProbeStrictBoundaryDisabledActorsMissAndFallbackRetainOriginalEndpoint(){
  using namespace Reevengi::HD;Probe h;Probe::Hit first,second;first.point=Math::Vector3d(.5f,0,0);second.point=Math::Vector3d(.25f,0,0);h.hits.push_back(first);h.hits.push_back(second);Math::Vector3d out;
  TS_ASSERT(originalMovableProbeActorSegment(Math::Vector3d(),Math::Vector3d(100,0,0),1,out,h));TS_ASSERT_EQUALS(out.x(),.5f); // .25² ==(.5²)², strictcomparison rejectssecond.
  h=Probe();first.flags=0;second.hit=false;h.hits.push_back(first);h.hits.push_back(second);
  TS_ASSERT(!originalMovableProbeActorSegment(Math::Vector3d(),Math::Vector3d(100,0,0),1,out,h));TS_ASSERT_EQUALS(out,Math::Vector3d(100,0,0));TS_ASSERT_EQUALS(h.trace,"IUQNUQTNU");
 }
};
