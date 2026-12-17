/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/collision.h"
namespace Reevengi { namespace HD {
static uint pianoContact(const Math::Vector3d &shelf,const Math::Vector3d &feet,float yaw){
	if(int(feet.y()*.02f+.125f)!=int(shelf.y()*.02f+.125f))return 0;
	const ShelfBody body=pianoBookcaseBody();const Math::Vector3d p=feet-shelf-body.center;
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
static bool bookcaseWorldStep(const SceneMesh &mesh,const Math::Vector3d &position,const Math::Vector3d &delta){
	if(delta.getSquareMagnitude()<.000001f)return true;const ShelfBody body=pianoBookcaseBody();
	// Native box-edge samples over the original finite-face query. Retail
	// dynamic-body filter/BVH traversal remains a separate implementation.
	for(float x:{-body.halfX,0.0f,body.halfX})for(float z:{-body.halfZ,0.0f,body.halfZ})for(float y:{50.0f,140.0f}){
		if(!x && !z)continue;const Math::Vector3d point=position+Math::Vector3d(body.center.x()+x,y,body.center.z()+z);
		for(const SceneTriangle &face:mesh.triangles){if(fabsf(face.surfaceNormal.y())>=.5f)continue;
			const Math::Vector3d triangle[]={mesh.vertices[face.vertex[0]],mesh.vertices[face.vertex[1]],mesh.vertices[face.vertex[2]]};SphereSweepContact contact;bool hit=false,changed=false;
			if(!querySphereTriangle(triangle,face,point,1,delta,contact,hit,changed))return false;
			// Existing wall contact can slide or move away. Reject only motion
			// into its inward contact normal; otherwise the authored bookcase,
			// placed flush against the rear wall, can never start moving.
			if(hit && Math::Vector3d::dotProduct(delta,contact.normal)>.000001f)return false;
		}
	}
	return true;
}
bool ProbeEngine::updatePlayerPianoShelf(uint32 elapsed,bool &changed){
	if(_customRoom || _stage!=1 || _room!=15 || !_piano.loaded)return false;
	ShelfPushState &state=_piano.pushing;if(_paused || !elapsed)return state.active();
	if(_knifeInput.ready || _knife.phase!=KnifeState::kLowered || _handgun.phase!=HandgunState::kLowered){cancelShelfPush();state.dwell=0;return false;}
	const bool held=_keys[0] && !_keys[1] && !_keys[2] && !_keys[3] && !_keys[4] && !_keys[5];bool handled=state.active();float remaining=MIN<uint32>(elapsed,100)*.03f;
	const ShelfBody body=pianoBookcaseBody();
	while(remaining>.00001f){const float units=MIN(remaining,1.0f);remaining-=units;const uint contact=pianoContact(_piano.bookcasePosition,_playerPosition,_playerYaw);ShelfPushState next=state;Math::Vector3d delta;
		if(!advanceShelfPush(next,units,held,contact,false,delta))break;if(!state.active() && !next.active()){state=next;continue;}handled=true;
		if(!bookcaseWorldStep(_piano.baseCollision,_piano.bookcasePosition,delta)){cancelShelfPush();state.dwell=0;changed=true;break;}
		const Math::Vector3d center=_piano.bookcasePosition+delta+body.center;Math::Vector3d target=_playerPosition;
		if(next.active()){
			const bool axisX=next.direction==1 || next.direction==3;const uint lateral=axisX ? 2 : 0,normal=axisX ? 0 : 2;const float half=axisX ? body.halfZ : body.halfX;
			const float difference=target.getData()[lateral]-center.getData()[lateral];if(fabsf(difference)>1.100000023841858f){if(difference<-(half-30))target.getData()[lateral]+=units;else if(difference>half-30)target.getData()[lateral]-=units;}
			target.getData()[normal]=center.getData()[normal]+((next.direction==1 || next.direction==2) ? 1 : -1)*((axisX ? body.halfX : body.halfZ)+30);
		}
		Math::Vector3d feet=_playerPosition;moveInRoom(_piano.baseCollision,feet,target-_playerPosition);if((feet-target).length()>2){cancelShelfPush();state.dwell=0;changed=true;break;}
		const bool cue=next.phase==3 && (state.phase==2 || next.frame<state.frame),stop=state.active() && (!next.active() || (next.phase==5 && state.phase!=5));
		const Math::Vector3d proposed=_piano.bookcasePosition+delta;SceneMesh collision;if(!buildPianoCollision(_piano,collision,&proposed))break;
		_piano.bookcasePosition=proposed;_collisionMesh=collision;_playerPosition=feet;state=next;
		if(state.active()){const float headings[]={0,float(-M_PI/2),float(M_PI),float(M_PI/2),0};const float difference=fmodf(headings[state.direction]-_playerYaw+float(3*M_PI),float(2*M_PI))-float(M_PI);_playerYaw+=CLIP(difference,-.104719758f*units,.104719758f*units);_motionIndex=state.motion;_motionFrame=state.frame;_animate=true;}else{_motionIndex=0;_motionFrame=0;}
		if(_sound && stop)_sound->stopShelfCue();if(_sound && cue)_sound->shelfCue();changed=true;
	}
	if(handled){updatePose();if(_automaticCamera){const uint cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);if(cut!=_cameraIndex)loadBackground(cut);}}return handled;
}
void ProbeEngine::drawPiano(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash){
	if(_customRoom || _stage!=1 || _room!=15 || !_piano.loaded)return;
	drawPlayer(screen,_piano.bookcase.mesh,projection,_piano.bookcasePosition,0,depth,&_piano.bookcase.materials,&_piano.bookcase.textures,&_piano.bookcasePose,&flash);
	if(_progress.campaign.get(0,70))for(const PickupModel &model:_pickupModels)if(model.item==71){
		Common::Array<Math::Vector3d> pose,normals;for(const Math::Vector3d &v:model.mesh.vertices){const Math::Vector3d p=v*.5f;pose.push_back(Math::Vector3d(p.x(),p.y()*cosf(-.26f)-p.z()*sinf(-.26f),p.y()*sinf(-.26f)+p.z()*cosf(-.26f)));}
		for(const auto &n:model.mesh.normals)normals.push_back(Math::Vector3d(n.x(),n.y()*cosf(-.26f)-n.z()*sinf(-.26f),n.y()*sinf(-.26f)+n.z()*cosf(-.26f)));
		drawPlayer(screen,model.mesh,projection,Math::Vector3d(-87.80000305175781f,91.5f,69.30000305175781f),-float(M_PI/2),depth,&model.materials,&model.textures,&pose,&flash,&normals);
	}
	const uint emblem=pianoEmblem(_progress);
	if(_cameraIndex!=5 && emblem)for(const PickupModel &model:_pickupModels)if(model.item==emblem)
		drawPlayer(screen,model.mesh,projection,Math::Vector3d(-292.8999938964844f,51,-551),0,depth,&model.materials,&model.textures,nullptr,&flash);
	// Original room event103 exposes the moving gate only in cut5. Other
	// views use their authored backdrop; drawing it there duplicates scenery.
	if(_cameraIndex==5)drawPlayer(screen,_piano.gate.mesh,projection,_piano.gatePosition,0,depth,&_piano.gate.materials,&_piano.gate.textures,&_piano.gatePose,&flash);
}
} }
