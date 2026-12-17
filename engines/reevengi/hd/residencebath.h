/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCEBATH_H
#define REEVENGI_HD_RESIDENCEBATH_H
#include "residence402.h"
#include "room.h"
namespace Reevengi { namespace HD {
class ProbeEngine;
class ResidenceBathOwner:public Residence402Host {
 ProbeEngine &_e;const ProgressState *_loading=nullptr;
 Residence402Room _room;Residence402Task _tasks[5];bool _queued[5]={};
 RoomPickup _key;uint32 _word[2]={},_context=0,_answer=0,_callback=0,_cameraNotifications=0;
 bool _mode=false,_message=false,_question=false,_failed=false,_dormant=false,_pending64=false,_playerResumed=false;
 Math::Vector3d _cameraPosition;
 float _fade=1,_fadeFrom=1,_fadeTo=1,_fadeClock=20;
 bool start(uint event);
 bool publishKey();
 bool spawn(uint pattern);
 bool wake();
public:
 explicit ResidenceBathOwner(ProbeEngine&e):_e(e){}
 bool load(const ProgressState&);
 bool call(const Residence402Call&,Residence402Reply&)override;
 bool update(uint32 elapsed);
 bool interact();
 bool dialog(bool accept);
 bool busy()const{return _queued[1]&&!_tasks[1].removed;}
 bool choicePending()const{return _question;}
 bool cropLocked()const{return _mode||busy();}
 float cropY()const{return _cameraPosition.y();}
 float fade()const{return _fade;}
 bool dormant()const{return _dormant;}
 bool failed()const{return _failed;}
};
} }
#endif
