/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINNATIVE_H
#define REEVENGI_HD_CABINNATIVE_H
#include "engines/reevengi/hd/cabinr314.h"
#include "engines/reevengi/hd/cabinnativelife.h"
#include "engines/reevengi/hd/routeactorbox.h"
#include "engines/reevengi/hd/routeactorregistry.h"
#include "common/array.h"
namespace Reevengi { namespace HD {
class ProbeEngine;
struct ProgressState;
// The room's concrete task/camera/player bridge. Native actor handles refer to
// owned objects, never original addresses or truncated pointers. The incomplete
// full initializer/encounter must pass preflight before ordinary activation.
class CabinNativeOwner final:public CabinR314Host {
 ProbeEngine &_engine;
 CabinR314RoomState _roomState;
 Common::Array<CabinR314Task> _tasks,_queued;
 uint32 _callbacks[4]={},_context=0;
 uint _executing=~0U,_selectedCamera=~0U;
 bool _cameraNotification=false,_automatic=false;
 // Stable source lifetimes alias the existing rendered world owners. They
 // are not duplicate pickup, inventory, model or item-box controllers.
 struct WorldActor {CabinNativeLife life;RouteActorBox body;uint pickup=~0U;};
 WorldActor _world[4];bool _worldBound=false;
 bool retireWorldActor(WorldActor&);
 bool valid()const;
 bool hasTask(uint event)const;
 bool refuse(CabinR314Operation);
public:
 explicit CabinNativeOwner(ProbeEngine &e):_engine(e){}
 ~CabinNativeOwner();
 bool initializeWorldActors(const ProgressState&);
 bool retireWorldActors();
 bool synchronizeWorldActors();
 bool routeActors(RouteActorRegistry&);
 uint worldActorCount()const;
 const CabinNativeLife&worldLife(uint i)const{return _world[i].life;}
 bool call(const CabinR314Call &,CabinR314Reply &)override;
 bool advance(uint32 elapsed);
 bool queue(uint event);
 bool begin();
 bool encounterReady()const;
 bool unsafe()const;
 bool controlsLocked()const;
 uint tasks()const{return _tasks.size()+_queued.size();}
 uint callback(uint kind)const{return kind<4?_callbacks[kind]:0;}
 // Returns admission only; it neither queues an unready scene nor mutates
 // its context/flags. Its spatial input is the actual Engine player root.
 bool encounterAreaEntered()const;
};
} }
#endif
