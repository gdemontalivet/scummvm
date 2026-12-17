/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_POOLCRANK_H
#define REEVENGI_HD_POOLCRANK_H
#include "engines/reevengi/hd/cabinplayermotion.h"
namespace Reevengi { namespace HD {
// Authoritative action17 fields, imported/published by the normal player owner.
// No inventory, HP, water flag, clock or surrogate motion-duration owner.
struct PoolCrankPlayer {
 CabinPlayerScriptFields script;
 Math::Vector3d anchor1C20,offset1A20;
 float yaw1C48=0;
 uint32 flags1550=0;
 int32 repeats1D60=0;
};
class PoolCrankHost {
public:
 virtual ~PoolCrankHost(){}
 virtual bool align6818C0(const Math::Vector3d &,float,Common::String &)=0;
 virtual bool writePosition40(const Math::Vector3d &,Common::String &)=0;
 virtual bool writeYaw78DF50(float,Common::String &)=0;
 virtual bool clearQuery4(Common::String &)=0;
 // Actual primary-model+4F4, read BEFORE assigning3B. Not the1000 wrapper's
 // cached duration or clip3B's requested end.
 virtual bool cachedEnd4F4(float &,Common::String &)=0;
 virtual bool assign680FB0(uint32 motion,uint32 start,uint32 flags,uint32 blend,Common::String &)=0;
 // Modes2/3 own the real prop factory, selected body parts and actor lifetime.
 virtual bool equipment6A4C50(uint32 mode,Common::String &)=0;
 //487290 synchronizes/publishes controller fields but never advances time.
 virtual bool completion487290(uint &,Common::String &)=0;
};
// Exact r301 request6A53F0(60,3,water,CD4530,pi/2,0).
void requestPoolSquareCrank(PoolCrankPlayer &,byte water);
// r301 branch of6A37A0. Called once by the player's ordinary action dispatcher;
// caller independently owns pause and the ONE model-clock/pose phase per update.
// Host refusal preserves earlier source writes; it is not an animation success.
bool advancePoolCrankAction(PoolCrankPlayer &,PoolCrankHost &,Common::String &);
// Concrete model/controller bridge. Spatial and actual prop owners stay pure
// virtual so an absent native service cannot silently complete the puzzle.
class PoolCrankMotionBridge:public PoolCrankHost {
protected:
 const CabinPlayerAssets &_assets;CabinPlayerMotionRuntime &_motion;
public:
 PoolCrankMotionBridge(const CabinPlayerAssets &a,CabinPlayerMotionRuntime &m):_assets(a),_motion(m){}
 bool cachedEnd4F4(float &,Common::String &)override;
 bool assign680FB0(uint32,uint32,uint32,uint32,Common::String &)override;
 bool completion487290(uint &,Common::String &)override;
};
} }
#endif
