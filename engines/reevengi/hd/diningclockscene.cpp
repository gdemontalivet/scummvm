/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/debug.h"
#include "common/system.h"
#include "graphics/font.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::clockPrompt(uint phase,uint id) {
	const GameMessage *message=findMessageById(_roomMessages,id);Common::Array<Common::String> pages;
	if(!message || !diningClockPages(id,message->text,pages)){_status="Unsupported original clock message program";return false;}
	_diningClock.phase=phase;_diningClock.pages=pages;_diningClock.page=0;_diningClock.selection=0;return true;
}
bool ProbeEngine::interactDiningClock() {
	if(_customRoom || _stage!=1 || _room!=5 || !_diningClock.loaded || _progress.campaign.get(1,77) || _events.empty() || !canReachEvent(_events[0],_playerPosition,_playerYaw))return false;
	if(!_progress.campaign.get(1,64)){const GameMessage *clue=findMessageById(_roomMessages,2);if(clue)showMessage(clue->text);return true;}
	for(uint cue:{23U,24U,25U})if(!_sound->prepareRoomCue(cue,_status)){_notice=_status;_noticeUntil=_system->getMillis()+4000;return true;}
	const uint old=_cameraIndex;if(!loadBackground(1) || !loadBackground(9) || !clockPrompt(2,9)){loadBackground(old);return true;}
	_diningClock.returnCut=old;_diningClock.moved=false;memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;return true;
}
bool ProbeEngine::beginDiningGold(uint slot) {
	if(_customRoom || _stage!=1 || _room!=5 || !_diningClock.loaded || diningClockBusy() || _paused || _focusPaused || _events.size()<=3 || !canReachEvent(_events[3],_playerPosition,_playerYaw))return false;
	ProgressState next=_progress;if(!placeDiningGold(next,slot)){_status="The Gold Emblem cannot be placed here";return false;}
	for(uint cue:{63U,21U})if(!_sound->prepareRoomCue(cue,_status))return false;
	const uint old=_cameraIndex;if(!loadBackground(1) || !loadBackground(7)){loadBackground(old);return false;}
	_notice.clear();_noticeUntil=0;_progress=next;if(_events.size()>9)_events[9].enabled=false;_diningClock.returnCut=old;_diningClock.phase=1;_diningClock.timer=0;_diningClock.faceFrame=0;_diningClock.goldVisible=false;
	memset(_keys,0,sizeof(_keys));_knifeInput=KnifeInput();_handgunReload=false;_running=false;
	debug("HD dining clock: Gold Emblem consumed once; source cut7/25+30, cut1/90+75 placement sequence started");return true;
}
void ProbeEngine::finishDiningClock() {
	_diningClock.pages.clear();loadBackground(1);
	if(diningClockSolved(_diningClock.hands)){
		_diningClock.phase=8;_diningClock.timer=0;_diningClock.chimes=0;
		_playerPosition=Math::Vector3d(347,0,-258.5f);_playerYaw=-2.2340214252471924f;_motionIndex=0;_motionFrame=0;updatePose();
		debug("HD dining clock: original angular solution accepted; six chimes precede the clock slide");
	}else if(_diningClock.moved){if(!clockPrompt(7,10))_diningClock.phase=0;}
	else _diningClock.phase=0;
}
void ProbeEngine::diningClockKey(Common::KeyCode key) {
	DiningClockScene &clock=_diningClock;if(!clock.busy() || clock.phase==1 || clock.phase==5 || clock.phase>=8)return;
	if(key==Common::KEYCODE_ESCAPE || key==Common::KEYCODE_n){
		if(clock.phase==7){clock.phase=0;clock.pages.clear();return;}
		if(clock.phase==4)clock.moved=true;finishDiningClock();return;
	}
	if(clock.page+1<clock.pages.size()){
		if(key==Common::KEYCODE_RETURN || key==Common::KEYCODE_SPACE)++clock.page;return;
	}
	if(clock.phase==7){if(key==Common::KEYCODE_RETURN || key==Common::KEYCODE_SPACE){clock.phase=0;clock.pages.clear();}return;}
	const uint choices=clock.phase==3 || clock.phase==4 ? 3 : 2;
	if(key==Common::KEYCODE_UP || key==Common::KEYCODE_LEFT){clock.selection=(clock.selection+choices-1)%choices;return;}
	if(key==Common::KEYCODE_DOWN || key==Common::KEYCODE_RIGHT){clock.selection=(clock.selection+1)%choices;return;}
	if(key!=Common::KEYCODE_RETURN && key!=Common::KEYCODE_y)return;
	if(clock.phase==2 || clock.phase==6){if(clock.selection==1)finishDiningClock();else clockPrompt(3,13);return;}
	if(clock.phase==3){if(clock.selection==2)finishDiningClock();else{clock.hand=clock.selection;clockPrompt(4,11);}return;}
	if(clock.phase==4){if(clock.selection==2){clock.moved=true;finishDiningClock();return;}
		if(beginClockTurn(clock.hands,clock.hand,clock.selection==0 ? 1 : -1)){clock.phase=5;clock.pages.clear();_sound->roomCue(23);}}
}
bool ProbeEngine::updateDiningClock(uint32 elapsed) {
	if(_customRoom || _stage!=1 || _room!=5 || !_diningClock.loaded || !elapsed || _paused || _focusPaused || _gameMenuOpen || _inventoryOpen || _boxOpen || _examineOpen || _filesOpen || !_dialogPages.empty() || _saveMenuMode!=kSaveMenuNone)return false;
	DiningClockScene &clock=_diningClock;const float units=MIN<uint32>(elapsed,100)*.03f;
	clock.bodyFrame=playbackFrame(clock.motions[0][0],clock.bodyFrame+units);
	if(!posePlayerWithNormals(clock.objects[0].mesh,clock.objects[0].bones,&clock.motions[0][0],clock.bodyFrame,clock.poses[0],clock.normals[0],_status))return false;
	if(clock.phase==1){const float previous=clock.timer;clock.timer+=units;
		if(previous<25 && clock.timer>=25){clock.goldVisible=true;_sound->roomCue(63);}
		if(previous<55 && clock.timer>=55)loadBackground(1);
		if(previous<145 && clock.timer>=145)_sound->roomCue(21);
		if(clock.timer>=145){clock.faceFrame=MIN(clock.timer-145,float(clock.motions[1][0].frames-1));posePlayerWithNormals(clock.objects[1].mesh,clock.objects[1].bones,&clock.motions[1][0],clock.faceFrame,clock.poses[1],clock.normals[1],_status);}
		if(clock.timer>=220){clock.phase=0;loadBackground(clock.returnCut);}
	}else if(clock.phase==5){bool finished=false;if(advanceClockTurn(clock.hands,units,finished) && finished){clock.moved=true;clockPrompt(6,12);}}
	else if(clock.phase==8){clock.timer+=units;
		if(clock.chimes<6 && clock.timer>=(clock.chimes+1)*30){_sound->roomCue(24);++clock.chimes;}
		if(clock.timer>=240){clock.phase=9;clock.timer=0;_sound->roomCue(25);}
	}else if(clock.phase==9){clock.timer+=units;clock.clockX=diningClockSlide(clock.timer);
		if(clock.timer>=75){clock.clockX=diningClockSlide(75);_progress.campaign.set(1,77);clock.phase=0;debug("HD dining clock: source clock slide finished; Shield Key collection enabled, bank1/77 set");}}
	return true;
}
void ProbeEngine::drawDiningClock(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash) {
	if(_customRoom || _stage!=1 || _room!=5 || !_diningClock.loaded)return;
	const DiningClockScene &clock=_diningClock;const bool gears=clock.phase>=2 && clock.phase<=6;
	static const Math::Vector3d positions[]={Math::Vector3d(242.947998f,189.669998f,-331.470001f),Math::Vector3d(258.640991f,182.643997f,-331.407013f),Math::Vector3d(267.053009f,189.262009f,-331.407013f),Math::Vector3d(251.985016f,220.053009f,-352.498993f),Math::Vector3d(251.985016f,220.053009f,-352.75f)};
	const bool cacheEnabled=_staticRaster.enabled;_staticRaster.enabled=cacheEnabled && !clock.busy();
	for(uint pass=0;pass<7;++pass){const uint i=pass<2 ? 1-pass : pass;if(gears ? i<2 : i>=2)continue;const SceneActorModel &object=clock.objects[i];Common::Array<Math::Vector3d> pose=clock.poses[i],normals=clock.normals[i];
		if(i>=2){const float angle=clock.hands.angles[i-2],cs=cosf(angle),sn=sinf(angle);for(auto *values:{&pose,&normals})for(auto &v:*values)v=Math::Vector3d(v.x()*cs-v.y()*sn,v.x()*sn+v.y()*cs,v.z());}
		// Body motion includes the live pendulum even when the puzzle is idle.
		if(i==0)drawPlayer(screen,object.mesh,projection,i<2 ? Math::Vector3d(clock.clockX,0,-354) : positions[i-2],0,depth,&object.materials,&object.textures,&pose,&flash,&normals);
		else _staticRaster.draw(screen,object.mesh,projection,i<2 ? Math::Vector3d(clock.clockX,0,-354) : positions[i-2],0,depth,&object.materials,&object.textures,&pose,&flash,&normals);
	}
	if(clock.goldVisible)for(const auto &model:_pickupModels)if(model.item==70)_staticRaster.draw(screen,model.mesh,projection,Math::Vector3d(-940,180,2),float(M_PI/2),depth,&model.materials,&model.textures,nullptr,&flash);
	if(clock.phase==8 || clock.phase==9)for(const auto &pickup:_pickups)if(pickup.item==47 && !_progress.campaign.get(3,131))for(const auto &model:_pickupModels)if(model.item==47)_staticRaster.draw(screen,model.mesh,projection,pickup.position,0,depth,&model.materials,&model.textures,nullptr,&flash);
	_staticRaster.enabled=cacheEnabled;
}
void ProbeEngine::drawDiningClockPrompt(Graphics::Surface &screen) {
	const DiningClockScene &clock=_diningClock;if(!clock.busy() || clock.pages.empty())return;
	const float uiScale = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
	const int wrapW = sc(690);
	const uint32 text=screen.format.RGBToColor(224,221,202),selected=screen.format.RGBToColor(245,230,170);
	screen.fillRect(Common::Rect(sc(35),screen.h-sc(245),screen.w-sc(35),screen.h-sc(25)),screen.format.RGBToColor(0,0,0));
	Common::Array<Common::U32String> lines;_dialogFont.wordWrapText(Common::U32String(clock.pages[clock.page]),wrapW,lines);
	for(uint i=0;i<MIN<uint>(5,lines.size());++i)_dialogFont.drawString(&screen,lines[i],sc(55),screen.h-sc(235)+int(i)*sc(22),wrapW,text);
	if(clock.page+1<clock.pages.size() || clock.phase==7){_dialogFont.drawString(&screen,_gamepad.used() ? "A: continue   B: leave" : "Enter: continue   Esc: leave",sc(55),screen.h-sc(53),wrapW,selected);return;}
	// Native selection presentation using original GFD glyphs. Slot order is
	// the recovered branch order; exact original choice-panel layout is pending.
	const char *gear[]={"First gear","Second gear","Leave"},*direction[]={"Clockwise","Counterclockwise","Leave"},*yes[]={"Yes","No"};
	const char *const *labels=clock.phase==3 ? gear : clock.phase==4 ? direction : yes;const uint count=clock.phase==3 || clock.phase==4 ? 3 : 2;
	for(uint i=0;i<count;++i)_dialogFont.drawString(&screen,Common::String(i==clock.selection ? "> " : "  ")+labels[i],sc(55),screen.h-sc(119)+int(i)*sc(27),wrapW,i==clock.selection ? selected : text);
	_dialogFont.drawString(&screen,_gamepad.used() ? "D-pad: choose   A: select   B: leave" : "Arrows: choose   Enter: select   Esc: leave",sc(55),screen.h-sc(44),wrapW,selected);
}
} }
