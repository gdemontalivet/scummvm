/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/yawncontact.h"
#include "engines/reevengi/hd/yawnweaponframe.h"
#include "engines/reevengi/hd/playerhitingress.h"
#include "engines/reevengi/hd/collisionlinequery.h"
#include "engines/reevengi/hd/collisionlinescene.h"
#include "engines/reevengi/hd/collisionlinescenepublish.h"
#include "common/debug.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
// Actual bound room scene with474b40's group1/mask100, all scene stages and
// selected publication. Installed extra-family absence is independently
// audited by the room loader; a missing reached owner still refuses.
// A separate forced-blocked gate explicitly tests rejection without geometry.
class ContactVerifyRay:public PlayerContactCollision {
public:
 mutable uint calls=0,sceneQueries=0;mutable Math::Vector3d from,to;
 const RoomCollisionScene *scene=nullptr;
 bool blocked=false;
 bool obstructed(const Math::Vector3d &a,const Math::Vector3d &b,bool &hit) const override {
  ++calls;from=a;to=b;if(blocked){hit=true;return true;}
  if(!scene)return false;
  CollisionExtendedQuery profile;profile.filter.options=15;profile.filter.groupMask=profile.filter.bucketMask=1;profile.filter.triangleMask=0x100;
  CollisionLineSceneNotification notification;notification.bound=true;CollisionSceneSegmentResult result;
  if(!queryCollisionSceneSegment(scene->lineScene,profile,notification,sourceCollisionLineConfig(),a,b,nullptr,nullptr,result))return false;
  ++sceneQueries;hit=result.classification!=0;return true;
 }
};
class ContactVerifyHost:public YawnContactHost,public PlayerContactEvents {
 const EnemyModel &_model;const EnemyActor &_now,&_before;SoundSystem &_sound;
public:
 PlayerContactState player;YawnContactPlayer outerPlayer;ContactVerifyRay ray;
 Common::Array<PlayerHitIngressPacket> queue;
 Common::Array<YawnContactEffect> effects;
 Common::Array<uint> order,bones;
 uint difficulty=0,queryCalls=0,voiceRequests=0,headRequests=0,cachedReads=0,cacheFallbacks=0;
 uint lastStatus=0,lastClassification=0;
 bool noCache=false;
 // Explicit diagnostic identities, not a guessed retail actor fc0/fc4.
 const uint32 attackerLow=0x0300f00d,attackerHigh=0x2100001e;
 ContactVerifyHost(const EnemyModel &model,const EnemyActor &now,const EnemyActor &before,SoundSystem &sound,const RoomCollisionScene *scene):
  _model(model),_now(now),_before(before),_sound(sound){ray.scene=scene;}
 bool contactPlayer(YawnContactPlayer &p) override {p=outerPlayer;return true;}
 bool point(const EnemyActor &actor,byte id,Math::Vector3d &p,bool &present) {
  YawnModelWeaponPose pose(_model,actor);Math::Matrix4 matrix;
  if(!pose.weaponBone(id,matrix,present))return false;
  if(present)p=matrix.getPosition();return true;
 }
 bool contactBone(byte id,Math::Vector3d &p,bool &present) override {
  bones.push_back(id);return point(_now,id,p,present);
 }
 bool previousContactPoint(byte id,Math::Vector3d &p) override {
  ++cachedReads;bool present=false;
  if(noCache){p=Math::Vector3d();++cacheFallbacks;return true;}
  if(!point(_before,id,p,present))return false;
  if(!present){p=Math::Vector3d();++cacheFallbacks;}return true;
 }
 bool contactActorPoint(uint id,Math::Vector3d &p) override {
  if(id>255)return false;bool present=false;
  return point(_now,byte(id),p,present) && present;
 }
 bool reaction(const PlayerContactReaction &hit,CampaignRandom &) override {
  PlayerHitIngressPacket packet;packet.hit=hit;packet.attackerLow=attackerLow;packet.attackerHigh=attackerHigh;
  queue.push_back(packet);order.push_back(0);return true;
 }
 bool queryPlayer(const PlayerContactProfile &profile,const Math::Vector3d &a,const Math::Vector3d &b,
  uint parameter,uint32 flags,CampaignRandom &random,uint &status) override {
  ++queryCalls;PlayerContactResult result;
  if(!applyPlayerContact(player,profile,a,b,parameter,flags,difficulty==3,random,ray,*this,result))return false;
  status=result.status;lastStatus=status;lastClassification=result.classification;return true;
 }
 bool contactPlayerReaction(uint reaction,uint32 flags,float duration,float secondary,
  const Math::Vector3d &offset,uint damage) override {
  PlayerHitIngressPacket packet;packet.attackerLow=attackerLow;packet.attackerHigh=attackerHigh;
  packet.hit.reaction=reaction;packet.hit.flags=flags;packet.hit.parameter=duration;
  packet.hit.secondary=secondary;packet.hit.vector=offset;packet.hit.damage=damage;
  queue.push_back(packet);order.push_back(1);return true;
 }
 bool contactEffect(const YawnContactEffect &effect) override {
  if(effect.parameter || effect.flags || effect.owned!=1 || effect.kind!=(effects.empty() ? 0x25U:0x26U))return false;
  effects.push_back(effect);order.push_back(2);return true;
 }
 bool contactCombatVoice(uint cue) override {
  if(cue!=0x12)return false;++voiceRequests;order.push_back(3);return true;
 }
 bool contactHeadSound(uint cue,int bone) override {
  if(cue!=0x24 || bone!=-1 || !_sound.yawnCue(cue,100))return false;
  ++headRequests;order.push_back(4);return true;
 }
};
// Installed geometry, isolated transformed registry copies, and an explicit
// diagnostic profile with no notification owner. This tests ordinary root
// composition; it does not stand in for secondary/extra scene publication.
class ContactLinePublication:public CollisionLinePublicationHost {
public:
 uint notifications=0,resolutions=0;
 bool notifyLineSelection(CollisionLineSelectionContext &) override {++notifications;return true;}
 bool lineSelectionCategory(CollisionLineSelectionContext &c,uint32 &category) override {
  ++resolutions;category=c.selected.category;return true;
 }
};
// Explicit diagnostic caller predicate: accept every existing source face.
// This does not supply missing gameplay notification or terrain ownership.
class ContactLinePrimitiveOwner:public CollisionLineSceneHost {
public:
 uint calls=0;
 bool acceptLinePrimitive(const CollisionLineScenePrimitive &primitive,bool &accepted) override {
  if(!primitive.sbc || primitive.owner.kind!=kCollisionLineRoot ||
   primitive.owner.face>=primitive.sbc->mesh.triangles.size())return false;
  ++calls;accepted=true;return true;
 }
 bool executeFinalLineTerrain(const CollisionExtendedQuery &,const CollisionExtendedCandidate &,
  const Math::Vector3d &,CollisionLineSceneResult &,uint32 &) override {return false;}
};
static bool installedAtticLineQueries(const RoomCollisionScene &scene,Common::String &error) {
 const auto config=sourceCollisionLineConfig();const Math::Vector3d shift(32,16,-24);
 uint queries=0,shortHits=0,longHits=0,worldPublications=0,composedQueries=0,primitivePredicates=0;
 // Isolated root-only registration fixtures, not a claim that the actual
 // gameplay C8/final registries are empty. Keep canonical C8/C9 flags enabled.
 const auto composed=[&](const CollisionStaticRegistry &registry,const CollisionRegistryFilter &filter,
  const CollisionPreparedLine &line,const CollisionRootLineResult &expected,bool predicates)->bool {
  CollisionExtendedScene registrations;registrations.bound=registrations.c8Enabled=registrations.c9Enabled=true;registrations.roots=&registry;
  CollisionLineScene diagnostic;diagnostic.registries=&registrations;
  CollisionExtendedQuery q;q.filter=filter;q.filter.options|=8;q.shape=&line;q.primitiveFilter=predicates;
  CollisionLineSceneResult actual;ContactLinePrimitiveOwner owner;uint32 bits=0;
  if(!queryCollisionLineScene(diagnostic,q,config.padding,predicates ? &owner:nullptr,actual,bits))return false;
  ++composedQueries;primitivePredicates+=owner.calls;
  if(actual.contact.selected.hit!=expected.object.selected.hit || bits!=uint32(expected.object.selected.hit))return false;
  if(!actual.contact.selected.hit)return true;
  return actual.owner.kind==kCollisionLineRoot && actual.owner.proxy==expected.proxy && actual.owner.subobject==expected.subobject &&
   actual.owner.pair==expected.object.pair && actual.owner.face==expected.object.face && actual.owner.frame.transformed==expected.frame.transformed &&
   actual.contact.customScope && actual.contact.selected.fraction==expected.object.selected.fraction &&
   actual.contact.selected.point==expected.object.selected.point && actual.contact.selected.normal==expected.object.selected.normal &&
   actual.contact.selected.plane.normal==expected.object.selected.plane.normal && actual.contact.selected.plane.offset==expected.object.selected.plane.offset;
 };
 for(uint slot=0;slot<2;++slot) {
  if(!scene.present[slot])continue;const auto &resource=scene.resources[slot];
  uint proxy=~0U;
  for(uint i=0;i<scene.registry.proxies.size();++i)if(scene.registry.proxies[i].resource==&resource)proxy=i;
  if(proxy==~0U){error="Attic line registry lost its source resource pointer";return false;}
  auto moved=scene.registry;CollisionTransform matrix;matrix.value[12]=shift.x();matrix.value[13]=shift.y();matrix.value[14]=shift.z();
  if(!updateCollisionProxyFrame(moved,proxy,&matrix,1))return false;
  uint accepted=0;
  for(uint pairIndex=0;pairIndex<resource.pairs.size() && accepted<8;++pairIndex) {
   const auto &pair=resource.pairs[pairIndex];if(!(pair.category&0x3fffffffU))continue;
   const auto &face=resource.mesh.triangles[pair.face[0]];Math::Vector3d center;
   for(uint v=0;v<3;++v)center+=resource.mesh.vertices[face.vertex[v]]/3.f;
   if(face.surfaceNormal.length()<.1f)continue;
   for(uint longRay=0;longRay<2;++longRay) {
    const float extent=longRay ? 2000.f:100.f;
    const auto first=center+face.surfaceNormal*extent,second=center-face.surfaceNormal*extent;
    CollisionPreparedLine world,translated;
    if(!prepareCollisionLine(first,second,false,false,config,world) || !prepareCollisionLine(first+shift,second+shift,false,false,config,translated))return false;
    if(world.cullingKind!=(longRay ? 2U:7U)){error="Attic authored ray chose the wrong source culling kind";return false;}
    CollisionRegistryFilter filter;filter.options=7;filter.groupMask=1U<<slot;filter.bucketMask=1;filter.triangleMask=pair.category;
    CollisionRootLineResult a,b;
    if(!queryCollisionRootLine(scene.registry,filter,world,0,2,config.padding,a) || !queryCollisionRootLine(moved,filter,translated,0,2,config.padding,b))return false;
    if(!composed(scene.registry,filter,world,a,false) || !composed(moved,filter,translated,b,false) ||
       !composed(scene.registry,filter,world,a,true) || !composed(moved,filter,translated,b,true)){
     error="Composed scene line traversal changed an installed SBC selection or per-face predicate route";return false;
    }
    queries+=2;if(!a.object.selected.hit)continue;
    if(!b.object.selected.hit || a.proxy!=b.proxy || a.subobject!=b.subobject || a.object.pair!=b.object.pair || a.object.face!=b.object.face ||
       fabsf(a.object.selected.fraction-b.object.selected.fraction)>.00001f || a.frame.transformed || !b.frame.transformed){error="Attic transformed ray changed selected source identity or fraction";return false;}
    CollisionLineSelectionContext ca,cb;ca.selected=a.object.selected;ca.frame=a.frame;cb.selected=b.object.selected;cb.frame=b.frame;
    ContactLinePublication publication;uint32 kindA=0,kindB=0;
    if(!publishCollisionLineContact(config.rules,publication,ca,kindA) || !publishCollisionLineContact(config.rules,publication,cb,kindB) ||
       !kindA || kindA!=kindB || (cb.selected.point-ca.selected.point-shift).length()>.01f ||
       (cb.selected.normal-ca.selected.normal).length()>.0001f || (cb.selected.plane.normal-ca.selected.plane.normal).length()>.0001f ||
       publication.notifications!=2 || publication.resolutions!=2){error="Attic selected raw line result failed source world publication";return false;}
    worldPublications+=2;if(longRay)++longHits;else ++shortHits;
   }
   ++accepted;
  }
  if(accepted<8){error="Attic line corpus lacks eight eligible original pairs";return false;}
 }
 if(shortHits<8 || longHits<8 || worldPublications<32 || composedQueries!=queries*2 || !primitivePredicates){error="Installed attic rays did not exercise both real hit/culling paths and composed predicates";return false;}
 debug("HD Yawn room lines: PASS %u real main/extra resource queries, %u short/%u long accepted pairs, %u raw/world publications, source groups/masks/identity and isolated translated-frame invariance; diagnostic notification owner explicitly absent, secondary/extra actor stages pending",queries,shortHits,longHits,worldPublications);
 debug("HD Yawn composed scene lines: PASS %u installed SBC queries with unchanged selection/frame, %u actual per-face caller predicates; canonical flags retained in isolated root-only registry fixtures, populated custom/model stages covered separately",composedQueries,primitivePredicates);
 return true;
}
static bool sameRandom(const CampaignRandom &a,const CampaignRandom &b) {
 return !memcmp(a.words,b.words,sizeof(a.words));
}
static Math::Vector3d contactWorld(const Math::Vector3d &p,const Math::Vector3d &feet,float yaw) {
 return feet+Math::Vector3d(p.x()*cosf(yaw)+p.z()*sinf(yaw),p.y(),p.z()*cosf(yaw)-p.x()*sinf(yaw));
}
}
bool ProbeEngine::verifyYawnPlayerContact(const EnemyModel &model) {
 const auto fail=[&](const char *message)->bool{_status=message;return false;};
 if(_stage!=2 || _room!=16 || model.bones.size()!=49 || _bones.empty() || _motions.size()<=0x221 || !_motions[0x221].frames)
  return fail("Yawn player contact requires the actual attic, Yawn rig and loaded player ready bank");
 if(!_roomCollision || !installedAtticLineQueries(*_roomCollision,_status))return false;
 if(!_sound->prepareCombatAudio(false,_status) || !_sound->prepareYawnAudio(_status))return false;
 // Read the current bank only. No selection, pose, progress, or RNG member
 // changes escape this diagnostic, including failures.
 Common::Array<Math::Vector3d> readyVertices;Common::Array<Math::Matrix4> readyBones;
 if(!posePlayer(_playerMesh,_bones,&_motions[0x221],0,readyVertices,_status,false,&readyBones))return false;
 int playerRoot=-1;
 for(uint b=0;b<_bones.size();++b)if(_bones[b].animationId==0){if(playerRoot>=0)return fail("Player ready rig repeats root animation ID0");playerRoot=b;}
 if(playerRoot<0 || uint(playerRoot)>=readyBones.size() || readyVertices.size()!=_playerMesh.vertices.size())
  return fail("Player ready pose lacks its actual root matrix or skinned vertices");
 EnemyActor now,before;Math::Vector3d stance,currentPoint,previousPoint;uint selectedClip=0,selectedMarker=0,markerSamples=0;
 bool found=false;ContactVerifyRay clear;clear.scene=_roomCollision.get();
 // Source attack controllers select these clips; their flag1 MSL markers
 // request5d2be0. Sample marker/frame-1, rather than invented hand points.
 for(uint clip:{2U,3U,6U,7U,8U,9U,11U,19U,33U,34U,35U,36U}) {
  if(found)break;if(clip>=model.motions.size() || clip>=model.signals.size() || model.motions[clip].frames<2)continue;
  for(const auto &signal:model.signals[clip]) {
   if(found)break;if(!(signal.flags&1) || !signal.frame || signal.frame>=model.motions[clip].frames)continue;
   now=EnemyActor();now.scale=1;now.position=Math::Vector3d(0,1.2f,0);now.motion=clip;now.frame=signal.frame;
   before=now;before.frame=signal.frame-1;
   if(!poseEnemy(model,now,_status) || !poseEnemy(model,before,_status))return false;++markerSamples;
   YawnModelWeaponPose current(model,now),previous(model,before);Math::Matrix4 a,b;bool hasA=false,hasB=false;
   if(!current.weaponBone(2,a,hasA) || !previous.weaponBone(2,b,hasB))return false;
   if(!hasA || !hasB || (a.getPosition()-b.getPosition()).length()<.001f)continue;
   currentPoint=a.getPosition();previousPoint=b.getPosition();
   for(int dx=-80;dx<=80 && !found;dx+=20)for(int dz=-80;dz<=80 && !found;dz+=20) {
    float floor;
    if(!floorHeight(_collisionMesh,currentPoint.x()+dx,currentPoint.z()+dz,0,50,50,floor))continue;
    const Math::Vector3d feet(currentPoint.x()+dx,floor,currentPoint.z()+dz);
    PlayerContactState p;p.present=true;p.health=1400;p.primary=1;p.feet=feet;
    // Original69fa31 player body height/radius, not zombie attack defaults.
    p.height=170;p.radius=40;p.root=contactWorld(readyBones[playerRoot].getPosition(),feet,0);
    uint classification=0;
    if(!queryPlayerContact(p,yawnAttackContactProfile(0),currentPoint,previousPoint,0,clear,classification))return false;
    if(classification){stance=feet;selectedClip=clip;selectedMarker=signal.frame;found=true;}
   }
  }
 }
 if(!found)return fail("No distinct actual Yawn flag1 marker endpoints reach a floor-supported attic player stance");
 uint cases=0,packets=0,specialPackets=0,forcedPackets=0,effects=0,voices=0,heads=0,ordinaryFromQueue=0;
 uint queries=0,rays=0,rootRays=0,gateCases=0,cacheChecks=0,poisonCases=0,lethalCases=0,nonlethalCases=0;
 uint poseFrames=0,poseChanges=0,painRequests=0;bool animated[7]={};
 const uint soundBefore=_sound->playerCombatSoundsPlayed(),yawnBefore=_sound->yawnSoundsPlayed();
 const auto animate=[&](uint reaction,CampaignRandom &random)->bool {
  if(reaction>6)return false;if(animated[reaction])return true;
  const uint clip=damageMotion(reaction);
  if(clip>=_motions.size() || _motions[clip].frames<2)return false;
  PlayerDamageState damage;damage.reaction=int(reaction);damage.invulnerability=reaction==6 ? 18000:10;
  Common::Array<Math::Vector3d> initial,vertices;Common::Array<Math::Matrix4> bones;
  if(!posePlayer(_playerMesh,_bones,&_motions[clip],0,initial,_status,false,&bones))return false;
  const uint cue=reaction==6 ? 0:playerPainCue(random);
  if(!_sound->playerCombatCue(cue))return false;++painRequests;
  uint frames=0,changed=0;const uint limit=_motions[clip].frames+2;
  do {
   Math::Vector3d displacement;
   if(!advanceDamageReaction(damage,_motions,100,false,displacement))return false;
   const float frame=damage.reaction<0 ? float(_motions[clip].frames-1):damage.frame;
   if(!posePlayer(_playerMesh,_bones,&_motions[clip],frame,vertices,_status,false,&bones) || vertices.size()!=initial.size() || bones.size()!=_bones.size())return false;
   for(uint v=0;v<vertices.size();++v){
    if(!std::isfinite(vertices[v].x()) || !std::isfinite(vertices[v].y()) || !std::isfinite(vertices[v].z()))return false;
    changed+=(vertices[v]-initial[v]).length()>.001f;
   }
   ++frames;
  }while(damage.reaction>=0 && damage.frame<_motions[clip].frames-1 && frames<limit);
  if(!changed || frames>=limit || (reaction<6 && damage.reaction>=0) || (reaction==6 && damage.reaction!=6))return false;
  animated[reaction]=true;poseFrames+=frames;poseChanges+=changed;return true;
 };
 for(uint difficulty=0;difficulty<4;++difficulty)for(uint mode=0;mode<3;++mode)
 for(uint lethal=0;lethal<2;++lethal)for(float yaw:{0.f,1.5707963705062866f,-1.5707963705062866f,3.1415927410125732f}) {
  ProgressState progress;progress.startChris(difficulty);progress.health=lethal ? 50:1400;
  PlayerHitIngressState ingress;ingress.health=progress.health;ingress.primary=1;ingress.modelFlags=4;
  ContactVerifyHost host(model,now,before,*_sound,_roomCollision.get());host.difficulty=difficulty;
  host.player.present=true;host.player.health=ingress.health;host.player.primary=1;
  host.player.feet=stance;host.player.height=170;host.player.radius=40;
  host.player.rotation=Math::Vector4d(0,sinf(yaw*.5f),0,cosf(yaw*.5f));
  host.player.root=contactWorld(readyBones[playerRoot].getPosition(),stance,yaw);
  host.outerPlayer.present=true;host.outerPlayer.position=stance;host.outerPlayer.heading=yaw;host.outerPlayer.health=ingress.health;
  CampaignRandom random;random.seed(0x5d2be0+cases);CampaignRandom expected=random;
  YawnControlState control;control.position=now.position;control.damage.health=3000;control.damage.flags=0;control.damage.headBone=18;
  bool accepted=false;
  if(!attackYawnContact(control,mode,random,host,accepted))return fail("Yawn actual-model contact owner failed before packet dispatch");
  if(!accepted || host.queue.empty() || host.queue.size()>2 || host.effects.size()!=4 || host.voiceRequests!=1 || host.headRequests!=1 ||
     host.bones.size()!=1 || host.bones[0]!=2 || host.cachedReads!=1 || host.queryCalls!=1 || progress.health!=(lethal ? 50U:1400U) || ingress.latch)
   return fail("Yawn contact did not finish before its first-hit packet queue was drained");
  for(uint i=0;i<10;++i)expected.next();
  if(!sameRandom(random,expected))return fail("Yawn query and blood requests did not consume exactly ten pre-dispatch RNG words");
  const auto profile=yawnAttackContactProfile(mode);
  const uint damage=difficulty==3 ? uint(float(profile.damage)*.5f):profile.damage;
  const uint status=lethal && mode!=2 ? 2:1;
  const auto &first=host.queue[0].hit;
  if(host.lastStatus!=status || first.damage!=damage || first.reaction!=(status==2 ? 6:host.lastClassification-1) ||
     first.parameter!=(status==2 ? 18000.f:10.f) || first.flags!=(status==2 ? 0U:mode==2 ? 0x30U:0x10U))
   return fail("Yawn queued first packet has wrong mode, difficulty, flags, reaction or lethal status");
  const uint follow=host.queue.size()-1;
  if(host.order.size()!=7+follow || host.order[0]!=0 || (follow && host.order[1]!=1))
   return fail("Yawn source packet/effect/audio publication order differs");
  for(uint i=0;i<4;++i)if(host.order[1+follow+i]!=2)return fail("Yawn blood requests did not follow all queued reactions");
  if(host.order[5+follow]!=3 || host.order[6+follow]!=4)return fail("Yawn combat voice/head request order differs");
  if(mode==2 && (!follow || !(control.damage.flags&0x100) || control.captureClock!=45))
   return fail("Yawn special packet did not publish source capture flag and clock");
  if(host.ray.from!=host.player.root || host.ray.to!=currentPoint+Math::Vector3d(0,1,0))
   return fail("Yawn contact ray lost actual ready root or current marker endpoint");
  for(uint q=0;q<host.queue.size();++q) {
   const auto &packet=host.queue[q];bool received=false;
   if(packet.hit.damage)expected.next();
   if(!receivePlayerHit(progress,ingress,packet,random,received) || !received || !sameRandom(random,expected) ||
      ingress.attackerLow!=host.attackerLow || ingress.attackerHigh!=host.attackerHigh)
    return fail("Queued Yawn kind4 packet failed ingress, owner identity, or damage RNG ordering");
   if(!q){
    const uint hp=lethal ? (mode==2 ? 1U:0U):1400-damage;
    const uint poison=status==2 ? 0:4;
    if(progress.health!=hp || progress.poisonFlags!=poison || (ingress.statusFlags&5)!=poison ||
       ingress.latch!=1 || ingress.invulnerability!=first.parameter || ingress.primary!=(hp ? 2U:3U) ||
       (hp && ingress.action!=first.reaction) || ingress.phase || ingress.parameter ||
       bool(progress.campaign.get(1,48))!=bool(poison))return fail("Yawn first packet damage, poison or player controller state differs");
    poisonCases+=poison!=0;lethalCases+=status==2;nonlethalCases+=lethal && mode==2;
   }else {
    if(packet.hit.flags!=1 || packet.hit.damage || packet.hit.parameter!=10 || packet.hit.secondary || packet.hit.vector!=Math::Vector3d() ||
       (packet.hit.reaction<31 || packet.hit.reaction>37 || packet.hit.reaction==35) || ingress.invulnerability!=10 || ingress.latch!=1)
     return fail("Yawn forced/special packet failed queued flag1 ingress");
    if(packet.hit.reaction<=34)++specialPackets;else ++forcedPackets;
    if(progress.health && (ingress.primary!=2 || ingress.action!=packet.hit.reaction))return fail("Yawn queued scene reaction did not select its numeric action");
   }
   ++packets;
  }
  // The controller runs only after the entire source queue has dispatched.
  // A later forced/special action replaces the initial ordinary reaction;
  // do not animate that overwritten first-packet request or sample its pain.
  if(!sameRandom(random,expected))return fail("Yawn packet dispatch consumed RNG before its final player controller entry");
  if(ingress.primary==3){
   if(!animate(6,random))return fail("Final lethal Yawn queue state did not execute the real player death motion/audio");
  }else if(ingress.primary==2 && ingress.action<=6){
   ++ordinaryFromQueue;
   if(!animate(ingress.action,random))return fail("Final ordinary Yawn queue state did not execute real player motion/pain audio");
  }
  ++cases;queries+=host.queryCalls;rays+=host.ray.calls;rootRays+=host.ray.sceneQueries;effects+=host.effects.size();voices+=host.voiceRequests;heads+=host.headRequests;
 }
 // These clips are genuine common player controllers even when this one
 // selected marker does not produce every height/direction combination.
 CampaignRandom motionRandom;
 for(uint reaction=0;reaction<=6;++reaction)if(!animate(reaction,motionRandom))return fail("A common player damage/death clip did not pose, advance or play original audio");
 // Each gate reuses the installed endpoints and floor-supported ready pose.
 for(uint gate=0;gate<8;++gate) {
  ContactVerifyHost host(model,now,before,*_sound,_roomCollision.get());host.player.present=true;host.player.health=1400;host.player.primary=1;
  host.player.feet=stance;host.player.root=contactWorld(readyBones[playerRoot].getPosition(),stance,0);host.player.radius=40;host.player.height=170;
  host.outerPlayer.present=true;host.outerPlayer.position=stance;host.outerPlayer.health=1400;
  YawnControlState control;control.position=now.position;control.damage.health=3000;control.damage.flags=0;control.damage.headBone=18;
  switch(gate){case 0:host.outerPlayer.present=false;break;case 1:control.damage.health=0;break;
   case 2:control.damage.flags=0x1000000;break;case 3:host.player.health=0;break;
   case 4:host.player.latch=0x100;break;case 5:host.player.invulnerability=1;break;
   case 6:host.ray.blocked=true;break;case 7:host.player.feet+=Math::Vector3d(10000,0,10000);break;}
  CampaignRandom random,expected=random;bool accepted=true;
  if(!attackYawnContact(control,0,random,host,accepted) || accepted || !host.queue.empty() || !host.effects.empty() || host.voiceRequests || host.headRequests || !sameRandom(random,expected))
   return fail("Yawn player/attacker/latch/timer/blocker/distance gate published a hit or consumed RNG");
  if(gate<3 && (host.queryCalls || !host.bones.empty()))return fail("Yawn outer gate accessed contact bones or player query");
  if(gate>=3 && gate<=5 && host.ray.calls)return fail("Yawn eligibility gate ran root obstruction before rejecting player");
  ++gateCases;
 }
 // A missing cached component must yield source5e2550's zero, rather than
 // quietly substituting the current sampled matrix translation.
 ContactVerifyHost missing(model,now,before,*_sound,_roomCollision.get());missing.noCache=true;Math::Vector3d cached(1,2,3);
 if(!missing.previousContactPoint(2,cached) || cached!=Math::Vector3d() || missing.cacheFallbacks!=1 || currentPoint==previousPoint)
  return fail("Yawn previous-point cache conflates the real preceding pose, current pose and absent-component zero");
 cacheChecks=2;
 if(cases!=96 || !packets || !specialPackets || !forcedPackets || gateCases!=8 || lethalCases!=32 || nonlethalCases!=16 || !ordinaryFromQueue || rootRays!=96 ||
    _sound->playerCombatSoundsPlayed()!=soundBefore+painRequests || _sound->yawnSoundsPlayed()!=yawnBefore+heads)
  return fail("Yawn player-contact diagnostic skipped a mode, queue branch, reaction/audio owner or source gate");
 debug("HD Yawn player contact: PASS %u cases, actual clip%u flag1 marker%u from%u sampled markers, distinct current/cached bone2 and floor stance(%.3f,%.3f,%.3f), original170/40 player body and ready-root pose; %u queries/%u full bound-scene rays with source group1/mask100 and published classification, %u gates/%u cache checks",cases,selectedClip,selectedMarker,markerSamples,stance.x(),stance.y(),stance.z(),queries,rays,gateCases,cacheChecks);
 debug("HD Yawn queued player ingress: PASS %u kind4 packets, 4 difficulties/3 modes/alive-lethal/4 headings, %u lethal/%u mode2 HP-floor/%u special-poison checks; deferred health publication, source flags, identities, first hit, queue order and RNG; %u special31..34/%u forced36..37 numeric ingress actions, scene/capture execution remains pending",packets,lethalCases,nonlethalCases,poisonCases,specialPackets,forcedPackets);
 debug("HD Yawn player reactions: PASS all7 actual common clips, %u posed frames/%u changed vertices, %u original pain/death PCM requests, %u ordinary queued selections; %u blood and %u combatVoice18 requests recorded only, %u head cue36 PCM requests; no blood rendering, combatVoice18 mixer, secondary/extra scene-ray stages or live Yawn encounter claimed",poseFrames,poseChanges,painRequests,ordinaryFromQueue,effects,voices,heads);
 return true;
}
} }
