/* SPDX-License-Identifier: GPL-3.0-or-later */
#include <cxxtest/TestSuite.h>
#include "engines/reevengi/hd/enemycombat.h"
class HDKeeperIdentityTestSuite : public CxxTest::TestSuite {
public:
	void testKeeperEnemiesKeepTheirAuthoredGlobalDeathIdentities() {
		using namespace Reevengi::HD;
		uint id=0;
		TS_ASSERT(enemyPersistentId(1,14,0,id));TS_ASSERT_EQUALS(id,519U);
		TS_ASSERT(enemyPersistentId(1,14,1,id));TS_ASSERT_EQUALS(id,520U);
		TS_ASSERT(!enemyPersistentId(1,14,-1,id));TS_ASSERT_EQUALS(id,520U);
		TS_ASSERT(!enemyPersistentId(1,14,2,id));TS_ASSERT_EQUALS(id,520U);
		TS_ASSERT(enemyPersistentId(2,14,0,id));TS_ASSERT_EQUALS(id,134U);
	}
};
