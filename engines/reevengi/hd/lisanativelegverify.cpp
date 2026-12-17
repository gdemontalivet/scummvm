/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisanativelegs.h"
#include "engine.h"
#include "lisanative.h"
#include "cabinnative.h"
#include "common/debug.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaLegs(){
 const auto fail=[&](const char*s){warning("HD Lisa legs detail: %s; %s",s,_status.c_str());_status=s;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=_focusPaused=_gameMenuOpen=false;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();const Math::Vector3d feet(-25,0,-609.5f),position(14.3f,0,-561);
  if(!loadRoom(3,0x14,&feet,14,1.39626348f)||!createLisaModel(0,position,-1.6231563f,2,0x11))return fail("Actual main model/1570 resources did not bind");
  auto actor=_lisaNative[0];auto*leg=actor->legs();
  if(!leg||leg->graph().nodes.size()!=6||leg->graph().solvers.size()!=2||leg->graph().controller1570!=leg||leg->graph().model!=&leg->physical()||leg->graph().passes!=1)return fail("Actual1570 graph registration is missing or detached from the live model");
  for(uint i=0;i<2;++i){uint count=0;for(const auto&list:leg->graph().registered)for(uint node:list)count+=leg->graph().nodes[node].leg==i;if(count!=3)return fail("An original leg joint was omitted from registration");}
  //94 itself tails7FDEF0. A previous-point snapshot alone is too early
  //for48's1570 callback: reject it without advancing this actual leg owner.
  auto early=actor->motion();const auto earlyEpoch=leg->preparedEpoch(),earlyPasses=leg->passes();
  if(!beginCabinMotionFrame(early,1,_status)||!maintainCabinMotionFrame(_lisaResources->assets,early,_status)||!snapshotCabinMotionPrevious(early,_status))return false;
  if(actor->_legs->prepareFrame48(early,_status)||leg->preparedEpoch()!=earlyEpoch||leg->passes()!=earlyPasses)return fail("1570 admitted48 before94's model sample/clock tail");_status.clear();
  const auto bag=_progress.inventory;const auto flags=_progress.campaign;const auto rng=_campaignRandom;const uint hp=_progress.health;
  uint frames=0,motions=0,changed=0;
  // Actual source motion/frame assignments, not naturally selected main AI.
  // Every authored nonempty clip is reached at three frame checkpoints.
  for(uint clip=0;clip<_lisaResources->assets.lisaMotions.clips.size();++clip){
   const uint duration=_lisaResources->assets.lisaMotions.clips[clip].frames;if(!duration)continue;++motions;
   for(uint checkpoint=0;checkpoint<3;++checkpoint){
    const uint start=checkpoint==0?0:checkpoint==1?duration/2:duration-1;
    if(!actor->assign(clip,start,0x10,0))return fail("Actual motion/frame assignment refused before registered hierarchy");
    const auto clocks=actor->motion().clockSteps,passes=leg->passes();updateGameplayStep(33);const auto&m=actor->motion();const auto&p=leg->physical();const auto&g=leg->graph();
    if(m.frameOpen||m.clockSteps!=clocks+1||leg->passes()!=passes+1||g.completedEpoch!=m.updateEpoch||p.epoch!=m.updateEpoch||!m.currentWorldCache||m.currentWorldCache->epoch!=m.updateEpoch)return fail("Registered pose did not share the actual single model-clock epoch");
    for(uint b=0;b<p.bones.size();++b)if(memcmp(m.currentWorldCache->physicalJoints[b].words,p.bones[b].world.words,64))return fail("Collision/child bone cache lost the registered physical WORLD after body movement");
    for(const auto&solver:g.solvers)if(solver.solveEpoch!=m.updateEpoch)return fail("A registered source leg did not execute its actual solve");
    // Distinguish solved output from a merely ordinary pose published while
    // acknowledging IK. This comparison uses real current locals and root.
    auto ordinary=p;for(uint b=0;b<ordinary.bones.size();++b)if(!updateCabinBoneWorld(ordinary,b,kBoneWorld7C5100,CabinLegPoint(1,1,1,0),m.updateEpoch))return fail("Ordinary comparison hierarchy refused actual locals");
    for(uint b=0;b<p.bones.size();++b){const auto&render=m.published->worldJoints[b];float distance=0;for(uint k=0;k<3;++k)distance+=fabsf(render(k,3)-ordinary.bones[b].world.words[12+k]);changed+=distance>.001f;}
    ++frames;
   }
  }
  if(!motions||!frames||!changed)return fail("Actual registered source poses never differed from ordinary publication");
  const auto clocks=actor->motion().clockSteps,passes=leg->passes();const auto previous=actor->motion().previous;
  _inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;_focusPaused=true;updateLisaModels(100);_focusPaused=false;
  if(actor->motion().clockSteps!=clocks||leg->passes()!=passes)return fail("Paused registered legs advanced a model or solver frame");
  const auto prepared=leg->preparedEpoch(),preparedClock=leg->preparedClock();
  if(prepared!=actor->motion().updateEpoch||preparedClock!=clocks)return fail("1570 preparation did not follow the94 sampling/clock tail");
  if(!actor->assign(2,0,0x11,0)||!actor->place(position,Math::Vector3d(0,-1.6231563f,0))||leg->passes()!=passes+1||actor->motion().clockSteps!=clocks||actor->motion().previous!=previous)return fail("No-clock registered placement changed motion/history or skipped the real hierarchy");
  if(leg->preparedEpoch()!=prepared||leg->preparedClock()!=preparedClock||actor->_legs->prepareFrame48(actor->motion(),_status))return fail("Placement advanced leg weights or a closed model frame admitted repeated preparation");_status.clear();
  LisaActorState state;state.query=actor->life().query;LisaActorCall query(kLisaSetQuery);query.a=0x40;query.b=1;LisaActorReply reply;
  if(!actor->call(query,state,reply))return fail("Actual query40 controller disable refused");
  const uint64 solved=leg->graph().solvers[0].solveEpoch;const auto disabledPasses=leg->passes();updateGameplayStep(33);
  if(leg->passes()!=disabledPasses+1||leg->graph().solvers[0].profile.solverEnabled||leg->graph().solvers[1].profile.solverEnabled||leg->graph().solvers[0].solveEpoch!=solved)return fail("Query40 skipped the graph owner or failed to disable its real solver masks");
  query.b=0;if(!actor->call(query,state,reply))return fail("Actual leg-enable query handback refused");updateGameplayStep(33);
  if(!leg->graph().solvers[0].profile.solverEnabled||leg->graph().solvers[0].solveEpoch!=actor->motion().updateEpoch)return fail("Actual registered leg solver did not resume");
  if(_progress.health!=hp||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))||memcmp(rng.words,_campaignRandom.words,sizeof(rng.words))||_cabinNative->encounterReady())return fail("Registered leg model changed gameplay authority or fabricated complete encounter readiness");
  //Actual67FFF0 is removal, not destructor900210. Retain all current
  //physical model/solver data and the two mid/end registrations per leg.
  auto*mutableLeg=actor->_legs.get();const auto lifeFlags=actor->life().flags0C;const auto modelClock=actor->motion().clockSteps;const auto modelPose=actor->motion().published;const auto modelPrevious=actor->motion().previous;const auto legPasses=leg->passes();
  if(leg->controllerLife().parent1CD0!=actor.get()||leg->controllerLife().loaded1CD4!=2||!mutableLeg->removeVirtual3C()||leg->controllerLife().parent1CD0||(leg->controllerLife().flags0C&7)!=3||leg->controllerLife().loaded1CD4!=2)return fail("Actual1570 controller removal lost its retained life/parent fields");
  uint remaining=0;for(const auto&list:leg->graph().registered)for(uint node:list){++remaining;if(!leg->graph().nodes[node].joint)return fail("Controller removal retained a solver root registration");}
  if(remaining!=4||actor->life().flags0C!=lifeFlags||!actor->bound()||actor->motion().clockSteps!=modelClock||actor->motion().published!=modelPose||actor->motion().previous!=modelPrevious||leg->passes()!=legPasses)return fail("Controller removal destroyed mid/end/model/parent actor or advanced a clock");
  if(!leg->postVirtual28()||!leg->postVirtual28()||leg->passes()!=legPasses||actor->motion().clockSteps!=modelClock)return fail("Retained1570 post advanced a removed controller or refused cleared parent");
  const auto identity=actor->life().handle;if(!actor->retire()||actor->legs()||_nativeActorLives.resolve4EC610(identity).life)return fail("Source retirement retained a live registered leg controller");
  debug("HD Lisa legs: character%u actual two resources/six registrations, %u clips/%u native frame checkpoints, %u changed solved joints, physics/render caches, pause/no-clock/query40, root-only controller removal/retained post and hard retirement PASS",character,motions,frames,changed);
 }
 _status.clear();debug("HD Lisa legs: PASS live registered main1570 hierarchy for C/J; explicit motion-frame checkpoints, full main AI/chain/player reset/ordinary encounter remain incomplete");return true;
}
} }
