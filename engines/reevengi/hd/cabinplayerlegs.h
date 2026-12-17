/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINPLAYERLEGS_H
#define REEVENGI_HD_CABINPLAYERLEGS_H
#include "engines/reevengi/hd/cabinleggraph.h"
#include "engines/reevengi/hd/cabinlegheight.h"
#include "engines/reevengi/hd/cabinplayercontrol.h"
#include "engines/reevengi/hd/cabinnativelife.h"
namespace Reevengi { namespace HD {
// Actual1570 controller adapter over borrowed native model/player owners.
// Creates no player, registry identity, clock, scene or substituted ground.
// Caller keeps these owners alive; global/player units are their ACTUAL
// units68/1C, not independently advanced timer fields. Binding requires both
// original leg resources/registrations. Native startup/1990 remain separate.
class CabinPlayerRegisteredLeg1570:public CabinPlayerLeg1570,private CabinLegHeightPlayer {
public:
 CabinPlayerRegisteredLeg1570(CabinLegGraph &,CabinLegPhysicalModel &,CabinPlayerMotionRuntime &,
  const CabinNativeLife &,const float &playerUnits,const float &globalUnits,CabinLegGroundOwner &heightScene);
 ~CabinPlayerRegisteredLeg1570()override;
 CabinPlayerRegisteredLeg1570(const CabinPlayerRegisteredLeg1570 &)=delete;
 CabinPlayerRegisteredLeg1570 &operator=(const CabinPlayerRegisteredLeg1570 &)=delete;
 bool bind(Common::String &);
 bool configure6800E0(bool,Common::String &)override;
 bool configureMask6800E0(byte enabled,uint32 mask,Common::String &);
 float &units1C()override{return _weights.units;}
 bool advanceVirtual20(CabinPlayerMotionRuntime &,Common::String &)override;
 bool height6802E0(float &,Common::String &)override;
 // The real controller's common-node fields; source setters/owners may
 // change targets/rates. Not another model clock or trajectory.
 CabinLegWeights &weights(){return _weights;}
private:
 CabinLegGraph &_graph;CabinLegPhysicalModel &_physical;CabinPlayerMotionRuntime &_motion;
 const CabinNativeLife &_player;const float &_playerUnits,&_globalUnits;CabinLegGroundOwner &_heightScene;
 uint64 _playerToken=0;bool _bound=false;CabinLegWeights _weights;
 bool owner(Common::String &)const;
 bool root50(CabinLegMatrix &,Common::String &)override;
 bool position44(float &,Common::String &)override;
};
} }
#endif
