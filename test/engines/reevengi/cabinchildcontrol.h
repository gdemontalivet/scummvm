#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/cabinchildcontrol.h"
using namespace Reevengi::HD;
class CabinChildControlTest:public CxxTest::TestSuite{
 struct Host:CabinChildControlHost{
  CabinChildActorView p,t;bool refusePrepare=false,refuseEuler=false,refuseBind=false,refuseContact=false,refuseTail=false,hit=false;
  uint checks=0,lastJoint=0,playerHits=0,otherHits=0,scriptCalls=0;Math::Vector3d packet;
  Common::Array<uint> soundCues,soundFamilies,soundJoints;
  Host(){p.present=t.present=true;p.identity=1;p.query=32;p.position=Math::Vector3d(100,200,300);t.identity=2;}
  bool prepareCommonFrame5E2A40(CabinChildControl &)override{return !refusePrepare;}
  bool parent5E24F0(uint64,CabinChildActorView &o)override{o=p;return true;}
  bool player5E2590(CabinChildActorView &o)override{o=t;return true;}
  bool parentTarget5B39B0(const CabinChildActorView &,CabinChildActorView &o)override{o=CabinChildActorView();return true;}
  bool parentJoint50(const CabinChildActorView &,int32,Math::Vector3d &o)override{o=Math::Vector3d(10,20,30);return true;}
  bool childJoint50(const CabinChildControl &,int32 id,Math::Vector3d &o)override{o=Math::Vector3d(0,1000+id,0);return true;}
  bool boneContact5E0FB0(const CabinChildControl &,const CabinChildActorView &,uint id,float r,bool &o)override{++checks;lastJoint=id;if(r!=10 || refuseContact)return false;o=hit;return true;}
  bool playerHit5AF660(const CabinChildActorView &,const CabinChildActorView &,const Math::Vector3d &o,uint kind)override{++playerHits;packet=o;return kind==1;}
  bool otherHit5AF8F0(const CabinChildActorView &,const CabinChildActorView &,const Math::Vector3d &o)override{++otherHits;packet=o;return true;}
  bool actorSound4E0E20(const CabinChildControl &s,uint cue,int32 joint)override{soundCues.push_back(cue);soundFamilies.push_back(s.family1460);soundJoints.push_back(uint(joint));return true;}
  bool beforeSoundsVirtualDC(CabinChildControl &)override{return true;}
  bool finishSounds572BC0(CabinChildControl &)override{return !refuseTail;}
  bool bindResources5B60A0(CabinChildControl &,uint)override{return false;}
  bool initializeCommon5E2670(CabinChildControl &)override{return false;}
  bool attach47F4E0(CabinChildControl &,const CabinChildActorView &,uint)override{return false;}
  bool destroyVirtual3C(CabinChildControl &)override{return false;}
  bool scriptedModel5027A0(CabinChildControl &)override{++scriptCalls;return true;}
  bool setEuler78D510(CabinChildLocalTransform &,const Math::Vector3d &)override{return !refuseEuler;}
  bool bind(MotionControllerModel &m,const MotionControllerBinding &r)override{
   if(refuseBind || r.channel>=kCabinChildModelChannels)return false;auto &slot=m.slots[r.channel];slot.id=r.motion;slot.frame=slot.previous=r.start;slot.end=59;slot.speed=r.speed;slot.status=2;slot.options=r.options;return true;
  }
  bool assignSignals(MotionControllerState &,uint32,uint32)override{return true;}
  bool refreshSignal(MotionControllerState &,uint)override{return true;}
  bool signalWindow(MotionControllerState &,byte,uint,bool &out)override{out=false;return true;}
 };
 static CabinChildControl state(){CabinChildControl s;s.modelChannelCount=kCabinChildModelChannels;s.modelBound=s.signalsBound=s.motion.signalsBound=true;s.parentIdentity=1;s.primary=1;s.action=0;s.phase=1;s.scaleDuration=20;s.scaleFrom=s.scaleTarget=.5f;s.blendRate16AC=1;s.blendWeight16B0=254;s.motion.frame=30;s.model.slots[0].id=0;s.model.slots[0].end=59;s.model.slots[0].frame=30;s.model.slots[0].status=2;return s;}
public:
 void testAttackFrameFortyUsesRealWrapper1CRatherThanPriorSample24(){
  for(uint crossed=0;crossed<2;++crossed){auto s=state();s.action=1;s.phase=1;s.motion.motion=4;s.motion.frame=40.25f;
   s.model.slots[0].id=4;s.model.slots[0].frame=40.25f;s.motion.integerFrame=crossed?39:40;s.motion.previousInteger=crossed?40:39;
   Host h;CampaignRandom r;const auto before=r;TS_ASSERT(updateCabinChildFrame(s,r,1,h));
   if(!crossed){for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(r.words[i],before.words[i]);}
   else TS_ASSERT_DIFFERS(r.words[3],before.words[3]);
  }
 }
 void testMissingCommonModelSignalAndEulerOwnersPreserveStateAndRandom(){
  for(uint mode=0;mode<4;++mode){auto s=state();s.query=0x1234;CampaignRandom r;const auto before=r;Host h;
   if(mode==0)h.refusePrepare=true;if(mode==1)s.modelBound=false;if(mode==2)s.motion.signalsBound=false;if(mode==3)h.refuseEuler=true;
   TS_ASSERT(!updateCabinChildFrame(s,r,3,h));TS_ASSERT_EQUALS(s.query,0x1234U);TS_ASSERT_EQUALS(s.blendWeight16B0,254.f);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(r.words[i],before.words[i]);
  }
 }
 void testActualControllerBlendRefusalDoesNotConsumePublishedRng(){
  auto s=state();s.phase=0;CampaignRandom r;const auto before=r;Host h;h.refuseBind=true;
  TS_ASSERT(!updateCabinChildFrame(s,r,3,h));TS_ASSERT_EQUALS(s.phase,0U);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(r.words[i],before.words[i]);
 }
 void testIdleByteBlendClampsOnlyAbove255AndUsesRealCompletionHelper(){
  auto s=state();CampaignRandom r;Host h;TS_ASSERT(updateCabinChildFrame(s,r,1,h));TS_ASSERT_EQUALS(s.blendWeight16B0,255.f);TS_ASSERT_EQUALS(s.phase,1U);TS_ASSERT_EQUALS(s.motion.weight,255U);
  TS_ASSERT(updateCabinChildFrame(s,r,1,h));TS_ASSERT_EQUALS(s.phase,2U);TS_ASSERT_EQUALS(s.blendWeight16B0,255.f);
 }
 void testContactWindowFiveOrderedMissesAndParentDamagePoint(){
  Host h;auto s=state();bool result=false;s.motion.frame=24.999f;TS_ASSERT(hitCabinChildTarget(s,h.t,h,result));TS_ASSERT(!result);TS_ASSERT_EQUALS(h.checks,0U);
  s.motion.frame=25;TS_ASSERT(hitCabinChildTarget(s,h.t,h,result));TS_ASSERT(result);TS_ASSERT_EQUALS(h.checks,5U);TS_ASSERT_EQUALS(h.lastJoint,11U);TS_ASSERT_EQUALS(h.playerHits,0U);
  h.checks=0;h.hit=true;s.motion.frame=50;TS_ASSERT(hitCabinChildTarget(s,h.t,h,result));TS_ASSERT(result);TS_ASSERT_EQUALS(h.checks,1U);TS_ASSERT_EQUALS(h.packet.x(),100.f);TS_ASSERT_EQUALS(h.packet.y(),1015.f);TS_ASSERT_EQUALS(h.packet.z(),300.f);TS_ASSERT_EQUALS(s.pendingSound[0],45U);TS_ASSERT_EQUALS(s.soundDelay[1],3.f);
 }
 void testActualTargetAndGeometryOwnerRefusal(){
  Host h;auto s=state();bool result=true;h.t.busy13D8=1;TS_ASSERT(hitCabinChildTarget(s,h.t,h,result));TS_ASSERT(!result);TS_ASSERT_EQUALS(h.checks,0U);
  h.t.busy13D8=0;h.t.rejectTimer13E0=-.5f;h.refuseContact=true;TS_ASSERT(!hitCabinChildTarget(s,h.t,h,result));TS_ASSERT_EQUALS(s.pendingSound[0],0U);
 }
 void testDeferredSoundsWaitOneMoreFrameAndRetainChildFamily9(){
  Host h;auto s=state();s.action=2;s.pendingSound[0]=45;s.pendingSound[1]=46;s.soundDelay[1]=3;CampaignRandom r;
  TS_ASSERT(updateCabinChildFrame(s,r,3,h));TS_ASSERT_EQUALS(h.soundCues.size(),1U);TS_ASSERT_EQUALS(h.soundCues[0],45U);TS_ASSERT_EQUALS(s.soundDelay[1],0.f);TS_ASSERT_EQUALS(s.pendingSound[1],46U);
  TS_ASSERT(updateCabinChildFrame(s,r,3,h));TS_ASSERT_EQUALS(h.soundCues.size(),2U);TS_ASSERT_EQUALS(h.soundCues[1],46U);TS_ASSERT_EQUALS(h.soundFamilies[1],9U);TS_ASSERT_EQUALS(h.soundJoints[1],15U);
 }
 void testMarkerByteDecrementsOnceAndTailRefusalPreservesFifo(){
  Host h;auto s=state();s.motion.markers[0]=0x0101;s.motion.markers[1]=0x3c03;TS_ASSERT(dispatchCabinChildMarkerSounds(s,h));TS_ASSERT_EQUALS(h.soundCues[0],0U);TS_ASSERT_EQUALS(h.soundCues[1],59U);TS_ASSERT_EQUALS(h.soundFamilies[0],9U);TS_ASSERT_EQUALS(h.soundJoints[0],0U);TS_ASSERT_EQUALS(s.motion.markers[0],1U);
  s.motion.markers[0]=0x2401;h.refuseTail=true;TS_ASSERT(!dispatchCabinChildMarkerSounds(s,h));TS_ASSERT_EQUALS(s.motion.markers[0],0x2401U);
 }
 void testWrongChannelProfileRefusesAndConcreteRetPrimariesStayIdle(){
  for(uint mode=0;mode<3;++mode){auto s=state();Host h;CampaignRandom r;const auto before=r;
   if(mode==0)s.modelChannelCount=3;else s.primary=mode+1;
   TS_ASSERT_EQUALS(updateCabinChildFrame(s,r,1,h),mode!=0);TS_ASSERT_EQUALS(s.blendWeight16B0,254.f);for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(r.words[i],before.words[i]);
  }
 }
 void testScaleCurveUsesOriginalUnclampedInputAndFloatDenominator(){
  float v=7;TS_ASSERT(cabinChildScaleCurve(0,v));TS_ASSERT_EQUALS(v,0.f);TS_ASSERT(cabinChildScaleCurve(.5f,v));TS_ASSERT_EQUALS(v,.5f);TS_ASSERT(cabinChildScaleCurve(1,v));TS_ASSERT_EQUALS(v,1.f);TS_ASSERT(cabinChildScaleCurve(-1,v));TS_ASSERT_EQUALS(v,1.f);
 }
};
