/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/backdrop.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactBathroom(){
 if(_customRoom || _stage!=1 || _room!=9 || _bathroomDrained || _events.size()!=15 || !canReachEvent(_events[5],_playerPosition,_playerYaw))return false;
 const auto *message=findMessageById(_roomMessages,0);
 if(message && showMessage(message->text,true)){_pendingBathroomDrain=true;_pendingPickup=false;_pendingWorldPickup=-1;}
 return true;
}
bool ProbeEngine::drainBathroom(bool verification,bool verifySkip){
 if(_customRoom || _stage!=1 || _room!=9 || _bathroomDrained || !_progress.health || _events.size()!=15 || !canReachEvent(_events[5],_playerPosition,_playerYaw))return false;
 auto next=_progress;next.campaign.set(1,37);
 auto events=_events;if(!configureBathroomEvents(events,true,_status))return false;
 // Event119 creates EMS6 after Chris's scene. Preflight its original
 // dormant body before presenting/committing the drain.
 EnemyScene body;CampaignRandom random=_campaignRandom;
 if(!prepareEnemies(1,9,_enemySpawns,next,body,random,6) || body.actors.size()!=1 || body.actors[0].persistentId!=132)return false;
 // Refuse missing post-scene art before playing or publishing the drain.
 for(uint cut:{16U,17U}){
  Graphics::Surface image;Common::Array<float> depth;CutScreenParams params;Common::Array<byte> alternate;
  const bool ready=loadSceneBackdrop(ConfMan.getPath("path"),1,9,cut,image,depth,params,_status,&alternate);image.free();if(!ready)return false;
 }
 // Original event119 (0x601d80) requests Chris scene0, then publishes the
 // post-drain cut pair and item44/collected77. Enter may skip presentation.
 if(!playCinematicScene("e109_00",verification,verifySkip) || shouldQuit())return false;
 const Math::Vector3d arrival(246,-1.9f,135.1999969482422f);
 if(!loadRoom(1,9,&arrival,12,2.7401669025421143f,&next))return false;
 _progress=next;_enemies=body;_campaignRandom=random;_cameraPan.reset();memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();
 debug("HD bathtub: original Chris e109_00 completed/skipped; bank1/37 drained, paired screens16/17 and Old Key44/collected77 revealed");return true;
}
} }
