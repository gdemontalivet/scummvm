/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "lisanative.h"
#include "cabinnative.h"
#include "sourceeuler.h"
#include "sourceworld.h"
#include "common/debug.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLisaNative(){
 const auto fail=[&](const char*message){warning("HD Lisa native detail: %s",_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);_wide=false;_paused=false;_focusPaused=false;_gameMenuOpen=false;
 for(uint character=0;character<2;++character){
  if(character)_progress.startJill();else _progress.startChris();const Math::Vector3d spawn(-25,0,-609.5f),lisa(14.3f,0,-561);
  if(!loadRoom(3,0x14,&spawn,14,1.39626348f)||!_cabinNative)return fail("Live Lisa model has no current Cabin room");
  const auto flags=_progress.campaign;const auto bag=_progress.inventory;const uint hp=_progress.health;const auto rng=_campaignRandom;
  if(!createLisaModel(0,lisa,-1.6231563f,0xc,0)||!lisaModelsPresent()||!_lisaNative[0])return fail("Original em0a model/bounds/skin/physical body could not create");
  auto actor=_lisaNative[0];const auto initial=actor->motion().published;
  if(initial->worldVertices.size()!=_lisaResources->assets.lisa.mesh.vertices.size()||initial->worldJoints.size()!=27||actor->motion().previousParts.size()!=4)return fail("Actual Lisa model/physical bone/previous-part owners differ");
  if(createLisaModel(0,lisa,0,0,0)||createLisaModel(2,lisa,0,0,0))return fail("Native Lisa model slot ownership was replaced");
  //20's prelude uses actual current joint0 and route fields before the
  //partial model owner. Suppressed callbacks and reached missing effect
  //owners must not invent a pose, route reset, model clock or lookup miss.
  const auto globals=_nativeControl;const auto oldRoute=actor->_route;
  for(uint which=0;which<2;++which){
   auto&word=which?_nativeControl.word34:_nativeControl.word30;word|=2;
   const auto oldFrame=actor->_frame20;const auto oldClock=actor->motion().clockSteps;const auto oldPose=actor->motion().published;
   actor->_route.flags=2;actor->_route.cached=true;
   bool failed=true;if(actor->advance(33,&failed)||failed||actor->motion().clockSteps!=oldClock||actor->motion().published!=oldPose||actor->_frame20.anchor1670!=oldFrame.anchor1670||actor->_route.flags!=2||!actor->_route.cached)return fail("Suppressed20 entered actor/model owners");
   _nativeControl=globals;
  }
  actor->_removal.effects1610[0].low=5;const auto effectClock=actor->motion().clockSteps;const auto effectPose=actor->motion().published;
  bool effectFailed=false;if(actor->advance(33,&effectFailed)||!effectFailed||actor->motion().clockSteps!=effectClock||actor->motion().published!=effectPose||actor->_removal.effects1610[0].low!=5)return fail("Unbound reached4D6AF0 manager became an absent effect");actor->_removal.effects1610[0]=SourceEffectHandle();_status.clear();
  for(byte routeFlag:{byte(1),byte(2)}){
   actor->_route.flags=routeFlag;actor->_route.cached=true;Math::Matrix4 anchor;if(!actor->worldJoint(0,false,anchor))return false;const auto oldClock=actor->motion().clockSteps;
   if(!actor->advance(33)||actor->motion().clockSteps!=oldClock+1||actor->_frame20.anchor1670!=anchor.getPosition()||actor->_frame20.anchorW167C||actor->_route.flags||actor->_route.cached!=bool(routeFlag&1))return fail("Actual20 root snapshot or5726E0 route prefix duplicated clocks or used another pose");
  }
  actor->_route=oldRoute;
  const auto clock=actor->motion().clockSteps;const auto pose=actor->motion().published;
  _focusPaused=true;updateLisaModels(100);_focusPaused=false;_inventoryOpen=true;updateLisaModels(100);_inventoryOpen=false;updateLisaModels(0);
  if(actor->motion().clockSteps!=clock||actor->motion().published!=pose)return fail("Paused/zero-time native Lisa model advanced");
  LisaActorState state;LisaActorReply out;LisaActorCall request(kLisaMotionAssign);request.a=2;request.c=0x11;
  if(!actor->call(request,state,out)||state.motionA!=2||state.motionFrame!=0||actor->motion().clockSteps!=clock)return fail("Actual Lisa motion assignment failed to publish its wrapper fields without a model tick");
  for(uint tick=0;tick<30;++tick)if(!updateGameplayStep(33))return fail("Native Lisa frame/model/ground publication refused");
  if(actor->motion().clockSteps!=clock+30||actor->motion().published==pose)return fail("Native Lisa model has a duplicated or absent clock");
  Math::Matrix4 previousBefore,currentBefore,previousAfter,currentAfter;
  if(!actor->worldJoint(8,true,previousBefore)||!actor->worldJoint(8,false,currentBefore))return fail("Native Lisa current/previous physical world cache absent");
  const auto beforeClock=actor->motion().clockSteps;const auto moved=actor->position()+Math::Vector3d(17,0,-9);
  if(!actor->place(moved,Math::Vector3d(0,-1.6231563f,0))||!actor->worldJoint(8,true,previousAfter)||previousAfter!=previousBefore||actor->motion().clockSteps!=beforeClock||!actor->worldJoint(8,false,currentAfter)||(currentAfter.getPosition()-currentBefore.getPosition()-Math::Vector3d(17,0,-9)).length()>.01f)return fail("Lisa placement changed the old physical pose or added a model clock");
  // Query actual source floor service at this real actor, retaining the real
  // no-floor sentinel only for a genuine query miss.
  state.position=actor->position();state.yaw=-1.6231563f;state.query=0x3f;
  request=LisaActorCall(kLisaFloorHeight);request.p=actor->position();
  float expectedFloor;if(!floorHeight(_collisionMesh,request.p.x(),request.p.z(),request.p.y()+50,1000,1000,expectedFloor)||!actor->call(request,state,out)||out.x==-10000||fabsf(out.x-expectedFloor)>.1f)return fail("Lisa floor service did not use the actual room floor");
  // Find an actual vertical SBC face and cross it from the retained room
  // registry. This negative case prevents a no-hit/free-movement adapter
  // from satisfying the room-body integration check.
  bool wall=false;
  auto wallProfile=actor->body().profile;wallProfile.filter.triangleMask|=0x6000;
  for(const auto&face:_roomCollision->resources[0].mesh.triangles){
   if(wall)break;const auto&mesh=_roomCollision->resources[0].mesh;
   const auto a=mesh.vertices[face.vertex[0]],b=mesh.vertices[face.vertex[1]],c=mesh.vertices[face.vertex[2]];
   auto normal=Math::Vector3d::crossProduct(b-a,c-a);if(normal.length()<.01f)continue;normal.normalize();if(fabsf(normal.y())>.2f)continue;
   const auto center=(a+b+c)/3.f;
   for(float side:{1.f,-1.f}){
    const auto from=center+normal*(100.f*side),to=center-normal*(10.f*side);
    bool hit=false;Math::Vector3d point,n,resolved;
    if(!actor->segment(wallProfile,from,to,hit,point,n)||!actor->sphere(wallProfile,from,to,35,resolved))return fail("Live Lisa room wall query has an unbound scene worker");
    if(hit&&(resolved-to).length()>1.f){wall=true;break;}
   }
  }
  if(!wall)return fail("Live Lisa sphere crossed every actual room wall without correction");
  request=LisaActorCall(kLisaMotionAdvance);if(!actor->call(request,state,out)||state.motionDuration<=0||actor->motion().clockSteps!=beforeClock)return fail("Source Lisa completion getter substituted a clock or absent clip duration");
  request=LisaActorCall(kLisaBonePrevious);request.a=8;
  if(!actor->call(request,state,out)||out.p!=cabinMotionPreviousPartPoint(actor->motion(),8))return fail("Source5E2550 did not resolve the registered physical previous-part owner");
  request=LisaActorCall(kLisaMotionWindow);request.a=1;if(!actor->call(request,state,out))return fail("Source Lisa marker window has no runtime owner");
  // Actual78DF50 does not sample/repose current or previous model nodes.
  // Exercise nonzero pitch/roll as well as yaw on the real native actor.
  if(!actor->place(actor->position(),Math::Vector3d(.2f,-1.6231563f,-.3f))||!actor->worldJoint(8,false,currentBefore)||!actor->worldJoint(8,true,previousBefore))return false;
  const auto yawPose=actor->motion().published;const auto yawClock=actor->motion().clockSteps;const auto yawPosition=actor->position();Math::Vector3d oldAngles,newAngles;
  if(!sourceEuler78D2B0(kSourceActorConstructorOrder38,actor->motion().actor.rotation,oldAngles,_status))return false;
  request=LisaActorCall(kLisaSetYaw);request.sourceAddress=0x78df50;request.x=.75f;
  if(!actor->call(request,state,out)||!sourceEuler78D2B0(kSourceActorConstructorOrder38,actor->motion().actor.rotation,newAngles,_status)||fabsf(newAngles.x()-oldAngles.x())>.00001f||fabsf(newAngles.z()-oldAngles.z())>.00001f||fabsf(newAngles.y()-.75f)>.00001f||actor->position()!=yawPosition||actor->motion().published!=yawPose||actor->motion().clockSteps!=yawClock||!actor->worldJoint(8,false,currentAfter)||currentAfter!=currentBefore||!actor->worldJoint(8,true,previousAfter)||previousAfter!=previousBefore)return fail("Source yaw setter changed physical pitch/roll, position, bone caches or model clocks");
  if(!actor->advance(33)||actor->motion().clockSteps!=yawClock+1||actor->motion().published==yawPose||!actor->worldJoint(-1,false,currentAfter))return fail("Later model stage did not publish the pending physical yaw exactly once");
  SourceActorWorldState expected;memcpy(expected.quaternion,actor->motion().actor.rotation.getData(),16);
  if(!sourceLocalMatrix78DFE0(expected,_status))return false;
  for(uint row=0;row<3;++row)for(uint col=0;col<3;++col)if(fabsf(currentAfter(row,col)-expected.local.words[col*4+row])>.00001f)return fail("Later model world cache did not use the actual pending quaternion");
  LisaActorState incomplete;
  if(initializeLisaActor(incomplete,0x314,0,1,1,actor->position(),state.yaw,actor.get())||incomplete.initialized||_cabinNative->encounterReady())return fail("Incomplete full source initialization was treated as a live source enemy");
  if(!actor->place(lisa,Math::Vector3d(0,-1.6231563f,0))||!loadBackground(14))return fail("Original Lisa final camera placement failed");
  request=LisaActorCall(kLisaSetQuery);request.a=0x10;request.b=0;if(!actor->call(request,state,out))return false;_showPlayer=false;draw();Graphics::Surface empty;empty.copyFrom(_scene);
  request.b=1;if(!actor->call(request,state,out))return false;draw();uint visible=0;
  for(int y=0;y<_scene.h;++y)for(int x=0;x<_scene.w;++x)visible+=READ_UINT32(_scene.getBasePtr(x,y))!=READ_UINT32(empty.getBasePtr(x,y));empty.free();_showPlayer=true;
  if(visible<100)return fail("Engine-owned Lisa did not draw into the actual room/camera/depth buffer");
  draw();if(ConfMan.hasKey("hd_transition_capture")){const auto name=Common::String::format("lisa-native-%u.png",character);Common::ScopedPtr<Common::WriteStream> file(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());if(!file||!Image::writePNG(*file,_scene))return fail("Native Lisa room capture could not save");}
  ProgressState saved;if(writeProgress(_progress,"lisa-model-incomplete-must-refuse",saved))return fail("Incomplete Lisa model state entered a user-compatible save");
  if(!createLisaModel(1,Math::Vector3d(307,0,-382),-2.25147f,2,0x11)||_lisaNative[0].get()==_lisaNative[1].get())return fail("Second actual Lisa model instance failed to acquire independent control/pose state");
  const auto secondClock=_lisaNative[1]->motion().clockSteps;if(!updateLisaModels(33)||_lisaNative[1]->motion().clockSteps!=secondClock+1)return fail("Second Lisa instance did not advance exactly once");
  if(_progress.health!=hp||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(rng.words,_campaignRandom.words,sizeof(rng.words)))return fail("Model/body services changed HP, quest, inventory or source AI random sequence");
  const auto exit=_doors[0];if(!loadRoom(exit.stage,exit.room,&exit.destination,exit.cut,exit.yaw)||lisaModelsPresent()||actor->worldJoint(0,false,currentAfter))return fail("Room teardown retained a live Lisa model/geometry owner");
  debug("HD Lisa native: character%u actual Engine model/render/ground, source model clocks, quaternion-only yaw with deferred current/previous caches and no-clock placement, two independent room slots, pause/save/lifetime conservation PASS",character);
 }
 debug("HD Lisa native: PASS two current Engine profiles. Main model/body/primitive and registered leg bridge; this mode does not cover the complete main AI/chain/reset/ordinary encounter");_status.clear();return true;
}
} }
