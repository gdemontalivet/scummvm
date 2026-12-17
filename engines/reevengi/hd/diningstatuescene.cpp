/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/collision.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
static uint statueContact(const Math::Vector3d &shelf,const Math::Vector3d &feet,float yaw){
	if(int(feet.y()*.02f+.125f)!=int(shelf.y()*.02f+.125f))return 0;
	const ShelfBody body=diningStatueBody();const Math::Vector3d p=feet-shelf-body.center;
	yaw=fmodf(yaw+float(M_PI),float(2*M_PI));if(yaw<0)yaw+=float(2*M_PI);yaw-=float(M_PI);
	if(fabsf(p.z())<=body.halfZ*2 && fabsf(p.x())>=body.halfX && fabsf(p.x())<=body.halfX+31){
		if(p.x()>0 && yaw>=float(-3*M_PI/4) && yaw<=float(-M_PI/4))return 1;
		if(p.x()<0 && yaw>=float(M_PI/4) && yaw<=float(3*M_PI/4))return 3;
	}
	if(fabsf(p.x())<=body.halfX*2 && fabsf(p.z())>=body.halfZ && fabsf(p.z())<=body.halfZ+31){
		if(p.z()>0 && (yaw<=float(-3*M_PI/4) || yaw>=float(3*M_PI/4)))return 2;
		if(p.z()<0 && yaw>=float(-M_PI/4) && yaw<=float(M_PI/4))return 4;
	}return 0;
}
static bool statueWorldStep(const SceneMesh &mesh,const Math::Vector3d &position,const Math::Vector3d &delta){
	if(delta.getSquareMagnitude()<.000001f)return true;const ShelfBody body=diningStatueBody();
	// Native box-edge samples over the original finite-face query. Retail
	// dynamic-body filter/BVH traversal remains a separate implementation.
	for(float x:{-body.halfX,0.0f,body.halfX})for(float z:{-body.halfZ,0.0f,body.halfZ})for(float y:{50.0f,140.0f}){
		if(!x && !z)continue;const Math::Vector3d point=position+Math::Vector3d(body.center.x()+x,y,body.center.z()+z);
		for(const SceneTriangle &face:mesh.triangles){if(fabsf(face.surfaceNormal.y())>=.5f)continue;
			const Math::Vector3d triangle[]={mesh.vertices[face.vertex[0]],mesh.vertices[face.vertex[1]],mesh.vertices[face.vertex[2]]};
            // Retail queries traverse spatial bounds first. Avoid asking the
            // narrow phase to divide a parallel sweep against a distant wall.
            bool candidate=true;for(uint axis=0;axis<3;++axis){const float p=point.getData()[axis],q=p+delta.getData()[axis];float low=triangle[0].getData()[axis],high=low;for(uint i=1;i<3;++i){low=MIN(low,triangle[i].getData()[axis]);high=MAX(high,triangle[i].getData()[axis]);}if(MAX(p,q)+1<low || MIN(p,q)-1>high)candidate=false;}
            if(!candidate)continue;
            SphereSweepContact contact;bool hit=false,changed=false;
			if(!querySphereTriangle(triangle,face,point,1,delta,contact,hit,changed)){debug("HD statue invalid sweep normal%.3f %.3f %.3f point%.3f %.3f %.3f delta%.5f %.5f",face.surfaceNormal.x(),face.surfaceNormal.y(),face.surfaceNormal.z(),point.x(),point.y(),point.z(),delta.x(),delta.z());return false;}
			// Existing wall contact can slide or move away. Reject only motion
			// into its inward contact normal; otherwise a prop,
			// placed against a wall, cannot start moving.
			if(hit && Math::Vector3d::dotProduct(delta,contact.normal)>.000001f){debug("HD statue hit original wall normal%.3f %.3f %.3f point%.3f %.3f %.3f",face.surfaceNormal.x(),face.surfaceNormal.y(),face.surfaceNormal.z(),point.x(),point.y(),point.z());return false;}
		}
	}
	return true;
}
bool ProbeEngine::updatePlayerDiningStatue(uint32 elapsed,bool &changed){
	if(_customRoom || _stage!=2 || _room!=2 || !_diningStatue.loaded || !_diningStatue.visible || _diningStatue.falling)return false;
	ShelfPushState &state=_diningStatue.pushing;if(_paused || !elapsed)return state.active();
	if(_knifeInput.ready || _knife.phase!=KnifeState::kLowered || _handgun.phase!=HandgunState::kLowered){cancelShelfPush();state.dwell=0;return false;}
	const bool held=_keys[0] && !_keys[1] && !_keys[2] && !_keys[3] && !_keys[4] && !_keys[5];bool handled=state.active();float remaining=MIN<uint32>(elapsed,100)*.03f;
	const ShelfBody body=diningStatueBody();
	while(remaining>.00001f){const float units=MIN(remaining,1.0f);remaining-=units;const uint contact=statueContact(_diningStatue.position,_playerPosition,_playerYaw);ShelfPushState next=state;Math::Vector3d delta;
		if(!advanceShelfPush(next,units,held,contact,false,delta))break;if(!state.active() && !next.active()){state=next;continue;}handled=true;
		if(!statueWorldStep(_diningStatue.baseCollision,_diningStatue.position,delta)){debug("HD statue blocked by original wall at %.3f %.3f",_diningStatue.position.x(),_diningStatue.position.z());cancelShelfPush();state.dwell=0;changed=true;break;}
		const Math::Vector3d center=_diningStatue.position+delta+body.center;Math::Vector3d target=_playerPosition;
		if(next.active()){
			const bool axisX=next.direction==1 || next.direction==3;const uint lateral=axisX ? 2 : 0,normal=axisX ? 0 : 2;const float half=axisX ? body.halfZ : body.halfX;
			const float difference=target.getData()[lateral]-center.getData()[lateral];if(fabsf(difference)>1.100000023841858f){if(difference<-(half-30))target.getData()[lateral]+=units;else if(difference>half-30)target.getData()[lateral]-=units;}
			target.getData()[normal]=center.getData()[normal]+((next.direction==1 || next.direction==2) ? 1 : -1)*((axisX ? body.halfX : body.halfZ)+30);
		}
		Math::Vector3d feet=_playerPosition;moveInRoom(_diningStatue.baseCollision,feet,target-_playerPosition);if((feet-target).length()>2){debug("HD statue player anchor rejected target%.3f %.3f actual%.3f %.3f",target.x(),target.z(),feet.x(),feet.z());cancelShelfPush();state.dwell=0;changed=true;break;}
		const bool cue=next.phase==3 && (state.phase==2 || next.frame<state.frame),stop=state.active() && (!next.active() || (next.phase==5 && state.phase!=5));
		const Math::Vector3d proposed=_diningStatue.position+delta;SceneMesh collision;if(!buildDiningStatueCollision(_diningStatue,collision,&proposed))break;
		_diningStatue.position=proposed;_collisionMesh=collision;_playerPosition=feet;state=next;
		if(state.active()){const float headings[]={0,float(-M_PI/2),float(M_PI),float(M_PI/2),0};const float difference=fmodf(headings[state.direction]-_playerYaw+float(3*M_PI),float(2*M_PI))-float(M_PI);_playerYaw+=CLIP(difference,-.104719758f*units,.104719758f*units);_motionIndex=state.motion;_motionFrame=state.frame;_animate=true;}else{_motionIndex=0;_motionFrame=0;}
		if(_sound && stop)_sound->stopShelfCue();if(_sound && cue)_sound->shelfCue();changed=true;
	}
	if(handled && _events.size()>1 && _events[1].enabled && _events[1].areaType==3 && _events[1].type==0 && _events[1].number==1 && insidePolygon(_events[1].polygon,_diningStatue.position.x(),_diningStatue.position.z())){
  // Source612e30 replaces the pushed object at c46730 and plays its
  // authored fall clip0 in cut6. Publish the completion flag only at end.
  const uint old=_cameraIndex;
  if(loadBackground(6)){
   _diningStatue.returnCut=old;
   cancelShelfPush();_diningStatue.falling=true;_diningStatue.westBarrierActive=false;_diningStatue.frame=0;_diningStatue.position=Math::Vector3d(-85.20000457763672f,400,198.60000610351562f);
   _diningStatue.transform=SceneActorTransform();_diningStatue.transform.position=_diningStatue.position;
   bindSceneActorRoot(_diningStatue.motions[0],0,_diningStatue.root);
   poseSceneActor(_diningStatue.object,_diningStatue.motions[0],0,_diningStatue.root,_diningStatue.transform,_diningStatue.pose,_status);
   buildDiningStatueCollision(_diningStatue,_collisionMesh);memset(_keys,0,sizeof(_keys));_sound->roomCue(21);changed=true;
  }
 }
 if(handled){updatePose();if(_automaticCamera && !_diningStatue.falling){const uint cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);if(cut!=_cameraIndex)loadBackground(cut);}}return handled;
}

