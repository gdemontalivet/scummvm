/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/poolr301.h"
#include <map>
#include <vector>
#include <algorithm>
#include <cmath>
using namespace Reevengi::HD;
class PoolR301TestSuite:public CxxTest::TestSuite {
public:
struct Host:PoolR301Host {
 std::vector<PoolR301Call> calls;std::map<uint32,bool> flags;std::map<uint32,bool>aev;std::map<uint32,uint32> globals;std::map<uint32,float> y;
 std::map<uint32,uint32> cameraMap;std::map<uint32,uint32> queries{{1,0},{2,4}};uint32 words=0,pause=0,stage=3,entry=0,used=0,cut=0;bool context=true,actorPresent=true,playerPresent=true,cameraReady=true,messageReady=true,ambientPlaying=false,allow=true,movieSupported=true;
 Host(){for(uint32 i=0;i<128;++i)cameraMap[i]=i;y[1]=513.6300048828125f;y[2]=500;}
 bool call(const PoolR301Call&r,PoolR301Reply&o)override{
  calls.push_back(r);if(!allow)return false;const uint32 id=uint32(reinterpret_cast<uintptr_t>(r.actor));
  switch(r.operation){
  case kPoolPauseWords:o.a=pause;break;
  case kPoolTaskContext:o.a=context;o.b=stage;o.c=entry;break;
  case kPoolCampaignRead:o.a=flags[(r.a<<16)|r.b];break;
  case kPoolCampaignSet:flags[(r.a<<16)|r.b]=true;break;
  case kPoolCampaignClear:flags[(r.a<<16)|r.b]=false;break;
  case kPoolGlobalRead:o.a=r.a==0x50f0?used:r.a==0xe4758?cut:globals[r.a];break;
  case kPoolGlobalBit:if(r.c)globals[r.a]|=1U<<r.b;else globals[r.a]&=~(1U<<r.b);break;
  case kPoolRandomWord:o.a=words++;break;
  case kPoolFactory:o.actor=actorPresent?reinterpret_cast<void*>(uintptr_t(1)):nullptr;if(o.actor)y[1]=r.p.y();break;
  case kPoolItem:o.actor=actorPresent?reinterpret_cast<void*>(uintptr_t(1)):nullptr;break;
  case kPoolPlayer:o.actor=playerPresent?reinterpret_cast<void*>(uintptr_t(2)):nullptr;break;
  case kPoolActorQueryRead:o.a=queries[id];break;
  case kPoolActorQueryWrite:if(r.b==1)queries[id]|=r.a;else queries[id]=r.a;break;
  case kPoolPositionRead:o.p=Math::Vector3d(556,y[id],-598);break;
  case kPoolPositionWrite:y[id]=r.p.y();break;
  case kPoolPlayerAlign:y[id]=r.p.y();break;
  case kPoolYawRead:o.x=0;break;
  case kPoolFloorProbe:o.a=1;o.x=r.p.y()-150;break;
  case kPoolAevEnabled:aev[r.a]=r.b;break;
  case kPoolCutSwap:std::swap(cameraMap[r.a],cameraMap[r.b]);break;
  case kPoolSelectCamera:cut=r.a;break;
  case kPoolCameraSettled:o.a=cameraReady;break;
  case kPoolMessageSettled:o.a=messageReady;break;
  case kPoolAmbientPlaying:o.a=ambientPlaying;break;
  case kPoolMovieRequest:if(!movieSupported)return false;globals[0x2c]|=4;break;
  default:break;
  }return true;
 }
 unsigned count(PoolR301Operation op)const{unsigned n=0;for(const auto&r:calls)n+=r.operation==op;return n;}
 bool flag(uint32 bank,uint32 bit)const{auto i=flags.find((bank<<16)|bit);return i!=flags.end()&&i->second;}
 bool has(PoolR301Operation op,uint32 a,uint32 b=0)const{for(const auto&r:calls)if(r.operation==op&&r.a==a&&r.b==b)return true;return false;}
};

