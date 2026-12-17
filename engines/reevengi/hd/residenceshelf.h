/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCESHELF_H
#define REEVENGI_HD_RESIDENCESHELF_H
#include "residence406.h"
#include "nativeplayerpush.h"
#include "movablepushpostsource.h"
#include "room.h"
#include "common/ptr.h"
namespace Reevengi { namespace HD {
class ProbeEngine;class ResidenceBookcase;struct EnemyModel;
class ResidenceShelfOwner final:public Residence406Host,public PlayerPushAnchorHost {
 ProbeEngine &_e;NativePlayerPush _push;
 const ProgressState *_loading=nullptr;Residence406Room _room;
 Residence406Task _tasks[7];bool _queued[7]={};
 uint32 _word668=0,_answer=0,_pointCallbacks[4]={},_actionCallback=0;
 bool _failed=false,_message=false,_scenario=false,_pending102=false,_pending103=false,_pending100=false;
 PlayerPushAnchorTarget _targets[3];RoomPickup _report;
 Common::SharedPtr<EnemyModel> _preloaded;
 bool _playerPrepared=false;
 bool start(uint);bool publishReport();bool spawn();bool encounter();
 bool eligible(uint32)const;uint32 input()const;
 MovablePushPlayer player()const;
 bool controller(ResidenceBookcase&);
public:
 explicit ResidenceShelfOwner(ProbeEngine&e):_e(e),_push(e,*this){}
 ~ResidenceShelfOwner();
 bool load(const ProgressState&);
 bool call(const Residence406Call&,Residence406Reply&)override;
 bool beforePlayer(uint32);bool afterPlayer(uint32);bool update(uint32);
 bool interact();bool dialog(bool);bool readReport(uint);
 bool busy()const{return _push.active()||_message||_pending100||_scenario||(_queued[4]&&!_tasks[4].removed);}
 bool choicePending()const{return _message;}
 bool unsafeSave()const;
 bool failed()const{return _failed;}
 bool resolvePushTarget(uint32,uint32,PlayerPushAnchorTarget*&)override;
 bool pushTargetYaw(const PlayerPushAnchorTarget&,float&)override;
 bool pushTargetSinCos(float,float&,float&)override;
 bool beginPushAnchorFilter()override{return false;}
 bool pushAnchorSphere(const Math::Vector3d&,bool&)override{return false;}
 bool pushAnchorBlocked(PlayerPushState&)override{return false;}
 bool endPushAnchorFilter()override{return false;}
};
} }
#endif
