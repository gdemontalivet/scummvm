/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyLibraryInspections(){
 const auto fail=[&](const char *message){warning("HD library inspection: %s; %s",message,_status.c_str());_status=message;return false;};
 const auto format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,kSceneHeight,&format);_wide=false;_roomMode=true;_paused=_focusPaused=_gameMenuOpen=false;_automaticCamera=false;
 uint32 input=_system->getMillis();
 const auto tap=[&](Common::KeyCode key){Common::Event e;e.type=Common::EVENT_KEYDOWN;e.kbd.keycode=key;handleInputEvent(e,input);e.type=Common::EVENT_KEYUP;handleInputEvent(e,input);};
 const auto finish=[&](bool cancel){for(uint i=0;i<80 && !_dialogPages.empty();++i)tap(cancel ? Common::KEYCODE_ESCAPE:Common::KEYCODE_RETURN);return _dialogPages.empty();};
 const auto capture=[&](const Common::String &name){
  if(!ConfMan.hasKey("hd_transition_capture"))return true;
  // The first frame correctly has zero revealed letters. Use the actual
  // dialog input to reveal this page before checking/capturing its glyphs.
  if(dialogRevealing())tap(Common::KEYCODE_RETURN);
  draw();Graphics::Surface image;image.copyFrom(*_system->lockScreen());_system->unlockScreen();
  Common::Array<Common::String> hidden;_dialogPages.swap(hidden);draw();auto *without=_system->lockScreen();uint glyphs=0;
  for(int y=image.h-600;y<image.h-168;++y)for(int x=84;x<1836;++x){byte r,g,b,br,bg,bb;image.format.colorToRGB(image.getPixel(x,y),r,g,b);without->format.colorToRGB(without->getPixel(x,y),br,bg,bb);glyphs+=r>170 && g>180 && b>180 && r>uint(br)+40 && g>uint(bg)+40 && b>uint(bb)+40;}
  _system->unlockScreen();_dialogPages.swap(hidden);
  Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
  const bool ok=glyphs>40 && out && Image::writePNG(*out,image);image.free();debug("HD library inspection actual glyphs: %s pixels%u",name.c_str(),glyphs);return ok;
 };
 // Isolate the actual installed display book through the actual pane pass.
 // Changing only draw bit2 keeps the authored transform, pose and depth; the
 // opaque-material comparison reproduces the previous missing alpha binding.
 const auto displayBookPixels=[&](bool blend){
  auto &l=_yawnScene->library;
  Common::Array<Common::String> hidden;_dialogPages.swap(hidden);
  bool previous[2];for(uint m=0;m<2;++m){previous[m]=l.models[m].materials[0].sourceAlphaBlend;l.models[m].materials[0].sourceAlphaBlend=blend;}
  draw();Graphics::Surface book;book.copyFrom(*_system->lockScreen());_system->unlockScreen();
  Common::Array<uint32> flags;for(auto &prop:l.props){flags.push_back(prop->queryFlags);if(prop->model==2 && prop->collected==~0U)prop->queryFlags&=~2U;}
  draw();auto *without=_system->lockScreen();uint pixels=0;
  for(int y=0;y<1344;++y)for(int x=0;x<book.w;++x){byte r,g,b,br,bg,bb;book.format.colorToRGB(book.getPixel(x,y),r,g,b);without->format.colorToRGB(without->getPixel(x,y),br,bg,bb);pixels+=ABS(int(r)-br)+ABS(int(g)-bg)+ABS(int(b)-bb)>18;}
  _system->unlockScreen();book.free();
  for(uint i=0;i<l.props.size();++i)l.props[i]->queryFlags=flags[i];
  for(uint m=0;m<2;++m)l.models[m].materials[0].sourceAlphaBlend=previous[m];
  _dialogPages.swap(hidden);return pixels;
 };
 // Independent reachable interaction stances on actual MAIN support. This
 // fixture does not claim a continuous route between every furniture face.
 const auto stance=[&](uint area){
  if(area>=_events.size() || !_events[area].enabled)return false;const auto &event=_events[area];
  Common::Array<Math::Vector2d> points;Math::Vector2d center;
  for(auto p:event.polygon)center+=p*(1.f/event.polygon.size());points.push_back(center);
  for(uint i=0;i<event.polygon.size();++i)for(uint fraction=0;fraction<4;++fraction)points.push_back(event.polygon[i]+(event.polygon[(i+1)%event.polygon.size()]-event.polygon[i])*(fraction*.25f));
  for(float reference:{float(event.floor)*50,0.f,400.f})for(auto p:points)for(uint radius:{0U,20U,35U})for(uint direction=0;direction<16;++direction){
   const float angle=direction*float(M_PI/8);Math::Vector3d feet(p.getX()+sinf(angle)*radius,reference,p.getY()+cosf(angle)*radius);float ground;
   if(!floorHeight(_collisionMesh,feet.x(),feet.z(),reference,10,10,ground))continue;feet.y()=ground;
   auto supported=feet;moveInRoom(_collisionMesh,supported,Math::Vector3d());if((supported-feet).length()>1)continue;
   _playerPosition=feet;
   for(uint h=0;h<16;++h){_playerYaw=h*float(M_PI/8);if(currentInteraction()==int(area) && updatePose())return true;}
  }
  debug("HD library inspection unreachable AEV%u type%u floor%d height%u",area,event.type,event.floor,event.height);return false;
 };
 uint inspections=0,modals=0;bool seen[5]={};
 for(uint character=0;character<2;++character)for(uint difficulty=0;difficulty<4;++difficulty){
  if(character)_progress.startJill(difficulty);else _progress.startChris(difficulty);
  const Math::Vector3d entry(537.28595f,400,359.52682f);
  if(!loadRoom(2,0x16,&entry,0,0) || !_yawnScene || _yawnScene->active || _progress.campaign.get(1,179))return fail("Fresh original library fixture fabricated an encounter");
  if(_events.size()!=13)return fail("Original library AEV count differs");
  const auto campaign=_progress.campaign;const auto random=_campaignRandom;
  for(uint area=6;area<=10;++area){
   if(!_events[area].enabled)continue;
   if(_events[area].type!=10 || !findMessageById(_roomMessages,_events[area].number) || !stance(area))return fail("Original ordinary inspection has no reachable ID-bound text");
   auto &n=*_yawnScene;auto &l=n.library;const uint completed=l.manualModalCompletions;
   // Source outer area/input gates must consume the attempted interaction;
   // falling through to the generic message branch would bypass them.
   const uint old2c=n.global2c,old30=n.global30,old34=n.global34,oldBusy=n.player.busy13D8;
   for(uint gate=0;gate<6;++gate){
    if(gate<3)n.global2c|=1U<<(gate==0 ? 4:gate==1 ? 12:25);
    else if(gate==3)n.global30|=0x40;else if(gate==4)n.global34|=0x40;else n.player.busy13D8=1;
    tap(Common::KEYCODE_RETURN);
    if(!_dialogPages.empty() || l.room68c || l.roomModalNotification)return fail("Manual gate fell through into an ordinary message");
    n.global2c=old2c;n.global30=old30;n.global34=old34;n.player.busy13D8=oldBusy;
   }
   tap(Common::KEYCODE_RETURN);
   if(_dialogPages.empty() || l.room68c!=10 || !l.roomModalNotification || (n.global2c&32) || !yawnBusy())return fail("Real Enter did not acquire source68C10 and modal notification4");
   const uint frame=n.frameCount;const auto pages=_dialogPages;
   _focusPaused=true;updateYawn(100);_focusPaused=false;_gameMenuOpen=true;updateYawn(100);_gameMenuOpen=false;
   updateYawn(100);
   if(n.frameCount!=frame || _dialogPages!=pages || l.room68c!=10 || l.manualModalCompletions!=completed)return fail("Dialog/pause advanced the owner before actual completion");
   if(saveProgress("library-inspection-busy"))return fail("Transient modal inspection allowed a disk checkpoint");
   if(character==0 && difficulty==0 && !capture(Common::String::format("library-inspection-%u.png",area)))return false;
   if(!finish(area&1) || !l.roomModalNotification || l.room68c!=10)return fail("Input acknowledgement bypassed the source room-update completion");
   if(!updateYawn(100) || n.failed || l.room68c || l.roomModalNotification || !(n.global2c&32) || l.manualModalCompletions!=completed+1 || yawnBusy())return fail("Actual completed dialog did not release68C10 exactly once");
   if(memcmp(campaign.words,_progress.campaign.words,sizeof(campaign.words)) || memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Reading ordinary text changed campaign/RNG state");
   seen[area-6]=true;++inspections;
  }
  // Callback2 is operation0, not a negative ordinary message dispatch. It
  // owns camera15, message0, its original task wait and delayed AEV5 re-enable.
  if(!stance(5))return fail("Original glass-case operation0 has no supported stance");
  auto &n=*_yawnScene;auto &l=n.library;const uint camera=_cameraIndex,completed=l.manualModalCompletions;
  tap(Common::KEYCODE_RETURN);
  if(!l.taskActive[6] || _events[5].enabled || l.room68c || (n.global2c&32))return fail("Callback106 did not consume only its own operation0 area");
  for(uint tick=0;tick<20 && _dialogPages.empty();++tick)if(!updateYawn(100))return fail("Glass-case task refused its real camera/modal owner");
  if(_cameraIndex!=15 || _dialogPages.empty() || l.tasks[6].phase!=2 || l.room68c || !yawnBusy() || l.room668!=12)return fail("Callback106 did not show original message0 through camera15");
  if(character==0 && difficulty==0){
   if(!l.models[0].materials[0].sourceAlphaBlend || !l.models[1].materials[0].sourceAlphaBlend ||
      l.models[0].materials[0].sourceAlphaDepth!=kSourceAlphaDepthNoWrite || l.models[1].materials[0].sourceAlphaDepth!=kSourceAlphaDepthWrite)return fail("Original library pane blend/depth policies were not bound");
   const uint visible=displayBookPixels(true),opaque=displayBookPixels(false);
   debug("HD library inspection display book: actual alpha %u pixels, opaque comparison %u",visible,opaque);
   if(visible<=opaque+40)return fail("Original display book remains occluded by its glass pane");
  }
  if(character==0 && difficulty==0 && !capture("library-glass-case.png"))return false;
  const uint frame=n.frameCount;_focusPaused=true;updateYawn(100);_focusPaused=false;if(frame!=n.frameCount)return fail("Focused dialog advanced camera task");
  if(!finish(character&1))return fail("Glass-case message cannot be acknowledged with real input");
  for(uint tick=0;tick<20 && l.taskActive[6];++tick)if(!updateYawn(100))return fail("Glass-case camera return refused");
  if(l.taskActive[6] || !_events[5].enabled || _cameraIndex!=camera || l.room68c || l.room668 || yawnBusy() || !l.hud || !l.presentation || l.manualModalCompletions!=completed)return fail("Callback106 did not restore camera/control/AEV without a false68C10 handoff");
  if(memcmp(campaign.words,_progress.campaign.words,sizeof(campaign.words)) || memcmp(random.words,_campaignRandom.words,sizeof(random.words)))return fail("Glass-case inspection granted progress or consumed campaign RNG");
  ++modals;
  debug("HD library inspection character%u difficulty%u: PASS original AEV6..10 numeric messages,68C10 dialog/ack/pause/release and callback106 camera15/message0/return/AEV5",character,difficulty);
 }
 for(bool visible:seen)if(!visible)return fail("A source ordinary inspection was not exercised");
 debug("HD library inspection: PASS %u original ordinary messages, %u actual callback106 modal cycles, C/J all4 difficulties, native input/MAIN-supported stances/pause/save refusal/campaign+RNG conservation",inspections,modals);return true;
}
} }