 void testInitializerOrdering(){Host h;PoolR301Room r;TS_ASSERT(initializePoolR301Room(r,&h)&&r.initialized&&h.words==8&&h.count(kPoolAmbientSpawn)==6&&h.count(kPoolRoomVector)==4);std::vector<uint32>q;for(const auto&c:h.calls)if(c.operation==kPoolQueueTask)q.push_back(c.b);TS_ASSERT((q==std::vector<uint32>{111,106,100,112}));TS_ASSERT(!initializePoolR301Room(r,&h));}

 void testInitializerRefusal(){Host h;h.allow=false;PoolR301Room r;TS_ASSERT(!initializePoolR301Room(r,&h)&&r.refused&&!r.initialized);}

 void testEntryMonitor(){Host h;h.entry=0;PoolR301Task s;TS_ASSERT(start(100,s,h)&&step(s,h)&&s.removed&&h.count(kPoolFactory)==1&&h.has(kPoolDynamicCallback,1,104)&&h.has(kPoolCollisionNamed,0,2)&&!h.aev[0]&&!h.aev[3]);}

 void testRestoredPlatform(){Host h;h.flags[(1<<16)|361]=true;PoolR301Task s;TS_ASSERT(start(100,s,h)&&step(s,h)&&s.removed&&h.count(kPoolFactory)==0&&h.has(kPoolCollisionArea,12,0));}

 void testDrainedCameraSwap(){Host h;h.flags[(1<<16)|361]=true;h.flags[(1<<16)|44]=true;PoolR301Task s;TS_ASSERT(start(100,s,h)&&step(s,h)&&h.has(kPoolCutSwap,1,8)&&h.has(kPoolCutSwap,9,3)&&h.count(kPoolCollisionNamed)==0&&h.cameraMap[1]==8&&h.cameraMap[8]==1&&h.cameraMap[7]==10&&h.cameraMap[10]==7);}

 void testHelmetReturnFrom300(){Host h;h.entry=0;h.flags[(3<<16)|69]=true;PoolR301Task s;TS_ASSERT(start(100,s,h)&&step(s,h)&&h.count(kPoolEnemyPattern)==3&&h.has(kPoolCollisionArea,9,2)&&h.count(kPoolRegisterCallback)==0);}

 void testHelmetReturnFrom302(){Host h;h.entry=2;h.flags[(3<<16)|69]=true;h.flags[(1<<16)|361]=true;PoolR301Task s;TS_ASSERT(start(100,s,h)&&step(s,h)&&h.has(kPoolEnemyPreload,11)&&h.count(kPoolRegisterCallback)==3);}

 void testUpperPlatform(){Host h;h.entry=2;PoolR301Task s;TS_ASSERT(start(100,s,h)&&step(s,h)&&s.mode==kPoolPlatformUpper&&s.phase==1&&h.y[2]==400);for(unsigned n=0;n<100&&!s.removed;++n)TS_ASSERT(step(s,h));TS_ASSERT(s.removed&&h.has(kPoolRoomSound,0,0xf6)&&!(h.globals[0x30]&256)&&h.count(kPoolFloorProbe)==1&&h.count(kPoolDynamicCallback)==1);}

 void testLowerPlatformPause(){Host h;PoolR301Task s;TS_ASSERT(start(104,s,h)&&step(s,h)&&h.flag(1,361)&&s.wait==kPoolTimerWait&&s.remaining==5);h.pause=0x20;TS_ASSERT(step(s,h,50)&&s.remaining==5);h.pause=0;for(unsigned n=0;n<100&&!s.removed;++n)TS_ASSERT(step(s,h));TS_ASSERT(s.removed&&h.has(kPoolAdrEnabled,1,1)&&h.has(kPoolScenarioStart,1)&&h.has(kPoolRoomSound,0,0xf7)&&!(h.globals[0x30]&1));}

 void testMissingLowerBody(){Host h;h.actorPresent=false;PoolR301Task s;TS_ASSERT(start(104,s,h)&&step(s,h));TS_ASSERT(!step(s,h,5)&&s.refused&&h.count(kPoolScenarioStart)==0);}

