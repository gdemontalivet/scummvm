/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/lisamslaudio.h"
#include <limits>
using namespace Reevengi::HD;
class LisaMslAudioTestSuite:public CxxTest::TestSuite {
 struct Output:LisaMslAudioBackend {
  bool ready=true;Common::Array<uint> kinds,cues;Common::Array<float> values;Common::Array<Math::Vector3d> positions;
  bool bound()const override{return ready;}
  void queueCue(uint cue,const Math::Vector3d&p)override{kinds.push_back(1);cues.push_back(cue);positions.push_back(p);}
  float roomScale(const Math::Vector3d &)override{kinds.push_back(2);return .8f;}
  void queueScale(uint cue,float v)override{kinds.push_back(3);cues.push_back(cue);values.push_back(v);}
  void queueReverbGain(uint cue,float v)override{kinds.push_back(4);cues.push_back(cue);values.push_back(v);}
 };
 void markers(MotionSignalState&s,MotionControllerState&c,uint16 a,uint16 b,uint16 d){s.markers[0]=c.markers[0]=a;s.markers[1]=c.markers[1]=b;s.markers[2]=c.markers[2]=d;}
public:
 void testOriginalDirectedRoomScaleGates(){Math::Vector3d camera;LisaMslAudioRoomHit a,b;float scale=77;
  TS_ASSERT(evaluateLisaMslRoomScale(camera,a,b,scale));TS_ASSERT_EQUALS(scale,1.f);
  a.hit=true;a.position=Math::Vector3d(50,0,0);TS_ASSERT(evaluateLisaMslRoomScale(camera,a,b,scale));TS_ASSERT_EQUALS(scale,.8f);
  b.hit=true;b.position=Math::Vector3d(0,350,0);TS_ASSERT(evaluateLisaMslRoomScale(camera,a,b,scale));TS_ASSERT_EQUALS(scale,.8f);
  b.position.y()=351;TS_ASSERT(evaluateLisaMslRoomScale(camera,a,b,scale));TS_ASSERT_EQUALS(scale,.5f);
  a.position=Math::Vector3d(10,0,0);TS_ASSERT(evaluateLisaMslRoomScale(camera,a,b,scale));TS_ASSERT_EQUALS(scale,1.f);
 }
 void testSourceOrderAndExactJointOffset(){MotionSignalState s;MotionControllerState c;markers(s,c,0x0101,0x2402,0x3c04);LisaMslAudioProfile p;p.globalOffset=Math::Vector3d(1,2,3);p.roomReverbGain=.125f;Output o;Common::String e;
  TS_ASSERT(dispatchLisaMslAudio(s,c,p,true,Math::Vector3d(10,20,30),o,e));TS_ASSERT_EQUALS(o.kinds.size(),12U);
  for(uint i=0;i<12;++i)TS_ASSERT_EQUALS(o.kinds[i],1+i%4);
  TS_ASSERT_EQUALS(o.cues[0],0U);TS_ASSERT_EQUALS(o.cues[3],35U);TS_ASSERT_EQUALS(o.cues[6],59U);
  for(auto q:o.positions){TS_ASSERT_EQUALS(q.x(),11.f);TS_ASSERT_EQUALS(q.y(),22.f);TS_ASSERT_EQUALS(q.z(),33.f);}
  TS_ASSERT_EQUALS(s.markers[0],1);TS_ASSERT_EQUALS(s.markers[1],2);TS_ASSERT_EQUALS(c.markers[2],4);
 }
 void testConsumesOnlyHighBytesAndKeepsCachedFlags(){MotionSignalState s;MotionControllerState c;markers(s,c,0x2301,0x0802,4);s.queued=3;s.refreshed[0]=9;s.window[1]=128;c.previousMarkers[0]=0xabcd;LisaMslAudioProfile p;Output o;Common::String e;
  TS_ASSERT(dispatchLisaMslAudio(s,c,p,true,Math::Vector3d(),o,e));TS_ASSERT_EQUALS(s.queued,3U);TS_ASSERT_EQUALS(s.refreshed[0],9U);TS_ASSERT_EQUALS(s.window[1],128U);TS_ASSERT_EQUALS(c.previousMarkers[0],0xabcd);
  const uint calls=o.kinds.size();TS_ASSERT(dispatchLisaMslAudio(s,c,p,false,Math::Vector3d(),o,e));TS_ASSERT_EQUALS(o.kinds.size(),calls);
 }
 void testManagerAndBankAbsenceStillDrainWithoutPoseBackend(){for(uint mode=0;mode<3;++mode){MotionSignalState s;MotionControllerState c;markers(s,c,0x2101,0,0x0204);LisaMslAudioProfile p;if(mode==0)p.managerPresent=false;if(mode==1)p.bankPresent=false;if(mode==2)p.activeFamily=255;Output o;o.ready=false;Common::String e;
  TS_ASSERT(dispatchLisaMslAudio(s,c,p,false,Math::Vector3d(),o,e));TS_ASSERT(o.kinds.empty());TS_ASSERT_EQUALS(s.markers[0],1);TS_ASSERT_EQUALS(c.markers[2],4);}}
 void testBit27BypassesOnlyOcclusionAndReverb(){MotionSignalState s;MotionControllerState c;markers(s,c,0x2400,0,0);LisaMslAudioProfile p;p.commonFlags=1U<<27;p.roomReverbGain=std::numeric_limits<float>::quiet_NaN();Output o;Common::String e;
  TS_ASSERT(dispatchLisaMslAudio(s,c,p,true,Math::Vector3d(),o,e));TS_ASSERT_EQUALS(o.kinds.size(),1U);TS_ASSERT_EQUALS(o.cues[0],35U);
 }
 void testMissingPoseOrBackendRefusesBeforeDraining(){for(uint mode=0;mode<2;++mode){MotionSignalState s;MotionControllerState c;markers(s,c,0x2307,0,0);LisaMslAudioProfile p;Output o;o.ready=mode==0;Common::String e;
  TS_ASSERT(!dispatchLisaMslAudio(s,c,p,mode!=0,Math::Vector3d(),o,e));TS_ASSERT_EQUALS(s.markers[0],0x2307);TS_ASSERT_EQUALS(c.markers[0],0x2307);TS_ASSERT(o.kinds.empty());}}
 void testStaleFifoAndChildIdentityRefused(){for(uint mode=0;mode<2;++mode){MotionSignalState s;MotionControllerState c;markers(s,c,0x2307,0,0);LisaMslAudioProfile p;if(mode==0)c.markers[1]=9;else p.actorFamily=9;Output o;Common::String e;
  TS_ASSERT(!dispatchLisaMslAudio(s,c,p,true,Math::Vector3d(),o,e));TS_ASSERT_EQUALS(s.markers[0],0x2307);TS_ASSERT(o.kinds.empty());}}
 void testNoDistanceCullOrArtificialCueClamp(){MotionSignalState s;MotionControllerState c;markers(s,c,0x4001,0xff02,0x0504);LisaMslAudioProfile p;p.commonFlags=1U<<27;Output o;Common::String e;
  TS_ASSERT(dispatchLisaMslAudio(s,c,p,true,Math::Vector3d(100000,100000,-100000),o,e));TS_ASSERT_EQUALS(o.cues.size(),3U);TS_ASSERT_EQUALS(o.cues[0],63U);TS_ASSERT_EQUALS(o.cues[1],254U);TS_ASSERT_EQUALS(o.cues[2],4U);
 }
};
