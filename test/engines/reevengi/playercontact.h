#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/playercontact.h"
class HDPlayerContactTestSuite:public CxxTest::TestSuite {
	struct Collision:Reevengi::HD::PlayerContactCollision {
		mutable uint calls=0;mutable Math::Vector3d from,to;
		bool blocked=false,available=true;
		bool obstructed(const Math::Vector3d &a,const Math::Vector3d &b,bool &hit) const override {
			++calls;from=a;to=b;hit=blocked;return available;
		}
	};
	struct Events:Reevengi::HD::PlayerContactEvents {
		uint calls=0;bool available=true;
		Reevengi::HD::PlayerContactReaction request;
		Reevengi::HD::CampaignRandom observed;
		bool reaction(const Reevengi::HD::PlayerContactReaction &packet,Reevengi::HD::CampaignRandom &random) override {
			++calls;request=packet;observed=random;return available;
		}
	};
	static Reevengi::HD::PlayerContactState player() {
		Reevengi::HD::PlayerContactState p;p.present=true;p.health=1000;p.radius=40;p.height=170;
		p.root=Math::Vector3d(10,110,20);return p;
	}
	static Reevengi::HD::PlayerContactProfile profile() {
		Reevengi::HD::PlayerContactProfile p;p.radius=75;p.damage=200;p.flags=8;return p;
	}
public:
	void testExactPrimitiveStrictTangencyAndBottomEquality() {
		using namespace Reevengi::HD;
		TS_ASSERT(!playerContactEndpoint(Math::Vector3d(),40,170,Math::Vector3d(50,100,0),10));
		TS_ASSERT(playerContactEndpoint(Math::Vector3d(),40,170,Math::Vector3d(49.99f,100,0),10));
		TS_ASSERT(!playerContactEndpoint(Math::Vector3d(),40,170,Math::Vector3d(),10));
		TS_ASSERT(playerContactEndpoint(Math::Vector3d(),40,170,Math::Vector3d(0,.001f,0),10));
		TS_ASSERT(playerContactEndpoint(Math::Vector3d(),40,170,Math::Vector3d(0,170,0),10));
		TS_ASSERT(!playerContactEndpoint(Math::Vector3d(),40,170,Math::Vector3d(0,220,0),10));
	}
	void testPlayerGatesAndTruncatedInvulnerabilityPrecedeRootObstruction() {
		using namespace Reevengi::HD;auto p=player();auto attack=profile();Collision c;uint classification=99;
		const Math::Vector3d first(0,100,1),second(0,100,0);
		p.present=false;TS_ASSERT(queryPlayerContact(p,attack,first,second,0,c,classification));TS_ASSERT_EQUALS(classification,0U);
		p.present=true;p.health=0;TS_ASSERT(queryPlayerContact(p,attack,first,second,0,c,classification));
		p.health=1000;p.latch=0x100;TS_ASSERT(queryPlayerContact(p,attack,first,second,0,c,classification));TS_ASSERT_EQUALS(c.calls,0U);
		TS_ASSERT(queryPlayerContact(p,attack,first,second,1,c,classification));TS_ASSERT_EQUALS(classification,4U);TS_ASSERT_EQUALS(c.calls,1U);
		p.latch=0;
		for(float clock:{1.f,-1.f,1.99f,-1.99f}){p.invulnerability=clock;TS_ASSERT(queryPlayerContact(p,attack,first,second,0,c,classification));TS_ASSERT_EQUALS(classification,0U);}
		TS_ASSERT_EQUALS(c.calls,1U);
		for(float clock:{0.f,.99f,-.99f,4294967296.f}){p.invulnerability=clock;TS_ASSERT(queryPlayerContact(p,attack,first,second,0,c,classification));TS_ASSERT_EQUALS(classification,4U);}
		TS_ASSERT_EQUALS(c.calls,5U);
	}
	void testRayUsesCurrentRootAndRaisedFirstEndpointBeforeTwoIndependentEndpoints() {
		using namespace Reevengi::HD;auto p=player();auto attack=profile();Collision c;uint classification=99;
		const Math::Vector3d first(200,79,-5),second(0,100,0);attack.radius=10;
		TS_ASSERT(queryPlayerContact(p,attack,first,second,0,c,classification));TS_ASSERT_EQUALS(classification,5U);
		TS_ASSERT_EQUALS(c.from,p.root);TS_ASSERT_EQUALS(c.to,first+Math::Vector3d(0,1,0));
		c.blocked=true;TS_ASSERT(queryPlayerContact(p,attack,first,second,0,c,classification));TS_ASSERT_EQUALS(classification,0U);
		c.blocked=false;
		TS_ASSERT(queryPlayerContact(p,attack,Math::Vector3d(1000,100,-100),Math::Vector3d(-1000,100,100),0,c,classification));
		TS_ASSERT_EQUALS(classification,0U); // A connecting segment would cross the player.
		c.available=false;classification=99;TS_ASSERT(!queryPlayerContact(p,attack,first,second,0,c,classification));TS_ASSERT_EQUALS(classification,99U);
	}
	void testAllSixClassesKeepFirstHeightWhenOnlySecondEndpointHits() {
		using namespace Reevengi::HD;auto p=player();auto attack=profile();Collision c;uint classification=0;
		const float heights[]={79.99f,80,129.99f,130};const uint odd[]={5,3,3,1};
		for(uint i=0;i<4;++i)for(uint sign=0;sign<2;++sign){
			const Math::Vector3d first(200,heights[i],sign ? 1.f:-1.f),second(0,100,0);
			TS_ASSERT(queryPlayerContact(p,attack,first,second,0,c,classification));TS_ASSERT_EQUALS(classification,odd[i]+sign);
		}
		TS_ASSERT(queryPlayerContact(p,attack,Math::Vector3d(0,100,0),Math::Vector3d(0,100,0),0,c,classification));TS_ASSERT_EQUALS(classification,4U);
		p.rotation=Math::Vector4d(0,.70710677f,0,.70710677f);
		TS_ASSERT(queryPlayerContact(p,attack,Math::Vector3d(-1,100,0),Math::Vector3d(0,100,0),0,c,classification));TS_ASSERT_EQUALS(classification,3U);
	}
	void testWrapperMapsFlagsDamageAndLethalReactionAndConsumesOneWordBeforeOwner() {
		using namespace Reevengi::HD;auto p=player();auto attack=profile();Collision c;Events e;CampaignRandom random,expected=random;expected.next();PlayerContactResult result;
		const Math::Vector3d first(0,100,1),second(0,100,0);attack.flags=1|4|8;p.health=1;p.primary=0x11;
		TS_ASSERT(applyPlayerContact(p,attack,first,second,10,0x40,true,random,c,e,result));
		TS_ASSERT_EQUALS(result.status,1U);TS_ASSERT_EQUALS(result.classification,4U);TS_ASSERT_EQUALS(e.request.reaction,3U);
		TS_ASSERT_EQUALS(e.request.flags,0x78U);TS_ASSERT_EQUALS(e.request.damage,150U);TS_ASSERT_EQUALS(e.request.parameter,10.f);
		TS_ASSERT_EQUALS(e.request.secondary,0.f);TS_ASSERT_EQUALS(e.request.vector,Math::Vector3d());
		for(uint i=0;i<4;++i){TS_ASSERT_EQUALS(random.words[i],expected.words[i]);TS_ASSERT_EQUALS(e.observed.words[i],expected.words[i]);}
		attack.flags=0;p.health=100;TS_ASSERT(applyPlayerContact(p,attack,first,second,10,0x40,false,random,c,e,result));
		TS_ASSERT_EQUALS(result.status,2U);TS_ASSERT_EQUALS(e.request.reaction,6U);TS_ASSERT_EQUALS(e.request.flags,0U);TS_ASSERT_EQUALS(e.request.parameter,18000.f);TS_ASSERT_EQUALS(e.request.damage,200U);
	}
	void testVeryEasyFamilyTableMissAndMandatoryOwnerFailure() {
		using namespace Reevengi::HD;auto p=player();auto attack=profile();attack.damage=201;Collision c;Events e;CampaignRandom random;PlayerContactResult result;
		const Math::Vector3d first(0,100,1),second(0,100,0);
		for(uint family:{0x11U,0x12U,0x13U,0x19U,0x1aU,0x1cU,0x22U,0x31U,0U,0x10U,0x14U,0x32U}){
			p.primary=family;TS_ASSERT(applyPlayerContact(p,attack,first,second,10,0,true,random,c,e,result));
			TS_ASSERT_EQUALS(result.request.damage,(family==0 || family==0x10 || family==0x14 || family==0x32) ? 100U:150U);
		}
		CampaignRandom before=random;uint calls=e.calls;c.blocked=true;
		TS_ASSERT(applyPlayerContact(p,attack,first,second,10,0,false,random,c,e,result));TS_ASSERT_EQUALS(result.status,0U);TS_ASSERT_EQUALS(e.calls,calls);
		for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
		c.blocked=false;e.available=false;result.status=99;before.next();
		TS_ASSERT(!applyPlayerContact(p,attack,first,second,10,0,false,random,c,e,result));TS_ASSERT_EQUALS(result.status,99U);
		for(uint i=0;i<4;++i)TS_ASSERT_EQUALS(random.words[i],before.words[i]);
	}
};