 void testMovieModalAndInventoryWait(){Host h;PoolR301Task s;TS_ASSERT(start(106,s,h)&&step(s,h)&&s.mode==kPoolWatch106&&h.count(kPoolPlayerCrankRequest)==0);h.used=60;TS_ASSERT(step(s,h)&&s.mode==kPoolOperate107&&s.phase==1&&s.remaining==2&&h.has(kPoolPlayerCrankRequest,60,3));TS_ASSERT(step(s,h,2)&&s.phase==2&&s.remaining==198);h.cameraReady=false;TS_ASSERT(step(s,h,198)&&s.phase==10&&s.wait==kPoolCameraWait&&h.count(kPoolMovieRequest)==0);TS_ASSERT(step(s,h)&&s.phase==10);h.cameraReady=true;TS_ASSERT(step(s,h)&&s.phase==11&&h.count(kPoolMovieRequest)==1&&!h.flag(1,44));TS_ASSERT(step(s,h)&&!h.flag(1,44));h.globals[0x2c]&=~4U;TS_ASSERT(step(s,h)&&h.flag(1,44)&&s.mode==kPoolFinish&&s.phase==1&&h.aev[0]&&h.aev[3]&&h.has(kPoolCollisionRemove,0));
  h.messageReady=false;TS_ASSERT(step(s,h)&&s.phase==2&&s.remaining==5);TS_ASSERT(step(s,h,5)&&s.phase==3&&s.wait==kPoolMessageWait&&h.has(kPoolRoomMessage,1));TS_ASSERT(step(s,h)&&s.phase==3);h.messageReady=true;TS_ASSERT(step(s,h)&&s.phase==4&&h.count(kPoolInventoryReturn)==1);h.used=0;TS_ASSERT(step(s,h,1)&&s.removed&&h.has(kPoolQueueTask,15,106)&&!(h.globals[0x30]&(256|2|8)));
 }

 void testMissingMovieConservesWater(){Host h;h.used=60;h.movieSupported=false;PoolR301Task s;TS_ASSERT(start(107,s,h)&&step(s,h)&&step(s,h,2)&&step(s,h,198));TS_ASSERT(!step(s,h)&&s.refused&&!h.flag(1,44)&&h.count(kPoolCollisionRemove)==0);}

 void testRefillCollisionAndCameras(){Host h;std::swap(h.cameraMap[1],h.cameraMap[8]);std::swap(h.cameraMap[9],h.cameraMap[3]);std::swap(h.cameraMap[7],h.cameraMap[10]);h.flags[(1<<16)|44]=true;h.used=60;PoolR301Task s;TS_ASSERT(start(107,s,h)&&step(s,h)&&step(s,h,2)&&step(s,h,198)&&s.phase==20);TS_ASSERT(step(s,h,5)&&s.phase==21&&s.remaining==210&&h.has(kPoolRoomSound,1,0x14));TS_ASSERT(step(s,h,210)&&!h.flag(1,44)&&s.mode==kPoolFinish&&s.phase==1&&!h.aev[0]&&h.has(kPoolCutSwap,8,1)&&h.count(kPoolMovieRequest)==0&&h.has(kPoolSoundWord,0x5c860,1)&&h.cameraMap[1]==1&&h.cameraMap[8]==8&&h.cameraMap[7]==7&&h.cameraMap[10]==10);}

 void testSoundCadence(){Host h;PoolR301Task s;TS_ASSERT(start(110,s,h)&&step(s,h)&&s.remaining==16);TS_ASSERT(step(s,h,17)&&s.remaining==56&&h.count(kPoolRoomSound)==1);for(unsigned i=0;i<10&&!s.removed;++i)TS_ASSERT(step(s,h,56));TS_ASSERT(s.removed&&h.count(kPoolRoomSound)==3);}

 void testStreamGain(){Host h;PoolR301Task s;TS_ASSERT(start(111,s,h)&&step(s,h)&&s.phase==0&&h.has(kPoolAmbientVolume,0x69,0));h.ambientPlaying=true;const auto before=h.count(kPoolAmbientVolume);TS_ASSERT(step(s,h)&&s.phase==1&&h.count(kPoolAmbientVolume)==before);h.flags[(1<<16)|44]=true;h.globals[0x2c]=128;static const uint32 gain[]={30,70,110,90,70,50,40,80,60,90,40};for(uint32 i=0;i<11;++i){h.cut=i;TS_ASSERT(step(s,h)&&h.has(kPoolAmbientVolume,0x69,gain[i]));}h.cut=11;TS_ASSERT(step(s,h)&&h.calls[h.calls.size()-1].b==0);}

