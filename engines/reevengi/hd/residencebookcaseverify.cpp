/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "residencebookcase.h"
#include "lisabodyqueries.h"
#include "playerscript.h"
#include "cabinplayercontrol.h"
#include "nativeplayerpush.h"
#include "residenceshelf.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyResidenceBookcaseModels(){
 const auto fail=[&](const char*m){warning("HD Residence bookcase detail: %s",_status.c_str());_status=m;return false;};
 const auto capture=[&](uint ch,const char*suffix){if(!ConfMan.hasKey("hd_transition_capture"))return true;const auto name=Common::String::format("residence-books-%u-%s.png",ch,suffix);Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());return out&&Image::writePNG(*out,_scene);};
 for(uint ch=0;ch<2;++ch){
  if(ch)_progress.startJill();else _progress.startChris();_automaticCamera=false;
  const Math::Vector3d hall(1278.5931396484375f,1.8224760293960571f,-843.0131225585938f);
  if(!loadRoom(4,5,&hall,5))return fail("Bookcase model fixture cannot load authored hall arrival");
  const RoomDoor*entry=nullptr;for(const auto&door:_doors)if(door.stage==4&&door.room==6){entry=&door;break;}
  if(!entry)return fail("Bookcase model fixture has no original room006 doorway");const auto arrival=*entry;
  if(!loadRoom(4,6,&arrival.destination,4,arrival.yaw))return fail("Bookcase model fixture cannot load actual room/cut4");
  //Isolated source-component fixtures construct their own actors; retire the
  //normal room owner explicitly, without changing the production load path.
  _residenceShelf.reset();if(!clearResidenceBookcases())return false;
  if(!_roomCollision||(_roomCollision->auxiliary.empty()&&(!bindRoomAuxiliaryCollision(_file,_archive,"room\\sbc\\st04\\r406\\r4061_ob",1,0x20,*_roomCollision,_status)||
   !bindRoomAuxiliaryCollision(_file,_archive,"room\\sbc\\st04\\r406\\r4062_pl",2,2,*_roomCollision,_status))))return fail("Residence original auxiliary barriers could not bind");
  const auto auxiliary=_roomCollision->auxiliary;
  if(auxiliary.size()!=2||auxiliary[0]->collision.mesh.triangles.size()!=8||auxiliary[1]->collision.mesh.triangles.size()!=8)return fail("Residence auxiliary SBC ownership differs from original room resources");
  const auto ownedResource=&auxiliary[0]->collision;const uint proxy=auxiliary[0]->proxy;
  const auto proxiesBefore=_roomCollision->registry.proxies.size();
  if(bindRoomAuxiliaryCollision(_file,_archive,auxiliary[0]->resource,3,1,*_roomCollision,_status)||bindRoomAuxiliaryCollision(_file,_archive,"missing",1,1,*_roomCollision,_status)||
   bindRoomAuxiliaryCollision(_file,_archive,"missing",3,1,*_roomCollision,_status)||_roomCollision->registry.proxies.size()!=proxiesBefore||_roomCollision->registry.proxies[proxy].resource!=ownedResource)return fail("Duplicate/missing auxiliary resource replaced a live collision owner");
  _status.clear();CollisionLineSceneNotification notification;notification.bound=true;
  //Query the actual1_ob face through the original broad/narrow/publication
  //pipeline. The mask's complement bit is significant:800 excludes that
  //barrier,200 accepts it. This is not a render-mesh ray or a clear fallback.
  uint auxiliaryHits=0;
  for(const auto&t:ownedResource->mesh.triangles){
   const auto center=(ownedResource->mesh.vertices[t.vertex[0]]+ownedResource->mesh.vertices[t.vertex[1]]+ownedResource->mesh.vertices[t.vertex[2]])/3;
   for(int side:{-1,1}){const auto a=center+t.surfaceNormal*(50*side),b=center-t.surfaceNormal*(50*side);CollisionExtendedQuery p;p.filter.options=15;p.filter.groupMask=0x20;p.filter.bucketMask=1;p.filter.triangleMask=0x200;
    CollisionSceneSegmentResult accepted,excluded;
    if(!queryCollisionSceneSegment(_roomCollision->lineScene,p,notification,sourceCollisionLineConfig(),a,b,nullptr,nullptr,accepted))return fail("Actual auxiliary SBC traversal refused");
    p.filter.triangleMask=0x800;
    if(!queryCollisionSceneSegment(_roomCollision->lineScene,p,notification,sourceCollisionLineConfig(),a,b,nullptr,nullptr,excluded)||excluded.classification)return fail("Auxiliary SBC lost the original complement attribute filter");
    if(accepted.classification)++auxiliaryHits;
   }
  }
  if(!auxiliaryHits)return fail("Original Residence auxiliary barrier was never reached through its live proxy");
  _showPlayer=false;draw();Graphics::Surface background;background.copyFrom(_scene);
  const auto bag=_progress.inventory;const auto flags=_progress.campaign;const auto random=_campaignRandom;const uint hp=_progress.health;const uint freeBefore=_nativeActorLives.freeCount();
  const Math::Vector3d initial[]={Math::Vector3d(89.83300018310547f,0,-244.531005859375f),Math::Vector3d(240.8090057373047f,0,-243.97000122070312f)};
  CabinNativeHandle handles[2];
  for(uint i=0;i<2;++i){
   Common::SharedPtr<ResidenceBookcase> book(new ResidenceBookcase(_nativeActorLives,_nativeActorSerial));
   if(!book->construct(0x3a+i,0x13,initial[i],_status)||!book->create(_file,_archive,_status)||!book->ready())return fail("Actual original bookcase factory/model/body could not initialize");
   _residenceBookcases[i]=book;handles[i]=book->life().handle;
   const auto live=_nativeActorLives.resolve4EC610(handles[i]);
   if(live.life!=&book->life()||live.owner!=book.get()||book->life().category()!=5||book->life().executionGroup()!=19||book->life().query!=0x2af||book->vertices().empty()||book->physicalJoints().empty()||book->asset().textures.empty())return fail("Actual bookcase model/material/physical lifetime is incomplete");
   const auto body=book->sceneBody();const auto pair=book->pairBody(initial[i]);const auto route=book->routeBody();
   if(!body.bound||body.shapeFlags!=3||body.profile.filter.triangleMask!=0x800||body.profile.filter.groupMask!=1||pair.body.root.flags!=3||pair.body.root.bone||pair.identityLow!=handles[i].low||pair.identityHigh!=handles[i].high||route.trig!=kSourceModernPacked)return fail("Bookcase body/profile/identity differs from its actual source constructor");
   bool hit=false;Math::Vector3d point;
   const auto center=initial[i]+book->box().center;
   if(!queryRouteActorBox(route,center+Math::Vector3d(0,0,100),center-Math::Vector3d(0,0,100),hit,point)||!hit)return fail("Actual bookcase box cannot be reached by the source hand-ray query");
  }
  if(_nativeActorLives.freeCount()+2!=freeBefore)return fail("Bookcase model creation did not retain exactly two actual registrations");
  //Actual category3..6 body stage includes the current registered player.
  //Unknown or unregistered actors are never treated as an empty list.
  const auto finishFrame=[&](ResidenceBookcase&book){
   if(!book.publishBodyFrameModel(_status))return false;
   if(!resolveResidenceBookcaseBodies(book))return false;
   bool scene=false;if(!book.bodyFrameSceneRequired(scene,_status))return false;
   uint32 result=0;if(scene&&!book.resolveScene(*_roomCollision,result,_status))return false;
   return book.finishBodyFrame(_status);
  };
  draw();uint visible=0,lit=0;for(int y=0;y<_scene.h;++y)for(int x=0;x<_scene.w;++x){const uint32 pixel=READ_UINT32(_scene.getBasePtr(x,y));if(pixel==READ_UINT32(background.getBasePtr(x,y)))continue;++visible;byte r,g,b;_scene.format.colorToRGB(pixel,r,g,b);if(MAX(r,MAX(g,b))>12)++lit;}background.free();
  if(visible<500||lit<100||!capture(ch,"initial"))return fail("Actual bookcase models/room lighting are absent from the authored Residence view");
  //Actual model/body fixtures, not puzzle completion: the second book cannot
  //slide through the first. Each source root/controller/model frame finishes
  //before the independent46DB30 physical correction through681070.
  const auto second=_residenceBookcases[1];uint pairHits=0;
  for(uint frame=0;frame<24;++frame){
   MovableControllerPreparation prepared;
   if(!second->beginBodyFrame(_status)||!second->prepareController(prepared,_status)||!finishFrame(*second)||!second->move681070(Math::Vector3d(-2,0,0),false,_status))return fail("Bookcase pair fixture could not prepare/move the actual root");
   uint32 hit=0;if(!second->resolveBookPair(*_residenceBookcases[0],hit,_status))return fail("Actual bookcase pair collision refused");pairHits+=hit;
   if(!second->publishWorld(_status))return fail("Bookcase pair correction did not publish its actual model");
  }
  bool overlap=false;if(!pairHits||!intersectOriginalMovableBoxes(second->geometry(),_residenceBookcases[0]->geometry(),overlap)||overlap||second->controller().position.x()<220)return fail("Second bookcase passed through the first actual source box");
  if(!second->move681070(initial[1]-second->controller().position,false,_status)||!second->publishWorld(_status))return fail("Bookcase collision fixture could not return its model to its starting position");
  //Normal-input physical contact fixture. This is an explicit starting pose,
  //not an earned room route. The actual gait keeps running when the dynamic
  //pair backs the player out: the controller must remain walking for68D500.
  _playerPosition=Math::Vector3d(103.5f,0,-140);_playerYaw=3.1415927410125732f;_motionBlend=LocomotionBlend();_automaticMotion=_animate=true;_running=false;
  if(!updatePose())return fail("Bookcase player contact fixture lacks its real normal pose");
  _keys[0]=true;uint playerContacts=0;
  for(uint frame=0;frame<60;++frame){
   if(!prepareResidenceBookcasePlayer())return fail("Actual player prephysics center did not publish");updatePlayer(33);const auto before=_playerPosition;
   bool corrected=false;if(!resolveResidenceBookcasePlayer(corrected))return fail("Actual normal-player/bookcase pair refused");
   if(_nativePlayer.pairContact11B0){
    ++playerContacts;
    if(_nativePlayer.pairLow11B4!=handles[0].low||_nativePlayer.pairHigh11B8!=handles[0].high||_nativePlayer.primary1430!=1||_nativePlayer.action1434!=1||!corrected||_playerPosition==before)return fail("Actual book contact lost its live identity or walking controller");
   }
  }
  if(playerContacts<10)return fail("Actual normal walking never made sustained bookcase contact");
  //The next actual gait step enters the box; adopt that CURRENT physical
  //publication before its correction. Direct control must translate physical
  //joints/skin without reapplying a blend, ticking, or rewriting actorB0/old pose.
  if(!prepareResidenceBookcasePlayer())return false;updatePlayer(33);
  if(!assignPlayerControlledMotion(4,0,2,5)||!_playerScript)return fail("Actual contact could not hand off its current player pose");
  const auto physicalBefore=_playerScript->motion;const auto correctionStart=_playerPosition;bool corrected=false;
  if(!resolveResidenceBookcasePlayer(corrected)||!corrected||!_nativePlayer.pairContact11B0)return fail("Direct-control player did not retain actual book contact");
  const auto correction=_playerPosition-correctionStart;const auto&physicalAfter=_playerScript->motion;
  if(physicalAfter.clockSteps!=physicalBefore.clockSteps||physicalAfter.updateEpoch!=physicalBefore.updateEpoch||physicalAfter.worldEpoch!=physicalBefore.worldEpoch||physicalAfter.snapshotEpoch!=physicalBefore.snapshotEpoch||physicalAfter.controller.frame!=physicalBefore.controller.frame||memcmp(physicalAfter.currentWorldCache->root.words,physicalBefore.currentWorldCache->root.words,sizeof(physicalAfter.currentWorldCache->root.words))||physicalAfter.previous.get()!=physicalBefore.previous.get()||physicalAfter.actor.position!=_playerPosition||physicalAfter.published->actorWorld!=physicalBefore.published->actorWorld||physicalAfter.published->modelJoints!=physicalBefore.published->modelJoints)return fail("Player book correction rewrote source root/previous/local caches or advanced its clock");
  for(uint b=0;b<physicalBefore.published->worldJoints.size();++b)if((physicalAfter.published->worldJoints[b].getPosition()-physicalBefore.published->worldJoints[b].getPosition()-correction).length()>.001f)return fail("Direct-control book correction left a physical player joint behind");
  for(uint v=0;v<physicalBefore.published->worldVertices.size();++v)if((physicalAfter.published->worldVertices[v]-physicalBefore.published->worldVertices[v]-correction).length()>.001f)return fail("Direct-control book correction left the visible player skin behind");
  _showPlayer=true;draw();if(!capture(ch,"player-contact"))return false;_showPlayer=false;
  _keys[0]=false;if(!releasePlayerScript())return fail("Book contact fixture could not return to native normal control");
  //Actual current contact ->6A5340 ->action7phase0. The normal physical
  //nodes have already been backed out by681070, while actorB0 still belongs
  //to the preceding model publication. Preserve BOTH through the handoff.
  _keys[0]=true;
  for(uint tick=0;tick<60;++tick){if(!prepareResidenceBookcasePlayer())return false;updatePlayer(33);bool moved=false;if(!resolveResidenceBookcasePlayer(moved))return false;}
  class Books:public PlayerPushAnchorHost {
   ProbeEngine&e;PlayerPushAnchorTarget targets[2];
  public:
   explicit Books(ProbeEngine&engine):e(engine){}
   bool resolvePushTarget(uint32 low,uint32 high,PlayerPushAnchorTarget*&out)override{
    CabinNativeHandle h;h.low=low;h.high=high;const auto live=e._nativeActorLives.resolve4EC610(h);out=nullptr;if(!live.life)return true;
    for(uint i=0;i<2;++i){const auto&b=e._residenceBookcases[i];if(b&&b->ready()&&live.owner==b.get()&&live.life==&b->life()){targets[i]=b->anchorBody();out=&targets[i];return true;}}return false;
   }
   bool pushTargetYaw(const PlayerPushAnchorTarget&t,float&yaw)override{for(const auto&b:e._residenceBookcases)if(b&&b->ready()&&t.actor==b.get()){yaw=b->euler().y();return true;}return false;}
   bool pushTargetSinCos(float yaw,float&s,float&c)override{SourceBodyTrig trig;if(!sourceEulerBodyTrig(Math::Vector3d(0,0,yaw),kSourceModernPacked,trig,e._status))return false;s=trig.z[0];c=trig.z[1];return true;}
   bool beginPushAnchorFilter()override{return false;}
   bool pushAnchorSphere(const Math::Vector3d&,bool&)override{return false;}
   bool pushAnchorBlocked(PlayerPushState&)override{return false;}
   bool endPushAnchorFilter()override{return false;}
  }anchor(*this);
  const auto normalWorld=_nativePlayer.normalPhysical;const auto beforePushHome=_nativePlayer.home10C0;const uint32 beforePushDirty=_nativePlayer.bodyFlags1440;
  const uint direction=_nativePlayer.pairContact11B0,axis=direction==1||direction==3?0:2;
  if(!normalWorld||!direction||fabsf(normalWorld->root.words[12+axis]-_playerPosition.getData()[axis])<.0001f)return fail("Book push-start fixture did not retain an actual lagging actorB0 after normal contact");
  NativePlayerPush pushing(*this,anchor);
  if(!pushing.request(direction,_nativePlayer.pairLow11B4,_nativePlayer.pairHigh11B8)||!pushing.update(.99f,1)||!_playerScript||_playerScript->motion.clockSteps)return fail("Actual book contact did not enter current-player push phase0 without a clock");
  const auto&start=_playerScript->motion;
  if(start.currentWorldCache->physicalJoints.size()!=normalWorld->physicalJoints.size()||memcmp(start.currentWorldCache->root.words,normalWorld->root.words,sizeof(normalWorld->root.words))||_nativePlayer.home10C0!=beforePushHome||_nativePlayer.bodyFlags1440!=beforePushDirty||fabsf(pushing.state().position.getData()[axis]-normalWorld->root.words[12+axis])>.001f)return fail("Push phase0 reconstructed actorB0 from corrected root or rewrote its body history");
  for(uint b=0;b<normalWorld->physicalJoints.size();++b)if(memcmp(start.currentWorldCache->physicalJoints[b].words,normalWorld->physicalJoints[b].words,sizeof(normalWorld->root.words)))return fail("Push phase0 replaced actual corrected physical nodes with a resampled/reconstructed pose");
  _keys[0]=false;if(!pushing.release())return false;
  for(uint tick=0;pushing.active()&&tick<200;++tick){
   if(!prepareResidenceBookcasePlayer()||!pushing.update(.99f,0))return false;updatePlayer(33);bool moved=false;if(!resolveResidenceBookcasePlayer(moved))return false;
  }
  if(pushing.active()||pushing.failed()||playerScriptOwned())return fail("Actual book push-start fixture failed its source stop/normal handback");
  const auto first=_residenceBookcases[0];const auto beforeJoints=first->physicalJoints();const auto beforeVertices=first->vertices();const auto beforeRoot=first->controller().position;
  // Explicit movement primitive fixture, NOT a player-push/room-solution test.
  // Move the actual model/cache/root through681070; no puzzle bits are set.
  const Math::Vector3d delta(5.611000061035156f,0,-90.80300903320312f);
  if(!first->move681070(delta,false,_status)||first->controller().position!=beforeRoot+delta||first->home()!=first->controller().position||!(first->flags1440()&0x40))return fail("Bookcase movement failed actor/root/home/dirty publication");
  for(uint b=0;b<beforeJoints.size();++b)if((first->physicalJoints()[b].getPosition()-beforeJoints[b].getPosition()-delta).length()>.0001f)return fail("Bookcase movement left a current physical bone behind");
  for(uint v=0;v<beforeVertices.size();++v)if((first->vertices()[v]-beforeVertices[v]-delta).length()>.002f)return fail("Bookcase physical-cache movement left rendered skin behind");
  const auto moved=first->vertices();if(!first->publishWorld(_status))return fail("Actual unanimated bookcase world/bounds publication refused");
  for(uint v=0;v<moved.size();++v)if((first->vertices()[v]-moved[v]).length()>.002f)return fail("Bookcase world publication applied its movement twice");
  draw();if(!capture(ch,"first-moved"))return false;
  uint wallHits=0;
  for(uint frame=0;frame<24;++frame){
   MovableControllerPreparation prepared;
   if(!first->beginBodyFrame(_status)||!first->prepareController(prepared,_status)||!finishFrame(*first)||!first->move681070(Math::Vector3d(0,0,-2),false,_status))return fail("Bookcase wall fixture could not prepare/move the actual root");
   uint32 hit=0;if(!first->resolveScene(*_roomCollision,hit,_status))return fail("Actual bookcase twelve-ray scene collision refused");wallHits+=hit;
   if(!first->publishWorld(_status))return fail("Bookcase scene correction lost the actual physical model");
  }
  if(!wallHits||first->controller().position.z()<-350)return fail("Bookcase passed through the actual original room wall");
  //Settle the preceding independent physics correction. Deferred movement is
  //consumed BEFORE68DEC0, which still reads the PRECEDING1480 snapshot.
  MovableControllerPreparation settled;
  if(!second->beginBodyFrame(_status)||!second->prepareController(settled,_status)||!finishFrame(*second))return false;
  const auto deferredStart=second->controller().position;const auto deferredJoints=second->physicalJoints();const Math::Vector3d pending(.75f,0,0);
  if(!second->defer6811C0(pending,_status)||second->controller().position!=deferredStart||second->physicalJoints()!=deferredJoints||!second->beginBodyFrame(_status)||second->controller().position!=deferredStart+pending||second->pendingDisplacement()!=Math::Vector3d())return fail("Bookcase deferred body movement lost its real phase ownership");
  MovableControllerPreparation prepared;
  if(!second->prepareController(prepared,_status)||prepared.queryPreviousPosition!=deferredStart||!(second->controller().flags&0x100)||second->previousRoot()!=deferredStart||!finishFrame(*second)||second->snapshot1480()!=deferredStart+pending)return fail("Bookcase controller lost the preceding1480 snapshot before the outer frame saved the new root");
  if(!second->beginBodyFrame(_status)||!second->prepareController(prepared,_status)||second->controller().position!=deferredStart+pending||(second->controller().flags&0x100)||!finishFrame(*second))return fail("Bookcase applied a deferred correction twice");
  if(_progress.health!=hp||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(flags.words,_progress.campaign.words,sizeof(flags.words))||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Bookcase actor/model fixture changed campaign resources or puzzle flags");
  const RoomDoor exit=_doors[0];
  if(!loadRoom(exit.stage,exit.room,&exit.destination,exit.cut,exit.yaw))return fail("Bookcase actors could not retire on an actual room change");
  if(_residenceBookcases[0]||_residenceBookcases[1]||_nativeActorLives.resolve4EC610(handles[0]).life||_nativeActorLives.resolve4EC610(handles[1]).life||first->ready())return fail("Room change retained an old bookcase model/contact generation");
  _showPlayer=true;
  debug("HD Residence bookcase: character%u original models/lifetimes/light, actual auxiliary barriers%u, bookpair%u, roomwall%u and player%u contacts, normal/direct currentphysical movement, body/deferred phases and roomretirement PASS; physical primitive fixtures, no puzzle/route completion",ch,auxiliaryHits,pairHits,wallHits,playerContacts);
 }
 return true;
}
} }
