/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCEBEES_H
#define REEVENGI_HD_RESIDENCEBEES_H
#include "engines/reevengi/hd/beescene.h"
#include "engines/reevengi/hd/enemy.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
#include "common/events.h"
#include "graphics/surface.h"
namespace Reevengi { namespace HD {
class ProbeEngine;
class RoomProjection;
struct ActorFlash;
class ResidenceBeesOwner final {
 ProbeEngine &_e;
 uint _room=0;
 EnemyModel _beeModel;
 bool _beeModelLoaded=false;
 Common::Array<BeeSceneState> _bees;
 bool _failed=false;
 // r405 state
 RoomPickup _mapPickup;
 bool _pendingMapConfirm=false;
 uint _sprayPhase=0,_spraySavedCut=0,_sprayBeeCursor=0;
 float _sprayTimer=0;
 // r408 state
 RoomPickup _key003Pickup,_sprayPickup;
 bool _pendingCorpseSpray=false,_pendingCorpseSprayTake=false,_pendingKeypadPrompt=false,_keypadOpen=false;
 uint _keypadDigits[3]={1,1,1},_keypadCursor=0,_keypadTarget[3]={5,6,3},_keypadSavedCut=0;
 uint _swarmPhase=0,_swarmSavedCut=0;
 float _swarmTimer=0;
 bool eligible(uint32 elapsed)const;
 bool loadBeeAsset();
 bool load405(const ProgressState &p);
 bool load408(const ProgressState &p);
public:
 explicit ResidenceBeesOwner(ProbeEngine &e):_e(e){}
 bool load(const ProgressState &p);
 bool update(uint32 elapsed);
 bool interact();
 bool dialog(bool accept);
 bool useItem(uint item);
 bool handleKey(Common::KeyCode key,bool pressed,bool repeat);
 void draw(Graphics::Surface &surface,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash);
 void drawOverlay(Graphics::Surface &screen)const;
 void collectTargets(Common::Array<KnifeTarget> &targets,uint baseActor)const;
 bool hitTarget(uint relativeIndex,uint weaponClass);
 bool captured()const;
 bool busy()const{return _sprayPhase!=0||_swarmPhase!=0||_keypadOpen||_pendingMapConfirm||_pendingCorpseSpray||_pendingCorpseSprayTake||_pendingKeypadPrompt||captured();}
 bool choicePending()const{return _pendingMapConfirm||_pendingCorpseSprayTake||_pendingKeypadPrompt;}
 bool keypadOpen()const{return _keypadOpen;}
 void setKeypadDigitsForVerify(uint d0,uint d1,uint d2){_keypadDigits[0]=d0;_keypadDigits[1]=d1;_keypadDigits[2]=d2;}
 const Common::Array<BeeSceneState> &bees()const{return _bees;}
 bool failed()const{return _failed;}
};
} }
#endif