 void testNullPlayer(){Host h;h.playerPresent=false;PoolR301Task s;TS_ASSERT(start(108,s,h)&&step(s,h)&&h.count(kPoolPlayerCrankRequest)==0&&!s.removed);}

 void testBadEventAndDelta(){Host h;PoolR301Task s;TS_ASSERT(!start(105,s,h));TS_ASSERT(start(109,s,h));TS_ASSERT(!step(s,h,-1)&&s.refused);}

 void testCurve(){PoolR301Curve c;beginPoolR301Curve(c,500,true);TS_ASSERT(c.values[0]==0&&c.values[1]>0&&c.values[85]==c.values[84]);const float first=samplePoolR301Curve(c,.5f);TS_ASSERT(first>500&&!c.complete);samplePoolR301Curve(c,84.5f);TS_ASSERT(c.complete&&c.clock==85);beginPoolR301Curve(c,500,false);TS_ASSERT(c.values[1]==0&&c.values[85]<-100);}
 void testR302ReturnClearsOnlyLiftFlagAndUsesOriginalPositiveLowerCurve(){
  Host h;h.y[1]=65;h.y[2]=70;h.flags[(1<<16)|361]=true;h.flags[(1<<16)|44]=true;PoolR301Task s;
  TS_ASSERT(initializePoolR302LiftTask(106,s,&h));TS_ASSERT(step(s,h));
  TS_ASSERT(!h.flag(1,361)&&h.flag(1,44));TS_ASSERT_EQUALS(s.arg160,2U);TS_ASSERT_EQUALS(s.arg164,2U);TS_ASSERT_EQUALS(s.arg168,1U);
  for(uint n=0;n<100&&!s.removed;++n)TS_ASSERT(step(s,h));
  TS_ASSERT(s.removed&&h.y[1]>165&&h.y[2]>170);TS_ASSERT(h.has(kPoolScenarioStart,2)&&h.has(kPoolAdrEnabled,2,1));
 }
 void testR302ArrivalUsesNegativeUpperCurveAndActualFloorProbe(){
  Host h;h.y[1]=65;h.y[2]=70;h.flags[(1<<16)|361]=true;PoolR301Task s;
  TS_ASSERT(initializePoolR302LiftTask(108,s,&h));TS_ASSERT(step(s,h));TS_ASSERT_EQUALS(h.y[1],165.f);TS_ASSERT_EQUALS(h.y[2],170.f);
  for(uint n=0;n<100&&!s.removed;++n)TS_ASSERT(step(s,h));
  TS_ASSERT(s.removed&&h.y[1]<65&&h.flag(1,361));TS_ASSERT_EQUALS(h.count(kPoolFloorProbe),1U);TS_ASSERT_EQUALS(h.count(kPoolScenarioStart),0U);TS_ASSERT(h.has(kPoolRoomSound,0,0xf6));
 }
 void testR301SharedArrivalReturnsToCallerWithoutRemovingRoomMonitor(){
  Host h;PoolR301Task s;TS_ASSERT(initializePoolR301ArrivalLift(s,&h));
  for(uint n=0;n<100&&!s.removed;++n)TS_ASSERT(step(s,h));
  TS_ASSERT(s.removed&&s.mode==kPoolLiftReturned);TS_ASSERT_EQUALS(h.count(kPoolRemoveEvent),0U);TS_ASSERT_EQUALS(h.count(kPoolScenarioStart),0U);TS_ASSERT_EQUALS(h.count(kPoolFloorProbe),1U);
 }
static bool start(uint32 event,PoolR301Task&s,Host&h){return initializePoolR301Task(event,s,&h);}
static bool step(PoolR301Task&s,Host&h,float delta=1){return advancePoolR301Task(s,delta,&h);}
};