bool ProbeEngine::updateDiningStatue(uint32 elapsed){
 if(!diningStatueBusy() || !elapsed || _paused || _focusPaused || _gameMenuOpen || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone)return false;
 DiningStatueScene &scene=_diningStatue;scene.frame=MIN(float(scene.motions[0].frames-1),scene.frame+MIN<uint32>(elapsed,100)*.03f);
 if(!poseSceneActor(scene.object,scene.motions[0],scene.frame,scene.root,scene.transform,scene.pose,_status))return false;
 Common::Array<Math::Vector3d> local;
 if(!posePlayerWithNormals(scene.object.mesh,scene.object.bones,&scene.motions[0],scene.frame,local,scene.normals,_status))return false;
 const Math::Vector3d q(scene.transform.rotation.x(),scene.transform.rotation.y(),scene.transform.rotation.z());
 for(auto &n:scene.normals){const auto t=Math::Vector3d::crossProduct(q,n)*2;n+=t*scene.transform.rotation.w()+Math::Vector3d::crossProduct(q,t);}
 if(scene.frame>=scene.motions[0].frames-1){
  scene.falling=false;scene.visible=false;_progress.campaign.set(1,69);_sound->roomCue(20);
  _motionIndex=0;_motionFrame=0;updatePose();loadBackground(selectCamera(_cameraRegions,_playerPosition,scene.returnCut));
  debug("HD dining statue: original fall finished; bank1/69 reveals broken statue and Blue Gemstone downstairs");
 }return true;
}
void ProbeEngine::drawDiningStatue(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
 if(_customRoom || !_diningStatue.loaded || !_diningStatue.visible)return;
 const auto &s=_diningStatue;RoomDiffuseLighting lighting;
 if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status))return;
 drawPlayer(screen,s.object.mesh,projection,s.falling ? Math::Vector3d() : s.position,0,depth,&s.object.materials,&s.object.textures,&s.pose,&flash,&s.normals,nullptr,0,&lighting);
}
} }
