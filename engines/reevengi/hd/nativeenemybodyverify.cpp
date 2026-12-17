/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "nativeenemybody.h"
#include "residencebookcase.h"
#include "residenceshelf.h"
#include "movablepushpostsource.h"
#include "common/debug.h"
#include "common/config-manager.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyNativeEnemyBodies(){
 const auto fail=[&](const char*m){warning("HD native enemy body detail: %s",_status.c_str());_status=m;return false;};
 Common::ScopedPtr<Common::SeekableWriteStream> raw;uint records=0;
 if(ConfMan.hasKey("hd_transition_capture")){
  raw.reset(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("native-enemy-body.bin")).createWriteStream());
  if(!raw)return false;raw->write("EBOD",4);raw->writeUint32LE(1);raw->writeUint32LE(0);
 }
 for(uint ch=0;ch<2;++ch){
  if(ch)_progress.startJill();else _progress.startChris();
  if(!_progress.inventory.add(6)||!_progress.equipWeapon(6))return false;
  const Math::Vector3d hall(1278.5931396484375f,1.8224760293960571f,-843.0131225585938f);
  if(!loadRoom(4,5,&hall,5))return false;RoomDoor entry;bool found=false;
  for(const auto&d:_doors)if(d.stage==4&&d.room==6){entry=d;found=true;break;}
  if(!found||!loadRoom(4,6,&entry.destination,4,entry.yaw))return false;
  _residenceShelf.reset();if(!clearResidenceBookcases())return false; //Independent actual-source575/body service fixture.
  //Explicit actual-source spawn/body fixture. The room's source102 cut/audio/
  //story owner is not connected yet; this is NOT its normal encounter proof.
  const auto beforeRandom=_campaignRandom;EnemyScene prepared;CampaignRandom random=_campaignRandom;
  if(!prepareEnemies(4,6,_enemySpawns,_progress,prepared,random,0)||prepared.actors.size()!=1||prepared.models.size()!=1)return fail("Original Residence575 pattern/model could not materialize");
  _enemies=prepared;_campaignRandom=random;const uint freeBefore=_nativeActorLives.freeCount();
  if(!bindNativeEnemyBodies()||_nativeEnemyBodies.size()!=1||_nativeActorLives.freeCount()+1!=freeBefore)return fail("Actual ordinary actor did not retain one category4 body");
  const auto owner=_nativeEnemyBodies[0];const auto handle=owner->life().handle;
  const auto&initial=_enemies.actors[0];NativeEnemyBodyView v;
  if(initial.persistentId!=575||initial.source||_enemies.models[initial.model].name!="em15"||handle.low==575||owner->life().category()!=4||owner->life().executionGroup()!=16||!owner->view(v)||v.queryFF4!=0x802f||v.shape.shapeFlags!=0x41||v.shape.extentX!=30||v.shape.extentZ!=20||v.shape.extentY!=180||v.shape.offset!=Math::Vector3d(0,-100,0)||memcmp(random.words,beforeRandom.words,sizeof(random.words))==0)return fail("Residence source identity/body/constructor RNG differs");
  uint seen=0;uint seenCounts[6]={};
  const auto checkSegment=[&](){
   NativeEnemyBodyView body;if(!owner->view(body))return false;const auto root=body.shape.position;
   for(const auto&book:_residenceBookcases)if(book&&book->ready()&&!resolveResidenceBookcaseBodies(*book))return false;
   const auto&fields=_enemies.actors[0].physicalBody;
   const uint kind=fields.phase==OrdinaryZombieBody::kStanding ? (seen&(1U<<3) ? 4:0) : fields.phase==OrdinaryZombieBody::kDead ? 5:uint(fields.phase);
   const uint count=fields.dimensions.updates;
   if(count>10)return false;
   if(!(seenCounts[kind]&(1U<<count))){seen|=1U<<kind;seenCounts[kind]|=1U<<count;++records;
    if(raw){raw->writeUint32LE(ch);raw->writeUint32LE(kind);raw->writeUint32LE(body.queryFF4);raw->writeUint32LE(body.shape.shapeFlags);raw->writeUint32LE(fields.bone111C);raw->writeUint32LE(fields.dimensions.updates);
     for(uint axis=0;axis<3;++axis)raw->writeFloatLE(body.shape.offset.getData()[axis]);
     raw->writeFloatLE(body.shape.extentX);raw->writeFloatLE(body.shape.extentZ);raw->writeFloatLE(body.shape.extentY);
    }
   }
   bool hit=false;Math::Vector3d point;
   if(!queryNativeEnemySegment(root+Math::Vector3d(-60,15,0),root+Math::Vector3d(60,15,0),3,hit,point)||!hit||point!=root)return false;
   if(!queryNativeEnemySegment(root+Math::Vector3d(-60,15,0),root+Math::Vector3d(60,15,0),1,hit,point)||hit||point!=root+Math::Vector3d(60,15,0))return false;
   if(!queryNativeEnemySegment(root+Math::Vector3d(-400,15,0),root+Math::Vector3d(400,15,0),3,hit,point)||hit||point!=root+Math::Vector3d(400,15,0))return false;
   return true;
  };
  if(!checkSegment())return fail("Actual category4 segment lost mode/root capsule or strict100000 selection");
  auto uncommitted=_enemies.actors[0];uncommitted.position+=Math::Vector3d(700,0,900);uncommitted.health=0;uncommitted.physicalBody.queryFF4=0;
  if(!owner->view(v)||v.shape.position==uncommitted.position||!v.health||v.queryFF4!=0x802f)return fail("Uncommitted AI snapshot replaced current physical owner");
  _automaticCamera=false;memset(_keys,0,sizeof(_keys));const auto start=_enemies.actors[0].position;
  for(uint frame=0;frame<20;++frame)updateEnemies(33);
  if(!owner->view(v)||v.shape.position!=_enemies.actors[0].position||(_enemies.actors[0].position-start).length()<1||!_enemies.actors[0].pursuitInitialized||_enemies.actors[0].motion!=4||!checkSegment())return fail("Residence575 did not run its actual ordinary gait/body owner");
  const auto paused=_enemies.actors[0];_inventoryOpen=true;updateEnemies(33);_inventoryOpen=false;_focusPaused=true;updateEnemies(33);_focusPaused=false;
  if(_enemies.actors[0].position!=paused.position||_enemies.actors[0].frame!=paused.frame||!owner->view(v)||v.queryFF4!=paused.physicalBody.queryFF4)return fail("Inventory/focus advanced the registered enemy body");
  //The real ordinary damage/controller path changes body fields separately
  //from weapon rejection's18000 sentinel. No body eligibility is inferred
  //from that timer, and no HP/quest flag is injected to force an outcome.
  //Real room wall + actual source book endpoint + current registered body.
  //Explicit contact-service fixture positions, NOT earned puzzle movement.
  Common::SharedPtr<ResidenceBookcase> book(new ResidenceBookcase(_nativeActorLives,_nativeActorSerial));
  if(!book->construct(0x3a,0x13,Math::Vector3d(95.44400024414062f,0,-335.3340148925781f),_status)||!book->create(_file,_archive,_status))return false;
  _residenceBookcases[0]=book;const auto enemyHome=_enemies.actors[0].position;uint blocked=0;
  for(uint direction=1;direction<=4;++direction){
   MovablePushSegments segments;if(!originalMovableContactSegments(book->controller(),book->box(),0,1,0,direction,segments))return false;
   _enemies.actors[0].position=(segments.bodyFrom+segments.bodyTo)*.5f;_enemies.actors[0].position.y()=0;
   bool clear=false;if(!residenceBookcaseEnemyContacts(*book,direction,clear))return fail("Actual68CCC0 category4/body/room-SBC host refused");
   if(v.health&&!clear)++blocked;
  }
  _enemies.actors[0].position=enemyHome;
  if(v.health&&!blocked)return fail("No source book direction respected the actual body backed against the room wall");
  _playerYaw=atan2f(v.shape.position.x()-_playerPosition.x(),v.shape.position.z()-_playerPosition.z());
  if(!updatePose())return false;
  const uint prior=_enemies.actors[0].health;
  if(!applyHandgunContact(1,_playerPosition,_playerYaw,_playerBonePose)||_enemies.actors[0].health>=prior)return fail("Actual Residence target did not accept its native Shotgun contact");
  updateEnemies(33);if(!checkSegment())return false;
  const auto heldBody=_enemies.actors[0].physicalBody;
  const auto heldMotion=_enemies.actors[0].frame;
  _inventoryOpen=true;updateEnemies(33);_inventoryOpen=false;_mapOpen=true;updateEnemies(33);_mapOpen=false;updateEnemies(0);
  if(_enemies.actors[0].physicalBody.dimensions.updates!=heldBody.dimensions.updates||_enemies.actors[0].frame!=heldMotion)return fail("UI/zero step advanced a pending body radius interpolation");
  for(uint index=0;index<2;++index){auto&word=index?_nativeControl.word34:_nativeControl.word30;word|=2;updateEnemies(33);word&=~2U;
   if(_enemies.actors[0].physicalBody.dimensions.updates!=heldBody.dimensions.updates||_enemies.actors[0].frame!=heldMotion)return fail("Source enemy bit1 frame gate advanced body interpolation or model time");
  }
  bool down=false,recovery=false,standing=false,dead=false;
  for(uint frame=0;frame<1500;++frame){
   updateEnemies(33);if(!owner->view(v)||!checkSegment())return fail("Damage/controller publication lost the actual registered body");
   const auto&body=_enemies.actors[0].physicalBody;
   if(body.phase==OrdinaryZombieBody::kDown){down=true;if(v.shape.extentY!=30||v.shape.offset.y()!=15||(v.queryFF4&8))return fail("Downed source body retained standing dimensions/query8");}
   if(body.phase==OrdinaryZombieBody::kRecovering){recovery=true;if(v.shape.extentY!=80||v.shape.offset.y()!=-100||!(v.queryFF4&8))return fail("Actual get-up body did not restore its source80 height/query8");}
   if(recovery&&body.phase==OrdinaryZombieBody::kStanding){standing=true;break;}
   if(body.phase==OrdinaryZombieBody::kDead){dead=true;break;}
  }
  if(!dead&&(!down||!recovery||!standing))return fail("Surviving ordinary target failed the fall/down/get-up physical lifecycle");
  //Continue real native weapon damage through death, retaining the same
  //registered generation and proving the HP0 outer/nested-query distinction.
  for(uint shot=0;shot<4&&_enemies.actors[0].health;++shot){
   _playerYaw=atan2f(_enemies.actors[0].position.x()-_playerPosition.x(),_enemies.actors[0].position.z()-_playerPosition.z());if(!updatePose()||!applyHandgunContact(1,_playerPosition,_playerYaw,_playerBonePose))return fail("Residence target refused its subsequent real Shotgun contact");
   for(uint frame=0;frame<1500;++frame){updateEnemies(33);if(!owner->view(v)||!checkSegment())return false;const auto phase=_enemies.actors[0].physicalBody.phase;if(phase==OrdinaryZombieBody::kDead||phase==OrdinaryZombieBody::kStanding)break;}
  }
  if(_enemies.actors[0].health||!owner->view(v)||v.health||!checkSegment()||!(v.queryFF4&1)||(v.queryFF4&8)||_enemies.actors[0].nativeBodyIdentity.token()!=handle.token())return fail("Dead body lost source query1 or acquired a different actor identity");
  dead=true;const auto deadHome=_enemies.actors[0].position;
  for(uint direction=1;direction<=4;++direction){MovablePushSegments segments;if(!originalMovableContactSegments(book->controller(),book->box(),0,1,0,direction,segments))return false;
   _enemies.actors[0].position=(segments.bodyFrom+segments.bodyTo)*.5f;_enemies.actors[0].position.y()=0;bool clear=false;
   if(!residenceBookcaseEnemyContacts(*book,direction,clear)||!clear)return fail("HP0 outer candidate blocked a book as if it were alive");
  }
  _enemies.actors[0].position=deadHome;
  //Unknown reached category4 owners must refuse, never masquerade as empty.
  CabinNativeLife unknown;cabinNativeConstructIdentity5F66C0(_nativeActorSerial,unknown);cabinNativeIdentityBits(unknown,0xfffffc9fU,0x80);unknown.present=true;unknown.flags0C=1;unknown.query=1;bool registered=false;
  if(!_nativeActorLives.register4EC3A0(unknown,this,unknown.handle.low,2,registered,_status)||!registered)return false;
  bool hit=true;Math::Vector3d point(1,2,3);
  const bool refused=!queryNativeEnemySegment(Math::Vector3d(),Math::Vector3d(1,0,0),3,hit,point)&&hit&&point==Math::Vector3d(1,2,3)&&!resolveResidenceBookcaseBodies(*book);
  if(!_nativeActorLives.unregister4EC260(unknown,_status)||!refused)return fail("Unknown current category4 owner became a clear ray");_status.clear();
  const RoomDoor exit=_doors[0];
  if(!loadRoom(exit.stage,exit.room,&exit.destination,exit.cut,exit.yaw)||_nativeActorLives.resolve4EC610(handle).life||owner->view(v)||!_nativeEnemyBodies.empty())return fail("Room teardown retained a retired enemy body generation");
  _status.clear();debug("HD native enemy body: character%u actual575/em15 ordinary AI, category4 current-body/mode3 capsule, damage/down/recovery/death%u, source-wall blockers%u, UI gates and room retirement PASS; explicit service fixture, normal102 encounter and full book/ladder route unbound",ch,dead,blocked);
 }
 if(raw){raw->seek(8);raw->writeUint32LE(records);if(raw->err())return false;}
 debug("HD native enemy body: PASS %u actual source body publications for original-code comparison",records);
 return true;
}
} }
