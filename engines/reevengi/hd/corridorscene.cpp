/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/algorithm.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::corridorPickupVisible(const RoomPickup &pickup)const{
 return _customRoom || _stage!=1 || _room!=8 || corridorPickupExposed(_corridor,pickup);
}
bool ProbeEngine::updatePlayerCorridorCabinet(uint32 elapsed,bool &changed){
 if(_customRoom || _stage!=1 || _room!=8 || !_corridor.loaded)return false;
 auto &s=_corridor;auto &state=s.pushing;if(_paused || !elapsed)return state.active();
 if(_knifeInput.ready || _knife.phase!=KnifeState::kLowered || _handgun.phase!=HandgunState::kLowered){cancelShelfPush();return false;}
 if(!state.active()){
  s.selected=-1;for(uint i=0;i<2;++i)if(corridorCabinetContact(i,s.positions[i],_playerPosition,_playerYaw)){s.selected=i;break;}
  if(s.selected<0){state.dwell=0;return false;}
 }
 if(s.selected<0 || s.selected>1)return false;
 const uint index=s.selected;const auto b=corridorCabinetBody(index);bool handled=state.active();float remaining=MIN<uint32>(elapsed,100)*.03f;
 const bool held=_keys[0] && !_keys[1] && !_keys[2] && !_keys[3] && !_keys[4] && !_keys[5];
 while(remaining>.00001f){const float units=MIN(remaining,1.f);remaining-=units;ShelfPushState next=state;Math::Vector3d delta;
  if(!advanceShelfPush(next,units,held,corridorCabinetContact(index,s.positions[index],_playerPosition,_playerYaw),false,delta))break;
  if(!state.active() && !next.active()){state=next;continue;}handled=true;
  bool blocked=!corridorCabinetStepClear(s,index,delta);const auto center=s.positions[index]+delta+b.center;
  for(const auto &actor:_enemies.actors)if(actor.health && fabsf(actor.position.y()-s.positions[index].y())<40 && fabsf(actor.position.x()-center.x())<b.halfX+30 && fabsf(actor.position.z()-center.z())<b.halfZ+30)blocked=true;
  if(blocked){cancelShelfPush();state.dwell=0;changed=true;break;}
  Math::Vector3d target=_playerPosition;
  if(next.active()){
   const bool axisX=next.direction==1 || next.direction==3;const uint lateral=axisX ? 2 : 0,normal=axisX ? 0 : 2;const float half=axisX ? b.halfZ : b.halfX;
   target.getData()[lateral]=CLIP(target.getData()[lateral],center.getData()[lateral]-MAX(0.f,half-30),center.getData()[lateral]+MAX(0.f,half-30));
   target.getData()[normal]=center.getData()[normal]+((next.direction==1 || next.direction==2) ? 1 : -1)*((axisX ? b.halfX : b.halfZ)+30);
  }
  // Resolve the player against the other cabinet and the room. The pushed
  // face uses the source30-unit hand/body anchor rather than self-blocking.
  auto feet=_playerPosition;moveInRoom(s.baseCollision,feet,target-_playerPosition);
  const auto ob=corridorCabinetBody(1-index);const auto op=feet-s.positions[1-index]-ob.center;
  if((feet-target).length()>2 || (fabsf(op.x())<ob.halfX+25 && fabsf(op.z())<ob.halfZ+25)){cancelShelfPush();state.dwell=0;changed=true;break;}
  const bool cue=next.phase==3 && (state.phase==2 || next.frame<state.frame),stop=state.active() && !next.active();
  s.positions[index]+=delta;_playerPosition=feet;state=next;buildCorridorCollision(s,_collisionMesh);
  if(state.active()){const float headings[]={0,float(-M_PI/2),float(M_PI),float(M_PI/2),0};_playerYaw=headings[state.direction];_motionIndex=state.motion;_motionFrame=state.frame;_animate=true;}else{_motionIndex=0;_motionFrame=0;}
  if(_sound && cue)_sound->shelfCue();if(_sound && stop)_sound->stopShelfCue();changed=true;
 }
 if(handled){updatePose();if(_automaticCamera){const uint cut=selectCamera(_cameraRegions,_playerPosition,_cameraIndex);if(cut!=_cameraIndex)loadBackground(cut);}}return handled;
}
void ProbeEngine::drawCorridorCabinets(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash,CorridorCabinetPass pass){
 if(_customRoom || _stage!=1 || _room!=8 || !_corridor.loaded)return;
 RoomDiffuseLighting lighting;if(!prepareRoomDiffuseLighting(_roomGeometry,_cameraIndex,0x13,lighting,_status,true))return;
 RoomDiffuseLighting instanceLighting[2]={lighting,lighting};
 // Small rigid furniture can prepare point-light SH once at its body centre.
 // The normal map still evaluates this directional lighting per fragment.
 // This keeps the added surface detail affordable while actually pushing.
 for(uint i=0;i<2;++i){auto &l=instanceLighting[i];const auto point=_corridor.positions[i]+corridorCabinetBody(i).center;const float sample[]={point.x(),point.y(),point.z(),0};
  for(const auto &lamp:l.points){ShaderSHCoefficients sh;const bool ok=lamp.kind==0x6a2ec243 ? prepareSpotSH(lamp.position.getData(),lamp.direction.getData(),lamp.color.getData(),lamp.start,lamp.end,lamp.cone,lamp.spread,sample,sh,_status):preparePointSH(lamp.position.getData(),lamp.color.getData(),lamp.start,lamp.end,sample,sh,_status);if(!ok)return;
   for(uint c=0;c<3;++c)for(uint k=0;k<9;++k)l.ambient.channel[c][k]+=sh.channel[c][k];
  }l.points.clear();
 }
 const bool cacheEnabled=_staticRaster.enabled;_staticRaster.enabled=cacheEnabled && !_corridor.pushing.active();
 if(pass!=kCabinetGlass)for(uint i=0;i<2;++i)_staticRaster.draw(screen,_corridor.opaque,projection,_corridor.positions[i],i ? float(M_PI/2) : 0,depth,&_corridor.opaqueMaterials,&_corridor.cabinet.textures,&_corridor.pose,&flash,&_corridor.normals,nullptr,0,&instanceLighting[i]);
 _staticRaster.enabled=cacheEnabled;
 if(pass==kCabinetOpaque)return;
 // Glass has no reusable final colour: actors can move behind it. Sort the
 // two instances' original triangles together, back to front in this view.
 struct Face { SceneTriangle triangle;uint instance;float z;uint order; };
 Common::Array<Face> faces;
 for(uint i=0;i<2;++i)for(const auto &triangle:_corridor.glass.triangles){
  Math::Vector3d center;for(uint v:triangle.vertex)center+=_corridor.pose[v];center/=3;
  const float yaw=i ? float(M_PI/2):0,cosine=cosf(yaw),sine=sinf(yaw);
  center=Math::Vector3d(center.x()*cosine+center.z()*sine,center.y(),-center.x()*sine+center.z()*cosine)+_corridor.positions[i];
  ProjectedPoint p={};projection.project(center,p,false);Face face;face.triangle=triangle;face.instance=i;face.z=p.z;face.order=faces.size();faces.push_back(face);
 }
 Common::sort(faces.begin(),faces.end(),[](const Face &a,const Face &b){return a.z==b.z ? a.order<b.order:a.z>b.z;});
 // Batch consecutive faces of the same instance without copying geometry.
 auto &mesh=_corridor.glass;mesh.triangles.clear();uint instance=0;
 const auto flush=[&](){if(!mesh.triangles.empty())drawPlayer(screen,mesh,projection,_corridor.positions[instance],instance ? float(M_PI/2):0,depth,&_corridor.cabinet.materials,&_corridor.cabinet.textures,&_corridor.pose,&flash,&_corridor.normals,nullptr,0,&instanceLighting[instance]);};
 for(const auto &face:faces){if(face.instance!=instance){flush();mesh.triangles.clear();instance=face.instance;}mesh.triangles.push_back(face.triangle);}flush();
 // Keep both instances' original face list for the next view/frame.
 mesh.triangles.clear();for(const auto &triangle:_corridor.cabinet.mesh.triangles)if(_corridor.cabinet.materials[triangle.material].sourceAlphaBlend)mesh.triangles.push_back(triangle);
}
} }
