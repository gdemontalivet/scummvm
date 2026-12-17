/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/collisionmotion.h"
class HDCollisionMotionTestSuite : public CxxTest::TestSuite {
	class Backend:public Reevengi::HD::CollisionMotionBackend {
	public:
		Common::Array<Reevengi::HD::CollisionMotionContact> rows;
		mutable Common::Array<Reevengi::HD::CollisionBox> bounds;
		mutable Common::Array<uint32> filters;
		mutable uint queryCount=0,verticalCount=0;
		bool query(const Reevengi::HD::CollisionBox &box,const Reevengi::HD::CollisionMotionConfig &,
			Reevengi::HD::CollisionMotionState &state,Reevengi::HD::CollisionMotionContact &contact) const override {
			bounds.push_back(box);filters.push_back(state.filterFlags);
			if (queryCount>=rows.size()) return false;
			contact=rows[queryCount++];state.slide.fraction=.25f;state.slide.normalChanged=true;return true;
		}
		bool recover(bool,const Math::Vector3d &,const Reevengi::HD::CollisionMotionConfig &,
			Math::Vector3d &,bool &hit) const override { hit=false;return true; }
		bool vertical(const Math::Vector3d &,const Reevengi::HD::CollisionMotionConfig &,
			Math::Vector3d &position,uint32 &flags) const override { ++verticalCount;position.y()+=1;flags=8;return true; }
	};
	Reevengi::HD::CollisionMotionConfig config() {
		Reevengi::HD::CollisionMotionConfig c;c.slide.rules.upperY=.7f;c.slide.rules.middleY=.3f;c.slide.rules.lowerY=-.3f;
		c.shape.radius=5;c.iterations=4;c.overlapRetries=2;c.margin=.01f;return c;
	}
	Reevengi::HD::CollisionMotionContact wall() {
		Reevengi::HD::CollisionMotionContact c;c.hit=true;c.proxy.normal=Math::Vector3d(1,0,0);c.proxy.classificationY=0;return c;
	}
public:
	void testUnobstructedSweepUsesWholeBodyBoundsAndPublishesRequestedTarget() {
		using namespace Reevengi::HD;
		for (uint type=5;type<=7;++type) {
			auto c=config();c.shape.type=type;c.shape.first=Math::Vector3d(-2,-3,-4);c.shape.second=Math::Vector3d(2,3,4);
			Backend backend;backend.rows.push_back(CollisionMotionContact());CollisionMotionState s;s.slide.position=Math::Vector3d(10,20,30);s.slide.movement=Math::Vector3d(3,-2,1);
			TS_ASSERT(resolveCollisionMotion(c,backend,s));TS_ASSERT_EQUALS(s.resolved,Math::Vector3d(13,18,31));TS_ASSERT_EQUALS(s.flags,0U);TS_ASSERT_EQUALS(s.passes,1U);
			TS_ASSERT_EQUALS(backend.bounds[0].minimum,type==7 ? Math::Vector3d(8,15,26):Math::Vector3d(3,10,21));
			TS_ASSERT_EQUALS(backend.bounds[0].maximum,type==5 ? Math::Vector3d(16,22,32):type==6 ? Math::Vector3d(20,28,40):Math::Vector3d(15,23,35));
		}
	}
	void testInitialOverlapRetryOrderThenContinuesWithRemainingMotion() {
		using namespace Reevengi::HD;auto c=config();Backend backend;auto contact=wall();contact.initialContact=true;contact.separation=-1;
		for (uint i=0;i<4;++i) backend.rows.push_back(contact);backend.rows.push_back(CollisionMotionContact());
		CollisionMotionState s;s.slide.movement=Math::Vector3d(0,0,2);
		TS_ASSERT(resolveCollisionMotion(c,backend,s));TS_ASSERT_EQUALS(s.passes,5U);TS_ASSERT_EQUALS(s.slides,1U);TS_ASSERT_EQUALS(s.flags,36U);
		TS_ASSERT_DELTA(s.resolved.x(),3.72f,.00001f);TS_ASSERT_EQUALS(s.resolved.z(),2);
	}
	void testVerticalHandoffRestoresOriginalFilterAfterFrameModeChange() {
		using namespace Reevengi::HD;auto c=config();c.slide.flags=0x80000003U;c.slide.optionC2=true;c.optionCB=true;c.frameKind=1;c.hasFrameBounds=true;c.frameLevels=2;
		Backend backend;auto contact=wall();contact.proxy.normal=Math::Vector3d(0,0,1);contact.travel=1;backend.rows.push_back(contact);backend.rows.push_back(CollisionMotionContact());
		CollisionMotionState s;s.slide.movement=Math::Vector3d(.5f,0,2);
		TS_ASSERT(resolveCollisionMotion(c,backend,s));TS_ASSERT_EQUALS(backend.verticalCount,1U);TS_ASSERT_EQUALS(s.resolved.y(),1);
		TS_ASSERT_EQUALS(s.filterFlags,0x80000003U);TS_ASSERT_EQUALS(s.frameLevel,1U);TS_ASSERT_EQUALS(s.flags,0x40cU);
	}
	void testFailedRequeryPreservesLiveStateDespiteStagedContactWork() {
		using namespace Reevengi::HD;auto c=config();Backend backend;backend.rows.push_back(wall());
		CollisionMotionState s;s.slide.position=Math::Vector3d(2,3,4);s.slide.movement=Math::Vector3d(0,0,2);s.flags=123;s.filterFlags=456;s.resolved=Math::Vector3d(7,8,9);
		TS_ASSERT(!resolveCollisionMotion(c,backend,s));TS_ASSERT_EQUALS(s.slide.position,Math::Vector3d(2,3,4));TS_ASSERT_EQUALS(s.slide.movement,Math::Vector3d(0,0,2));
		TS_ASSERT_EQUALS(s.flags,123U);TS_ASSERT_EQUALS(s.filterFlags,456U);TS_ASSERT_EQUALS(s.resolved,Math::Vector3d(7,8,9));TS_ASSERT_EQUALS(s.passes,0U);
	}
};
