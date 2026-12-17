/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/poolnative.h"
#include "engines/reevengi/hd/playerscript.h"
#include "engines/reevengi/hd/sourceeuler.h"
#include "engines/reevengi/hd/texture.h"
#include "engines/reevengi/hd/collision.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
#include "video/avi_decoder.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
bool readPool(Common::SeekableReadStream &file,const ArcIndex &arc,const char *name,uint32 kind,Common::Array<byte>&data,Common::String&e){
 for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==name&&arc.entries()[i].type==kind)return arc.readEntry(file,i,data,e);
 e=Common::String("Missing courtyard resource: ")+name;return false;
}
bool unavailable(Common::String&e){e="This adapter does not own the full source player reset";return false;}
bool loadPoolMovie(Video::AVIDecoder &movie,Common::String&error){
 auto*stream=Common::FSNode(ConfMan.getPath("hd_movie_cache").join("pool-drain.avi")).createReadStream();
 if(!stream||!movie.loadStream(stream)||movie.getWidth()!=int(kWideWidth)||movie.getHeight()!=int(kWideHeight)||movie.getFrameCount()!=395){error="Original courtyard drain movie cache is absent or invalid";return false;}return true;
}
float edge(const ProjectedPoint&a,const ProjectedPoint&b,float x,float y){return (x-a.x)*(b.y-a.y)-(y-a.y)*(b.x-a.x);}
}
PoolNativeOwner::PoolNativeOwner(ProbeEngine&e):_e(e),_equipment(e._nativeActorLives,e._nativeActorSerial,e._nativeExecution,_binding,ConfMan.getPath("path")){}
PoolNativeOwner::~PoolNativeOwner(){
 Common::String error;
 if(_equipment.size()){
  auto *p=_equipment.resolveCrank(_control.held1D64);if(p)p->removeVirtual3C(error);
  _e._nativeExecution.updateGroup754730(19,0,0,0,error);_e._nativeExecution.updateGroup754730(19,0,0,0,error);_equipment.collectRetired();
 }
}
bool PoolNativeOwner::load(const ProgressState&progress,uint sourceContext){
 Common::Array<byte> data;auto&e=_e;
 if(!readPool(e._file,e._archive,"scr\\water\\r30100_water",0x58a15856,data,e._status)||!decodePlayerMesh(data,_water,e._status))return false;
 Graphics::Surface normal;
 if(!readPool(e._file,e._archive,"scr\\water\\water_NM",0x241f5deb,data,e._status)||!decodeTexture(data,normal,e._status))return false;
 _normal.width=normal.w;_normal.height=normal.h;_normal.pixels.resize(normal.w*normal.h);
 for(uint y=0;y<_normal.height;++y)for(uint x=0;x<_normal.width;++x){byte a,r,g,b;normal.format.colorToARGB(normal.getPixel(x,y),a,r,g,b);_normal.pixels[y*_normal.width+x]=(uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;}
 normal.free();
 if(_water.vertices.size()!=4||_water.triangles.size()!=2||_water.uv.size()!=4){e._status="Original courtyard water mesh layout differs";return false;}
 for(const auto&uv:_water.uv)if(!uv.valid){e._status="Original courtyard water UV is absent";return false;}
 if(!readPool(e._file,e._archive,"room\\sbc\\st03\\r301\\r301e",0x51fc779f,data,e._status)||!decodeCollisionMesh(data,_barrier,e._status))return false;
 if(!readPool(e._file,e._archive,"room\\sbc\\st03\\r301\\r30112_no",0x51fc779f,data,e._status)||!decodeCollisionMesh(data,_shaftBarrier,e._status))return false;
 _baseCollision=e._collisionMesh;_viewDrained=progress.campaign.get(1,44);_platformAbsent=progress.campaign.get(1,361);_loaded=true;
 if(sourceContext==0x302&&!_platformAbsent)_arrivalEvent=100;
 return collision()&&loadPlatform(progress);
}
bool PoolNativeOwner::collision(){
 auto&e=_e;
 const auto view=[&](uint32 mask){
  SceneMesh next=_baseCollision;next.triangles.clear();
  for(const auto&t:_baseCollision.triangles)if(collisionAttributeMatches(mask,t.collisionFlags))next.triangles.push_back(t);
  if(!_viewDrained){
   const uint offset=next.vertices.size();
   for(const auto&p:_barrier.vertices)next.vertices.push_back(p);
   for(auto t:_barrier.triangles)if(collisionAttributeMatches(mask,t.collisionFlags)){for(auto&v:t.vertex)v+=offset;next.triangles.push_back(t);}
   for(uint i=0;i<3;++i){next.minimum.getData()[i]=MIN(next.minimum.getData()[i],_barrier.minimum.getData()[i]);next.maximum.getData()[i]=MAX(next.maximum.getData()[i],_barrier.maximum.getData()[i]);}
  }
  if(_platformAbsent){
   const uint offset=next.vertices.size();for(const auto&p:_shaftBarrier.vertices)next.vertices.push_back(p);
   for(auto t:_shaftBarrier.triangles)if(collisionAttributeMatches(mask,t.collisionFlags)){for(auto&v:t.vertex)v+=offset;next.triangles.push_back(t);}
  }
  return next;
 };
 // Source4FBC60 initializes player category200; ordinary enemies use100.
 // Bit30 SBC attributes exclude matching categories (79ACE0). In particular,
 // the lift's40008200 shell blocks enemies while admitting the player.
 // Keep distinct native movement views; the owned SBC registry stays intact.
 e._collisionMesh=view(0x200);_enemyCollision=view(0x100);
 if(e._roomCollision)for(auto&p:e._roomCollision->registry.proxies)if(p.groupMask==2)p.objectEnabled=!_viewDrained;
 for(uint i=0;i<4&&i<e._events.size();++i)e._events[i].enabled=_viewDrained;
 return true;
}
uint PoolNativeOwner::sourceCut(uint cut)const{
 if(_waterfall)return !_waterfallFlowing?(cut==5?11:cut==11?5:cut):cut;
 if(!_viewDrained)return cut;
 const uint pairs[][2]={{1,8},{9,3},{7,10}};
 for(const auto&p:pairs){if(cut==p[0])return p[1];if(cut==p[1])return p[0];}return cut;
}
bool PoolNativeOwner::interact(){
 auto&e=_e;if(currentPlatform()>=0){if(!startPlatform()){warning("HD pool platform start: %s",e._status.c_str());}return true;}const int ladder=currentLadder();if(ladder>=0){if(!startLadder(ladder)){warning("HD pool ladder start: %s",e._status.c_str());e._notice=e._status;e._noticeUntil=e._system->getMillis()+4000;}return true;}
 if(_waterfall||!_loaded||e._events.size()<7||!canReachEvent(e._events[6],e._playerPosition,e._playerYaw))return false;
 const auto*m=findMessageById(e._roomMessages,0);if(m)e.showMessage(m->text);return true;
}
bool PoolNativeOwner::use(uint item){
 auto&e=_e;if(item!=60||!_loaded||e._stage!=3||e._room!=1)return false;
 if(busy()){e._inventoryNotice="The mechanism is already in use.";return true;}
 if(e._events.size()<7||!canReachEvent(e._events[4],e._playerPosition,e._playerYaw))return false;
 if(!e._progress.inventory.count(60))return false;
 if(!start()){warning("HD pool operation: %s",e._status.c_str());e._inventoryNotice="The mechanism could not be operated.";return true;}
 e._inventoryOpen=false;e._inventoryMenu=e._inventoryHeader=-1;return true;
}
bool PoolNativeOwner::start(){
 auto&e=_e;if(e.playerScriptOwned()||!e._progress.health||e._playerDamage.reaction>=0)return false;
 if(!e._progress.campaign.get(1,44)){Video::AVIDecoder preflight;if(!loadPoolMovie(preflight,e._status))return false;}
 // Capture the actual current motion/end before action17 assigns3B. This
 // preserves the source reverse-start dependency on the preceding motion.
 if(!e.assignPlayerScript(e._motionIndex,uint(e._motionFrame),0x11,0))return false;
 auto&s=*e._playerScript;_control=CabinPlayerControlState();
 for(const auto&t:s.assets->body.mesh.triangles){if(t.part>=64){e._status="Courtyard player part exceeds the source visibility mask";e.releasePlayerScript();return false;}_control.parts110[t.part>>5]|=1U<<(t.part&31);}
 _control.partsKnown=_control.contextCf2e84Known=_control.contextCf2e84Present=true;
 _control.script=s.fields;_action=PoolCrankPlayer();_action.script=s.fields;
 requestPoolSquareCrank(_action,e._progress.campaign.get(1,44));
 _binding.registryOwner=&e;_binding.life=&e._nativePlayer.life;_binding.motion=&s.motion;_binding.parts110=_control.parts110;_binding.queryFF4=&_control.script.queryFF4;
 _savedQuery=e._nativePlayer.life.query;_returnCut=e._cameraIndex;_phase=1;_clock=0;_failed=false;s.equipmentVisible=false;
 return true;
}
bool PoolNativeOwner::align6818C0(const Math::Vector3d&p,float yaw,Common::String&error){return writePosition40(p,error)&&writeYaw78DF50(yaw,error);}
bool PoolNativeOwner::writePosition40(const Math::Vector3d&p,Common::String&){_e._playerScript->motion.actor.position=p;return true;}
bool PoolNativeOwner::writeYaw78DF50(float yaw,Common::String&error){return sourceEuler78D510(kSourceActorConstructorOrder38,Math::Vector3d(0,yaw,0),kSourceModernPacked,_e._playerScript->motion.actor.rotation,error);}
bool PoolNativeOwner::clearQuery4(Common::String&error){return cabinPlayerQuery476120(_action.script,~4U,error);}
bool PoolNativeOwner::cachedEnd4F4(float&v,Common::String&){v=_e._playerScript->motion.model.slots[0].end;return true;}
bool PoolNativeOwner::assign680FB0(uint32 m,uint32 start,uint32 flags,uint32 blend,Common::String&error){auto&s=*_e._playerScript;return assignCabinPlayerMotion(*s.assets,s.motion,m,start,flags,float(blend),error);}
bool PoolNativeOwner::completion487290(uint&v,Common::String&error){return queryCabinPlayerMotionCompletion(_e._playerScript->motion,v,error);}
bool PoolNativeOwner::equipment6A4C50(uint32 mode,Common::String&error){
 _control.script=_action.script;_control.crankOffset1A20=Math::Vector4d(_action.offset1A20.x(),_action.offset1A20.y(),_action.offset1A20.z(),0);
 if(!cabinPlayerEquipment6A4C50(_control,mode,*this,error))return false;_action.script=_control.script;return true;
}
bool PoolNativeOwner::resolve(CabinPlayerOwnerHandle h,CabinPlayerOwnedActor*&out,Common::String&error){
 out=_equipment.resolveCrank(h);CabinNativeHandle key;key.low=h.low;key.high=h.high;
 if(_e._nativeActorLives.resolve4EC610(key).life&&!out){error="Courtyard equipment handle resolves to another actor class";return false;}return true;
}
bool PoolNativeOwner::publishParts(const uint32(&w)[2],Common::String&error){auto&s=*_e._playerScript;return publishCabinPlayerPartView64(*s.assets,s.motion,w,error);}
bool PoolNativeOwner::createCrankProp(CabinPlayerControlState&s,bool hex,CabinPlayerOwnerHandle&h,bool&made,Common::String&error){return _equipment.createCrankProp(s,hex,h,made,error);}
bool PoolNativeOwner::assign(uint32,uint32,uint32,uint32,Common::String&e){return unavailable(e);}
bool PoolNativeOwner::restoreSavedWeapon(uint32,uint32,CabinPlayerControlState&,Common::String&e){return unavailable(e);}
bool PoolNativeOwner::admitReset(const CabinPlayerControlState&,Common::String&e){return unavailable(e);}
bool PoolNativeOwner::synchronousModelPass(CabinPlayerControlState&,Common::String&e){return unavailable(e);}
bool PoolNativeOwner::reposeWithoutClock(CabinPlayerControlState&,Common::String&e){return unavailable(e);}
bool PoolNativeOwner::verticalCacheMove681070(CabinPlayerControlState&,float,Common::String&e){return unavailable(e);}
bool PoolNativeOwner::finish(){
 auto&e=_e;
 if(e._playerScript){
  if(!equipment6A4C50(0,e._status))return false;
  if(!e._nativeExecution.updateGroup754730(19,0,0,0,e._status)||!e._nativeExecution.updateGroup754730(19,0,0,0,e._status))return false;
  _equipment.collectRetired();
  if(!e.placePlayerScript(Math::Vector3d(1163,500,-1140),Math::Vector3d(0,-2.9845130443573f,0))||!e.releasePlayerScript())return false;
 }
 e._nativePlayer.life.query=_savedQuery;
 _phase=0;_clock=0;_binding.motion=nullptr;
 if(!e.loadBackground(selectCamera(e._cameraRegions,e._playerPosition,_returnCut)))return false;
 return true;
}
bool PoolNativeOwner::movie(){
 auto&e=_e;Video::AVIDecoder movie;if(!loadPoolMovie(movie,e._status))return false;
 e._sound->transitionMusic(true);movie.start();bool skip=false;uint shown=0;
 while(!e.shouldQuit()&&!skip&&!movie.endOfVideo()){
  Common::Event event;while(e.pollInputEvent(event,true)){
   if(event.type==Common::EVENT_QUIT)e.quitGame();
   if(event.type==Common::EVENT_FOCUS_LOST&&!e._focusPaused){e._focusPaused=true;movie.pauseVideo(true);e._sound->pause(true);}
   if(event.type==Common::EVENT_FOCUS_GAINED&&e._focusPaused){e._focusPaused=false;movie.pauseVideo(false);e._sound->pause(false);}
   if(!e._focusPaused&&event.type==Common::EVENT_KEYDOWN&&!event.kbdRepeat&&(event.kbd.keycode==Common::KEYCODE_ESCAPE||event.kbd.keycode==Common::KEYCODE_RETURN||event.kbd.keycode==Common::KEYCODE_KP_ENTER))skip=true;
  }
  if(!e._focusPaused&&movie.needsUpdate()){
   const auto*frame=movie.decodeNextFrame();if(frame){Common::ScopedPtr<Graphics::Surface> rgba(frame->convertTo(Graphics::PixelFormat::createFormatRGBA32()));
    if(!rgba){e._sound->transitionMusic(false);return false;}e._system->fillScreen(0);e._system->copyRectToScreen(rgba->getPixels(),rgba->pitch,0,e._wide?0:kWidePanCenter,kWideWidth,kWideHeight);e._system->updateScreen();rgba->free();++shown;}
  }else e._system->delayMillis(2);
 }
 movie.close();e._sound->transitionMusic(false);e._richardPlayed=true;
 debug("HD courtyard drain movie: %u frames, %s",shown,skip?"skipped":"finished");return !e.shouldQuit();
}
bool PoolNativeOwner::update(uint32 elapsed){
 auto&e=_e;if(!_loaded||!elapsed||e._paused||e._focusPaused||e._gameMenuOpen||e._mapOpen||e._inventoryOpen||e._boxOpen||e._examineOpen||e._filesOpen||!e._dialogPages.empty()||e._saveMenuMode!=ProbeEngine::kSaveMenuNone||e._doorTransition.active())return false;
 if(_arrivalEvent){const uint event=_arrivalEvent;_arrivalEvent=0;if(!startPlatform(event)){_failed=true;warning("HD pool platform arrival: %s",e._status.c_str());return false;}}
 if(_climbing)return updateLadder(elapsed);
 if(_platformActive)return updatePlatform(elapsed);
 const float units=MIN<uint32>(elapsed,100)*.03f;_waterClock+=units;if(!busy())return !_viewDrained;
 _clock+=units;
 if(_phase==1){
  const float before=_clock-units;for(float cue:{16.f,88.f,160.f})if(before<cue&&_clock>=cue)e._sound->roomCue(0x40);
  if(!advancePoolCrankAction(_action,*this,e._status)){_failed=true;warning("HD courtyard crank: %s",e._status.c_str());return finish();}
  e._playerScript->fields=_action.script;_control.script=_action.script;e._nativePlayer.life.query=_action.script.queryFF4;
  if(!e.advancePlayerScript(elapsed)){_failed=true;warning("HD courtyard player: %s",e._status.c_str());return finish();}
  if(!e._nativeExecution.updateGroup754730(19,units,0,0,e._status)){_failed=true;warning("HD courtyard prop: %s",e._status.c_str());return finish();}
  if(_action.script.phase1438!=3||_clock<198)return true;
  if(!e._progress.campaign.get(1,44)){
   if(!movie()){_failed=true;warning("HD courtyard movie: %s",e._status.c_str());return finish();}
   e._progress.campaign.set(1,44);_viewDrained=true;collision();if(!finish())return false;
   const auto*m=findMessageById(e._roomMessages,1);if(m)e.showMessage(m->text);
   debug("HD courtyard crank: actual3-cycle action and drain movie completed; source1/44 set");
  }else{_phase=2;_clock=0;e._sound->roomCue(0x14);}
 }else if(_phase==2){
  if(!e.advancePlayerScript(elapsed)||!e._nativeExecution.updateGroup754730(19,units,0,0,e._status))return false;
  if(_clock>=210){e._progress.campaign.set(1,44,false);_viewDrained=false;collision();if(!finish())return false;const auto*m=findMessageById(e._roomMessages,2);if(m)e.showMessage(m->text);}
 }
 return true;
}
void PoolNativeOwner::drawWater(Graphics::Surface&image,const RoomProjection&projection,Common::Array<float>&depth){
 if(!_loaded)return;
 // Bounded native refraction over the original water mesh/normal map.
 // The original reflection/material pass is still separate render work.
 if(!_viewDrained&&!_normal.pixels.empty()){
  int minLeft=image.w,maxRight=0,minTop=image.h,maxBottom=0;
  for(const auto&t:_water.triangles){ProjectedPoint p[3];bool valid=true;for(uint i=0;i<3;++i)valid&=projection.project(_water.vertices[t.vertex[i]],p[i]);if(!valid||fabsf(edge(p[0],p[1],p[2].x,p[2].y))<.00001f)continue;
   minLeft=MIN(minLeft,MAX(0,int(floorf(MIN(p[0].x,MIN(p[1].x,p[2].x))))));maxRight=MAX(maxRight,MIN<int>(image.w,ceilf(MAX(p[0].x,MAX(p[1].x,p[2].x)))));
   minTop=MIN(minTop,MAX(0,int(floorf(MIN(p[0].y,MIN(p[1].y,p[2].y))))));maxBottom=MAX(maxBottom,MIN<int>(image.h,ceilf(MAX(p[0].y,MAX(p[1].y,p[2].y)))));
  }
  if(minLeft>=maxRight||minTop>=maxBottom)return;
  const int marginX=int(ceilf(3.f*image.w/800.f))+2,marginY=int(ceilf(3.f*image.h/600.f))+2;
  const int copyLeft=MAX(0,minLeft-marginX),copyRight=MIN<int>(image.w,maxRight+marginX),copyTop=MAX(0,minTop-marginY),copyBottom=MIN<int>(image.h,maxBottom+marginY);
  Graphics::Surface base;base.create(copyRight-copyLeft,copyBottom-copyTop,image.format);
  for(int row=0;row<base.h;++row)memcpy(base.getBasePtr(0,row),image.getBasePtr(copyLeft,copyTop+row),uint(base.w)*4);
  for(const auto&t:_water.triangles){ProjectedPoint p[3];bool valid=true;for(uint i=0;i<3;++i)valid&=projection.project(_water.vertices[t.vertex[i]],p[i]);if(!valid)continue;
   const float area=edge(p[0],p[1],p[2].x,p[2].y);if(fabsf(area)<.00001f)continue;
   const int left=MAX(0,int(floorf(MIN(p[0].x,MIN(p[1].x,p[2].x))))),right=MIN<int>(image.w,ceilf(MAX(p[0].x,MAX(p[1].x,p[2].x))));
   const int top=MAX(0,int(floorf(MIN(p[0].y,MIN(p[1].y,p[2].y))))),bottom=MIN<int>(image.h,ceilf(MAX(p[0].y,MAX(p[1].y,p[2].y))));
   for(int y=top;y<bottom;++y)for(int x=left;x<right;++x){const float a=edge(p[1],p[2],x+.5f,y+.5f)/area,b=edge(p[2],p[0],x+.5f,y+.5f)/area,c=1-a-b;if(a<0||b<0||c<0)continue;
    const float q=a/p[0].z+b/p[1].z+c/p[2].z;if(!(q>0)||projection.depth(1/q)>depth[y*image.w+x]+.0001f)continue;
    const auto uv=[&](uint i,bool v){const auto &u=_water.uv[t.vertex[i]];return v?u.v:u.u;};
    const float u=(a*uv(0,false)/p[0].z+b*uv(1,false)/p[1].z+c*uv(2,false)/p[2].z)/q+_waterClock*.0007f;
    const float v=(a*uv(0,true)/p[0].z+b*uv(1,true)/p[1].z+c*uv(2,true)/p[2].z)/q+_waterClock*.0003f;
    const uint32 normal=sampleSceneTexture(_normal,u,v,true);const float nx=float((normal>>24)&255)/127.5f-1,ny=float((normal>>8)&255)/127.5f-1;
    const int sx=CLIP<int>(x+nx*3.f*image.w/800,0,image.w-1),sy=CLIP<int>(y+ny*3.f*image.h/600,0,image.h-1);
    byte r,g,bb;base.format.colorToRGB(READ_UINT32(base.getBasePtr(sx-copyLeft,sy-copyTop)),r,g,bb);const int shine=int((nx+ny+2)*2);
    WRITE_UINT32(image.getBasePtr(x,y),image.format.RGBToColor(MIN(255,int(r)+shine),MIN(255,int(g)+shine),MIN(255,int(bb)+shine)));depth[y*image.w+x]=projection.depth(1/q);
   }
  }base.free();
 }
}
void PoolNativeOwner::draw(Graphics::Surface&image,const RoomProjection&projection,Common::Array<float>&depth,const ActorFlash&flash){
 if(!_loaded)return;drawWater(image,projection,depth);
 if(_platformLoaded)drawPlayer(image,_platformModel.mesh,projection,_platformPosition,3.1415927410125732f,depth,&_platformModel.materials,&_platformModel.textures,nullptr,&flash);
 for(uint i=0;i<_equipment.size();++i){const auto&p=_equipment.prop(i);if(p.visible())drawPlayer(image,p.asset().mesh,projection,Math::Vector3d(),0,depth,&p.asset().materials,&p.asset().textures,&p.pose,&flash,&p.normals);}
}
bool ProbeEngine::poolBusy()const{return _poolNative&&_poolNative->busy();}
bool ProbeEngine::usePoolCrank(uint item){return _poolNative&&_poolNative->use(item);}
bool ProbeEngine::interactPool(){return _poolNative&&_poolNative->interact();}
bool ProbeEngine::updatePool(uint32 elapsed){auto owner=_poolNative;return owner&&owner->update(elapsed);}
uint ProbeEngine::poolSourceCut(uint cut)const{return _stage==3&&(_room==1||_room==2)&&_poolNative?_poolNative->sourceCut(cut):cut;}
void ProbeEngine::drawPool(Graphics::Surface&s,const RoomProjection&p,Common::Array<float>&d,const ActorFlash&f){if(_poolNative)_poolNative->draw(s,p,d,f);}
} }
