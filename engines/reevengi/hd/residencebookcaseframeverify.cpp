/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engine.h"
#include "residencebookcase.h"
#include "residenceshelf.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyResidenceBookcaseFrameOrder(){
 const auto fail=[&](const char*m){warning("HD book frame detail: %s",_status.c_str());_status=m;return false;};
 Common::ScopedPtr<Common::SeekableWriteStream> raw;uint records=0;
 if(ConfMan.hasKey("hd_transition_capture")){
  raw.reset(Common::FSNode(ConfMan.getPath("hd_transition_capture").join("native-book-frame.bin")).createWriteStream());
  if(!raw)return false;raw->write("BF20",4);raw->writeUint32LE(1);raw->writeUint32LE(0);
 }
 const auto fields=[&](ResidenceBookcase&b,Common::Array<uint32>&out){
  const auto&a=b.controller();out.clear();out.push_back(b.life().query);out.push_back(b.flags1440());out.push_back(a.flags);out.push_back(a.controller);
  const auto word=[&](float v){uint32 bits;memcpy(&bits,&v,4);out.push_back(bits);};word(a.dwell);
  for(const auto&p:{a.position,b.home(),b.previousRoot(),b.pendingDisplacement(),b.snapshot1480(),b.storedCenter()})for(uint axis=0;axis<3;++axis)word(p.getData()[axis]);
 };
 for(uint ch=0;ch<2;++ch){
  if(ch)_progress.startJill();else _progress.startChris();
  const Math::Vector3d hall(1278.5931396484375f,1.8224760293960571f,-843.0131225585938f);
  if(!loadRoom(4,5,&hall,5))return false;RoomDoor entry;bool found=false;
  for(const auto&d:_doors)if(d.stage==4&&d.room==6){entry=d;found=true;break;}
  if(!found||!loadRoom(4,6,&entry.destination,4,entry.yaw))return false;
  _residenceShelf.reset();if(!clearResidenceBookcases())return false; //Explicit independent frame-stage fixture.
  const auto bag=_progress.inventory;const auto campaign=_progress.campaign;const auto random=_campaignRandom;const auto hp=_progress.health;
  for(uint type=0;type<2;++type)for(uint scenario=0;scenario<8;++scenario){
   //Explicit stage-boundary fixture on the actual original model/lifetime.
   //Controller and pair/scene callback displacements below are supplied
   //inputs, NOT a claim of full68D500/68D6E0/physics or an earned room route.
   ResidenceBookcase book(_nativeActorLives,_nativeActorSerial);
   const auto position=type ? Math::Vector3d(240.8090057373047f,0,-243.97000122070312f):Math::Vector3d(89.83300018310547f,0,-244.531005859375f);
   if(!book.construct(0x3a+type,0x13,position,_status)||!book.create(_file,_archive,_status))return false;
   if(scenario)book.controller().controller=1;
   if(scenario==3&&!book.move681070(Math::Vector3d(.25f,0,0),false,_status))return false;
   if((scenario==4||scenario==7)&&!book.defer6811C0(Math::Vector3d(.75f,0,0),_status))return false;
   for(uint tick=0;tick<3;++tick){
    if(scenario==7){if(!tick)book.life().query&=~0x20U;else book.life().query|=0x20;}
    Math::Vector3d controllerDelta,pairDelta,sceneDelta;
    if(!tick){
     if(scenario==2)controllerDelta=Math::Vector3d(-.5f,0,0);
     if(scenario==5){pairDelta=Math::Vector3d(.25f,0,0);sceneDelta=Math::Vector3d(-.125f,0,0);}
     if(scenario==6){controllerDelta=Math::Vector3d(.25f,0,0);pairDelta=Math::Vector3d(-.25f,0,0);sceneDelta=Math::Vector3d(7,0,0);}
    }
    Common::Array<uint32> before,controlled,after;fields(book,before);
    if(book.finishBodyFrame(_status))return fail("Unopened book frame accepted a final snapshot");
    if(!book.beginBodyFrame(_status))return false;
    if(book.beginBodyFrame(_status))return fail("Book frame accepted duplicated begin");
    uint dispatch=0;bool scene=false;
    if(before[0]&0x20){
     if(book.finishBodyFrame(_status))return fail("Book frame saved1480 before its controller/model/body stages");
     MovableControllerPreparation p;if(!book.prepareController(p,_status))return false;dispatch=p.dispatch;
     MovableControllerPreparation unchanged;if(book.prepareController(unchanged,_status))return fail("Book controller dispatched twice in one frame");
     if(dispatch!=kMovableNoDispatch)book.controller().position+=controllerDelta;
     fields(book,controlled);
     if(book.bodyFrameSceneRequired(scene,_status)||!book.publishBodyFrameModel(_status))return fail("Book98 body predicate preceded actual84 model publication");
     if(!book.move681070(pairDelta,false,_status)||!book.bodyFrameSceneRequired(scene,_status))return false;
     if(scene&&!book.move681070(sceneDelta,false,_status))return false;
     if(!book.finishBodyFrame(_status))return false;
    }else{controlled=before;if(!book.finishBodyFrame(_status))return false;}
    fields(book,after);
    if(after[17]!=after[5]||after[18]!=after[6]||after[19]!=after[7])return fail("Book1480 did not save the final post-body root");
    ++records;if(raw){
     raw->writeUint32LE(ch);raw->writeUint32LE(0x3a+type);raw->writeUint32LE(scenario*3+tick);raw->writeUint32LE(dispatch);raw->writeUint32LE(scene);
     for(uint32 word:before)raw->writeUint32LE(word);
     for(const auto&v:{controllerDelta,pairDelta,sceneDelta})for(uint axis=0;axis<3;++axis)raw->writeFloatLE(v.getData()[axis]);
     for(uint32 word:controlled)raw->writeUint32LE(word);for(uint32 word:after)raw->writeUint32LE(word);
    }
   }
  }
  if(_progress.health!=hp||memcmp(bag.slots,_progress.inventory.slots,sizeof(bag.slots))||memcmp(campaign.words,_progress.campaign.words,sizeof(campaign.words))||memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Book frame fixtures changed campaign resources");
 }
 if(raw){raw->seek(8);raw->writeUint32LE(records);raw->flush();}
 debug("HD book frame: PASS %u actual model/lifetime boundary-fixture publications; preceding1480/controller90/model84/body98/final1480 order, deferred/query20/duplicate-stage guards; supplied callback displacements, not an earned puzzle route",records);_status.clear();return true;
}
} }
