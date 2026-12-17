/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_NATIVEPLAYERPUSH_H
#define REEVENGI_HD_NATIVEPLAYERPUSH_H
#include "playerpushanchor.h"
namespace Reevengi { namespace HD {
class ProbeEngine;
// The room retains actual push-target/physics lifetime ownership. This bridge
// uses the CURRENT Engine player, bank and physical pose. Its controller pass
// never advances a clock: Engine's normal owned-player model phase does that.
class NativePlayerPush final:private PlayerPushHost {
 ProbeEngine &_e;PlayerPushAnchorHost &_anchor;
 PlayerPushState _state;float _units=0;
 bool _active=false,_failed=false;uint32 _vibrationRequests=0,_lastVibration=0;
 Math::Vector3d _soundPoint;
 bool pushCall(PlayerPushState &,const PlayerPushCall &,PlayerPushReply &)override;
 bool publish();
public:
 NativePlayerPush(ProbeEngine&e,PlayerPushAnchorHost&anchor):_e(e),_anchor(anchor){}
 bool request(uint32 direction,uint32 category,uint32 identity);
 bool release();
 bool update(float units,uint32 actualInput);
 bool interrupt();
 bool active()const{return _active;}
 bool failed()const{return _failed;}
 const PlayerPushState &state()const{return _state;}
};
} }
#endif
