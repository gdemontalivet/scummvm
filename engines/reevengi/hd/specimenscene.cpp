/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
namespace {
uint boardEvent(uint board){return board ? 2:3;}
}
bool ProbeEngine::specimenRoomMessage(uint id,bool choice){
 const auto *message=findMessageById(_roomMessages,id);if(!message)return false;
 Common::String plain=message->text;const auto at=plain.find("<NS>");if(at!=Common::String::npos)plain=plain.substr(0,at)+plain.substr(at+4);
 return showMessage(plain,choice);
}
int ProbeEngine::currentSpecimen() const{
 if(_customRoom || !_specimen.loaded || specimenBusy() || _events.size()!=17)return -1;
 if(specimenFileItem(_progress) && canReachEvent(_events[0],_playerPosition,_playerYaw))return 0;
 for(uint index:{13U,3U,2U,1U,12U,14U,15U,16U})if(canReachEvent(_events[index],_playerPosition,_playerYaw))return index;
 return -1;
}
bool ProbeEngine::interactSpecimen(){
 const int event=currentSpecimen();if(event<0)return false;
 if(event==0){
  const uint item=specimenFileItem(_progress);if(!item)return true;
  CampaignFlags candidate=_progress.campaign;candidate.set(3,item==208 ? 482:490);
  const uint fileId=(item-200==8 && candidate.get(3,490)) ? 28U:(item-200);
  Common::String text;if(!originalFileText(item-200,candidate,text) || !openFileDocument(fileId,text,0))return true;
  _progress.campaign=candidate;
  debug("HD specimen file: original world%u acquired through AEV0, no bag slot",item);return true;
 }
 _specimenReturnCut=_cameraIndex;_specimenItem=0;
 if(event==13){const auto *name=itemMessage(57);if(name && showMessage("Take the "+name->text+"?<YN>",true))_specimenDialog=5;return true;}
 if(event==1){if(_progress.campaign.get(3,141)){if(specimenRoomMessage(5))_specimenDialog=6;return true;}
  const auto *name=itemMessage(117);if(name && showMessage("Take the "+name->text+"?<YN>",true))_specimenDialog=2;return true;}
 if(event!=2 && event!=3){if(specimenRoomMessage(_events[event].number))_specimenDialog=6;return true;}
 _specimenBoard=event==2 ? 1:0;
 if(!_specimenBoard && _progress.campaign.get(1,70) && !_progress.campaign.get(1,79)){
  if(!beginSpecimenBee()){_notice=_status;_noticeUntil=_system->getMillis()+5000;}return true;
 }
 const uint item=specimenDisplayItem(_progress,_specimenBoard);
 if(!loadBackground(_specimenBoard ? 3:2))return true;
 if(item && !_progress.campaign.get(1,70)){
  const auto *name=itemMessage(item);if(name && showMessage("Take the "+name->text+"?<YN>",true)){_specimenItem=item;_specimenDialog=1;}else loadBackground(_specimenReturnCut);
 }else if(specimenRoomMessage(_specimenBoard ? 6:4,!_specimenBoard && !_progress.campaign.get(1,70)))_specimenDialog=!_specimenBoard && !_progress.campaign.get(1,70) ? 3:6;
 return true;
}
bool ProbeEngine::useSpecimenItem(uint item){
 if(_customRoom || !_specimen.loaded || specimenBusy() || (item!=115 && item!=116 && item!=118) || _progress.campaign.get(1,70))return false;
 const uint useOffset=item==115 ? 0:item==116 ? 1:2;
 for(uint board=0;board<2;++board)if(!specimenDisplayItem(_progress,board) && canReachEvent(_events[4+board*4+useOffset],_playerPosition,_playerYaw)){
  const auto *name=itemMessage(item);if(!name || !loadInventoryIcon(item))return false;
  if(showMessage("Place the "+name->text+" in the collection?<YN>",true)){
   _specimenReturnCut=_cameraIndex;_specimenBoard=board;_specimenItem=item;_specimenDialog=4;_inventoryOpen=false;
  }return true;
 }
 return false;
}
bool ProbeEngine::specimenDialog(bool accept){
 if(!_specimenDialog)return false;if(accept && _dialogPage+1<_dialogPages.size())return false;
 const uint action=_specimenDialog,board=_specimenBoard,item=_specimenItem;_specimenDialog=0;_dialogPages.clear();_dialogPage=0;
 const uint event=action==2 ? 1:action==5 ? 13:boardEvent(board);
 const bool reachable=_specimen.loaded && _progress.health && event<_events.size() && canReachEvent(_events[event],_playerPosition,_playerYaw);
 if(action==6){loadBackground(selectCamera(_cameraRegions,_playerPosition,_specimenReturnCut));return true;}
 if(!reachable){loadBackground(selectCamera(_cameraRegions,_playerPosition,_specimenReturnCut));return true;}
 if(action==1 || action==2 || action==5){
  const uint taking=action==1 ? item:action==2 ? 117:57;
  if(accept){
   if(!loadInventoryIcon(taking)){loadBackground(_specimenReturnCut);return true;}
   const bool taken=action==1 ? specimenTake(_progress,board,item):action==2 ? specimenTakeHook(_progress):specimenCollectCrest(_progress);
   if(taken){if(_sound)_sound->pickup();debug("HD specimen: collected item%u; original held/collected flags retained",taking);}
   else {_notice="There is no room in your inventory.";_noticeUntil=_system->getMillis()+4000;}
   configureSpecimenEvents(_events,_progress,_status);
  }
  if(action==1 && !board && !_progress.campaign.get(1,70)){if(specimenRoomMessage(4,true))_specimenDialog=3;return true;}
  if(action==2 || (action==1 && board)){if(specimenRoomMessage(action==2 ? 5:6))_specimenDialog=6;return true;}
  loadBackground(selectCamera(_cameraRegions,_playerPosition,_specimenReturnCut));return true;
 }
 if(action==4){
  if(accept && _inventorySelection<_progress.inventory.capacity && _progress.inventory.slots[_inventorySelection].item==item && specimenPlace(_progress,board,_inventorySelection)){
   configureSpecimenEvents(_events,_progress,_status);if(_sound)_sound->roomCue(0x14);
   if(loadBackground(board ? 3:2) && specimenRoomMessage(board ? 6:4,!board))_specimenDialog=board ? 6:3;
   debug("HD specimen: original item%u placed on board%u",item,board);
  }return true;
 }
 if(action==3){
  if(!accept){if(_sound)_sound->confirm();loadBackground(selectCamera(_cameraRegions,_playerPosition,_specimenReturnCut));return true;}
  if(_sound)_sound->roomCue(0x16);
  if(!specimenReady(_progress)){if(specimenRoomMessage(7))_specimenDialog=6;return true;}
  if(!loadBackground(2))return true;
  _specimenAction=1;_specimenTime=0;_specimenPanelOffset=0;memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();return true;
 }
 return true;
}
bool ProbeEngine::beginSpecimenBee(){
 if(!_specimen.loaded || !_progress.campaign.get(1,70) || _progress.campaign.get(1,79) || _specimen.beeModel.motions.size()<=31 || _motions.size()<=56)return false;
 const uint previous=_cameraIndex;
 for(uint cut:{2U,4U})if(!loadBackground(cut)){loadBackground(previous);return false;}
 if(!loadBackground(previous))return false;
 _specimenBeeModel=SceneActorModel();_specimenBeeModel.mesh=_specimen.beeModel.mesh;_specimenBeeModel.bones=_specimen.beeModel.bones;
 _specimenPlayerModel=SceneActorModel();_specimenPlayerModel.mesh=_playerMesh;_specimenPlayerModel.bones=_bones;
 _specimenRelease=SpecimenBeeReleaseState();_specimenBee=EnemyActor();_specimenBeeVisible=false;_specimenPlayerPose.clear();
 _specimenBeeTransform=SceneActorTransform();_specimenPlayerTransform=SceneActorTransform();
 _specimenAction=2;_specimenTime=0;memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_running=false;
 return updateSpecimen(1);
}
bool ProbeEngine::updateSpecimen(uint32 elapsed){
 if(!_specimen.loaded || !_roomMode || _customRoom || !elapsed || _paused || _focusPaused || _gameMenuOpen || _gameOver.active || _inventoryOpen || _boxOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone || _doorTransition.active())return false;
 const float units=MIN<uint32>(elapsed,100)*.03f;
 if(_specimenAction==1){
  const float before=_specimenTime;_specimenTime+=units;
  if(before<30 && _specimenTime>=30 && _sound)_sound->roomCue(0x15);
  const float t=MAX(0.f,_specimenTime-30);
  //61c090:54 increments+.6,2 increments-.6,2-unit pause,+1.2,35-unit wait.
  _specimenPanelOffset=t<=54 ? t*.6000000238418579f:t<=56 ? 32.400001525878906f-(t-54)*.6000000238418579f:t<58 ? 31.200000762939453f:t<59 ? 31.200000762939453f+(t-58)*1.2000000476837158f:32.400001525878906f;
  if(_specimenTime>=124){
   specimenSolve(_progress);_specimenAction=0;_specimenPanelOffset=0;configureSpecimenEvents(_events,_progress,_status);loadBackground(selectCamera(_cameraRegions,_playerPosition,_specimenReturnCut));
   debug("HD specimen: original case raised; bank1/70 set, bee release still pending");
  }return true;
 }
 if(_specimenAction!=2){
  if(!_specimenNormal.active && _progress.campaign.get(1,79) && !_progress.campaign.get(2,262) && !beginSpecimenBeeNormal())return false;
  return updateSpecimenBeeNormal(elapsed);
 }
 const auto &motions=_specimen.beeModel.motions;

 if(_specimenRelease.phase==5 && !_specimenPlayerPose.empty())_motionFrame=MIN(float(_motions[_motionIndex].frames-1),_motionFrame+units);
 // Commit this frame's actual root displacement before completion requests
 // publish the final player transform.
 if(_specimenRelease.phase==5 && !poseSceneActor(_specimenPlayerModel,_motions[_motionIndex],_motionFrame,_specimenPlayerRoot,_specimenPlayerTransform,_specimenPlayerPose,_status,nullptr,&_specimenPlayerNormals))return false;
 SpecimenBeeReleaseInput input;input.frameStep=units;input.sex=_progress.character;
 input.beeMotionFinished=_specimenBeeVisible && _specimenBee.frame>=motions[_specimenBee.motion].frames-1;
 input.playerMotionFinished=_specimenRelease.phase==5 && _motionFrame>=_motions[_motionIndex].frames-1;
 Common::Array<SpecimenBeeReleaseRequest> requests;if(!advanceSpecimenBeeRelease(_specimenRelease,input,requests))return false;
 for(const auto &r:requests)switch(r.operation){
 case kSpecimenReleaseFlag:specimenReleaseBee(_progress);break;
 case kSpecimenReleaseSpawn:if(!beginSpecimenBeeNormal(true))return false;break;
 case kSpecimenReleaseDisableBee:_specimenNormal.enabled=false;break;
 case kSpecimenReleaseEnableBee:_specimenNormal.enabled=true;break;
 case kSpecimenReleaseBeeAction:setBeeAction(_specimenNormal.actor,r.a,r.b,r.c,r.d);break;
 case kSpecimenReleaseCamera:if(!loadBackground(r.a))return false;break;
 case kSpecimenReleasePlaceBee:_specimenBeeTransform.position=specimenBeeReleasePosition(r.a!=0);_specimenNormal.actor.position=_specimenBeeTransform.position;_specimenNormal.actor.angles.y()=specimenBeeReleaseYaw(r.a!=0);_specimenBeeTransform.rotation=Math::Vector4d(0,sinf(specimenBeeReleaseYaw(r.a!=0)/2),0,cosf(specimenBeeReleaseYaw(r.a!=0)/2));break;
 case kSpecimenReleaseBeeScale:_specimenBeeTransform.scale=specimenBeeReleaseScale(r.a!=0);_specimenNormal.actor.scale=_specimenBeeTransform.scale;break;
 case kSpecimenReleaseBeeMotion:
  _specimenBee.motion=r.a;_specimenBee.frame=0;_specimenBeeVisible=true;if(!specimenBeeMotion(r.a,r.b,r.c,float(r.d)))return false;break;
 case kSpecimenReleasePlacePlayer:_playerPosition=specimenBeeReleasePosition(true);_playerYaw=specimenBeeReleaseYaw(true);_specimenPlayerTransform.position=_playerPosition;_specimenPlayerTransform.rotation=Math::Vector4d(0,sinf(_playerYaw/2),0,cosf(_playerYaw/2));break;
 case kSpecimenReleasePlayerMotion:_motionIndex=r.a;_motionFrame=0;_animate=true;_motionBlend=LocomotionBlend();if(!bindSceneActorRoot(_motions[r.a],0,_specimenPlayerRoot))return false;break;
 case kSpecimenReleaseRoomSound:if(!_sound || (r.a==1 ? !_sound->roomCue(r.b):r.a==2 ? !_sound->beeCue(r.b,0):true))return false;break;
 case kSpecimenReleasePlayerDamage:_progress.health-=MIN<uint>(_progress.health,r.a);break;
 case kSpecimenReleaseFinish:
  _specimenAction=0;_specimenNormal.scripted=false;_specimenNormal.enabled=true;_playerPosition=_specimenPlayerTransform.position;_motionIndex=0;_motionFrame=0;updatePose();configureSpecimenEvents(_events,_progress,_status);
  loadBackground(selectCamera(_cameraRegions,_playerPosition,_specimenReturnCut));debug("HD specimen: scripted bee sting completed; original normal bee controller retained");break;
 default:break; // UI/control ownership is held by specimenBusy, scene-local spawn by the loaded model.
 }

 if(_specimenAction==2 && _specimenRelease.phase==5 && !poseSceneActor(_specimenPlayerModel,_motions[_motionIndex],_motionFrame,_specimenPlayerRoot,_specimenPlayerTransform,_specimenPlayerPose,_status,nullptr,&_specimenPlayerNormals))return false;
 if(_specimenNormal.initialized){
  if(_specimenAction==2 && _specimenRelease.phase==5){Common::Array<Math::Vector3d> unused;if(!posePlayer(_playerMesh,_bones,&_motions[_motionIndex],_motionFrame,unused,_status,false,&_specimenNormal.playerBones))return false;}
  if(!updateSpecimenBeeNormal(elapsed))return false;
 }
 return true;
}
void ProbeEngine::skipSpecimen(){for(uint i=0;i<1500 && _specimenAction!=0;++i)if(!updateSpecimen(100))break;}
void ProbeEngine::drawSpecimen(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || !_specimen.loaded)return;RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status))return;
 if(specimenFileItem(_progress)){
  const auto &s=_specimen;_staticRaster.draw(screen,s.fileModel.mesh,projection,Math::Vector3d(351.59228515625f,90,-96.45186614990234f),.4363323154449463f,depth,&s.fileModel.materials,&s.fileModel.textures,&s.filePose,&flash,&s.fileNormals,nullptr,0,&lighting);
 }
 Common::Array<SpecimenObject> objects;specimenObjects(_progress,objects);
 const bool cached=_staticRaster.enabled;
 for(auto object:objects){
  _staticRaster.enabled=cached && !(_specimenAction==1 && _specimenTime>=30 && _specimenTime<89 && (object.item==0 || object.item==115));
  if((object.item==0 || object.item==115) && _specimenAction==1)object.position.y()+=_specimenPanelOffset;
  if(!object.item){const auto &s=_specimen;_staticRaster.draw(screen,s.caseModel.mesh,projection,object.position,0,depth,&s.caseModel.materials,&s.caseModel.textures,&s.casePose,&flash,&s.caseNormals,nullptr,0,&lighting);continue;}
  for(const auto &m:_specimen.models)if(m.item==object.item){_staticRaster.draw(screen,m.model.mesh,projection,object.position,0,depth,&m.model.materials,&m.model.textures,&m.pose[object.orientation],&flash,&m.normals[object.orientation],nullptr,0,&lighting);break;}
 }
 _staticRaster.enabled=cached;
 if(_specimenBeeVisible)drawPlayer(screen,_specimen.beeModel.mesh,projection,Math::Vector3d(),0,depth,&_specimen.beeModel.materials,&_specimen.beeModel.textures,&_specimenBee.pose,&flash,&_specimenBee.normalPose);
 if(((_specimenAction==2 && _specimenRelease.phase>=5) || specimenBeeCaptured()) && !_specimenPlayerPose.empty())drawPlayer(screen,_playerMesh,projection,Math::Vector3d(),0,depth,&_playerMaterials,&_playerTextures,&_specimenPlayerPose,&flash,&_specimenPlayerNormals);
}
} }
