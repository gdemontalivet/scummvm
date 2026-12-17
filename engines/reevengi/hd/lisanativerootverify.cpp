#include <limits>
#include "lisanativelegs.h"
/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaRoot(){
 const auto fail=[&](const char*s){warning("HD Lisa root: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();const Math::Vector3d feet(-25,0,-609.5f),position(14.3f,0,-561);
  if(!loadRoom(3,0x14,&feet,14,0)||!createLisaModel(0,position,0,0,0x11)||!createLisaModel(1,position+Math::Vector3d(30,0,0),0,0,0x11))return fail("Actual two model/body/1570 lifetimes failed");
  auto sender=_lisaNative[0],receiver=_lisaNative[1];const auto before=_progress;const auto random=_campaignRandom;const auto serial=_nativeActorSerial.counter;
  const auto initial=receiver->position();const auto clock=receiver->motion().clockSteps;const auto pose=receiver->motion().published;const auto cache=receiver->motion().currentWorldCache;const auto previous=receiver->motion().previous;
  const uint key=receiver->body().actor;const auto delta=Math::Vector3d(1,0,0);
  if(receiver->units1C()!=1||!sender->defer(key,Math::Vector3d(1.25f,0,-.5f))||!sender->defer(key,Math::Vector3d(-.25f,0,.5f))||receiver->pendingDisplacement10D0()!=delta||receiver->position()!=initial||receiver->motion().published!=pose||receiver->motion().currentWorldCache!=cache||receiver->motion().previous!=previous||receiver->motion().clockSteps!=clock)return fail("6811C0 moved or clocked the actual model instead of accumulating");
  if(sender->defer(0xdeadbeef,delta)||sender->defer(key,Math::Vector3d(std::numeric_limits<float>::quiet_NaN(),0,0))||receiver->pendingDisplacement10D0()!=delta)return fail("Unknown/nonfinite deferred target was accepted or mutated");_status.clear();
  _focusPaused=true;updateLisaModels(100);_focusPaused=false;_inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;
  if(receiver->pendingDisplacement10D0()!=delta||receiver->motion().clockSteps!=clock||receiver->position()!=initial)return fail("Paused actual receiver consumed a deferred correction");
  auto passes=receiver->legs()->passes();if(!receiver->advance(33)||receiver->motion().clockSteps!=clock+1||receiver->legs()->passes()!=passes+1||receiver->previousRoot10B0()!=initial||receiver->pendingDisplacement10D0()!=Math::Vector3d()||fabsf(receiver->position().x()-initial.x()-1)>.001f||fabsf(receiver->units1C()-.99f)>.00001f)return fail("Actual root/history/deferred/model/1570 stage did not advance once");
  LisaActorState state;state.query=receiver->life().query;LisaActorReply reply;LisaActorCall query(kLisaSetQuery);query.a=0x20;query.b=0;
  if(!receiver->call(query,state,reply)||!sender->defer(key,Math::Vector3d(.5f,0,0)))return false;
  const auto inactivePosition=receiver->position(),inactivePrevious=receiver->previousRoot10B0();const auto inactiveClock=receiver->motion().clockSteps;const float frame=receiver->motion().model.slots[0].frame,units=receiver->units1C();
  const bool inactiveAdvanced=receiver->advance(100);
  debug("HD Lisa root inactive: advanced%u pos delta%.8f %.8f %.8f previous delta%.8f pending%.8f clock%llu/%llu units%.8f/%.8f frame%.8f/%.8f",inactiveAdvanced,receiver->position().x()-inactivePosition.x(),receiver->position().y()-inactivePosition.y(),receiver->position().z()-inactivePosition.z(),(receiver->previousRoot10B0()-inactivePrevious).length(),receiver->pendingDisplacement10D0().x(),(unsigned long long)receiver->motion().clockSteps,(unsigned long long)inactiveClock,receiver->units1C(),units,receiver->motion().model.slots[0].frame,frame);
  if(!inactiveAdvanced||(receiver->position()-inactivePosition-receiver->motion().rootResult.displacement).length()>.001f||receiver->previousRoot10B0()!=inactivePrevious||receiver->pendingDisplacement10D0()!=Math::Vector3d(.5f,0,0)||receiver->motion().clockSteps!=inactiveClock+1||receiver->units1C()!=units||fabsf(receiver->motion().model.slots[0].frame-frame-units)>.0001f)return fail("Logic-disabled actor consumed root state or refreshed model delta instead of retaining actual1C");
  const auto reactivatedPosition=receiver->position();
  query.b=1;if(!receiver->call(query,state,reply)||!receiver->advance(66)||receiver->pendingDisplacement10D0()!=Math::Vector3d()||receiver->previousRoot10B0()!=reactivatedPosition||fabsf(receiver->position().x()-reactivatedPosition.x()-.5f-receiver->motion().rootResult.displacement.x())>.001f||fabsf(receiver->units1C()-1.98f)>.00001f)return fail("Reactivated original root stage lost/doubled the retained correction");
  if(_progress.health!=before.health||_progress.equippedWeapon!=before.equippedWeapon||memcmp(before.inventory.slots,_progress.inventory.slots,sizeof(before.inventory.slots))||memcmp(before.campaign.words,_progress.campaign.words,sizeof(before.campaign.words))||memcmp(random.words,_campaignRandom.words,sizeof(random.words))||_nativeActorSerial.counter!=serial||_cabinNative->encounterReady())return fail("Root/body movement changed gameplay authority or enabled incomplete full encounter");
  if(!receiver->retire()||sender->defer(key,delta)||!sender->retire()||sender->defer(key,delta))return fail("Retired sender/receiver retained deferred movement ownership");
  debug("HD Lisa root: character%u two real bodies,6811C0 pending correction, actual pre-AI root/history, pause/query20/1C, one model/leg pass and retirement/conservation PASS",character);
 }
 debug("HD Lisa root: PASS actual root/body/deferred primitives and retained model delta; full culling/AI/audio/post/room dispatcher remains incomplete");return true;
}
} }
