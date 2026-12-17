/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::interactCabinLedge(){
 if(_customRoom||_stage!=3||_room!=0x14||cabinLedgeBusy()||_inventoryOpen||!_dialogPages.empty())return false;
 CabinLedge next;if(!findCabinLedge(_collisionMesh,_motions,_playerPosition,_playerYaw,next))return false;
 _cabinLedge=next;_motionBlend=LocomotionBlend();_motionIndex=playerLocomotionMotion(_progress.health,_progress.maxHealth,_progress.poisonFlags,0,false);_motionFrame=0;_animate=true;
 memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_running=false;return true;
}
bool ProbeEngine::updateCabinLedge(uint32 elapsed){
 if(!cabinLedgeBusy()||!elapsed||_paused||_focusPaused||_gameMenuOpen||_inventoryOpen||_boxOpen||_examineOpen||_filesOpen||!_dialogPages.empty()||_saveMenuMode!=kSaveMenuNone)return false;
 auto&s=_cabinLedge;const float units=MIN<uint32>(elapsed,100)*.03f;
 if(s.phase==1){
  _motionFrame=playbackFrame(_motions[_motionIndex],_motionFrame+units);
  auto delta=s.anchor-_playerPosition;delta.y()=0;const float distance=delta.length();
  if(distance>.001f){const float advance=MIN(distance,units*3);moveInRoom(_collisionMesh,_playerPosition,delta*(advance/distance));}
  float angle=fmodf(s.yaw-_playerYaw+float(3*M_PI),float(2*M_PI))-float(M_PI);
  _playerYaw+=CLIP(angle,-units*.13962634f,units*.13962634f);
  if((_playerPosition-s.anchor).length()<.01f&&fabsf(angle)<units*.13962634f+.0001f){_playerYaw=s.yaw;s.phase=2;_motionIndex=s.motion;_motionFrame=0;}
  updatePose();publishNativePlayerClass(1,s.motion==6?10:11);return true;
 }
 // Consume the actual common6/7 root once, using the same live motion frame
 // that poses Chris/Jill. No interpolated Y path or independent timer.
 const auto&clip=_motions[s.motion];const float next=MIN(float(clip.frames-1),_motionFrame+units);Math::Vector3d root;
 if(!rootTranslationDelta(clip,0,next,root)){_status="Original Cabin ledge root could not be sampled";return false;}
 _playerPosition=s.anchor+cabinLedgeRoot(root,s.yaw);_motionIndex=s.motion;_motionFrame=next;updatePose();
 if(next>=clip.frames-1){s=CabinLedge();_motionIndex=0;_motionFrame=0;updatePose();}
 publishNativePlayerClass(1,s.phase?(s.motion==6?10:11):0);
 if(_automaticCamera){const int cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);if(cut!=int(_cameraIndex))loadBackground(cut);}
 return true;
}
} }
