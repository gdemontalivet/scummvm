/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/debug.h"
#include "common/endian.h"
#include "common/savefile.h"
#include "common/system.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
static bool crestButtonItem(uint item){return item==56 || item==58 || item==59;}
bool ProbeEngine::loadExamineModel(uint item) {
	if (_examineModel.item==item) return true;
	if (!item || item>Inventory::kMaxItem) return false;
	Common::File file; ArcIndex archive;
	const Common::String path=Common::String::format("nativePC/arc/itemv/i%03uv.arc",item);
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join(path))) || !archive.load(file,_status)) return false;
	PickupModel model; model.item=item;Common::Array<uint> groups;if(item==103)for(uint i=0;i<=4;++i)groups.push_back(i);
	const Common::String name=Common::String::format("model\\item\\i%03u\\i%03uv",item,item);
	for (uint i=0;i<archive.entries().size();++i) if (archive.entries()[i].path==name && archive.entries()[i].type==0x58a15856) {
		Common::Array<byte> data;
		if (!archive.readEntry(file,i,data,_status) || !decodePlayerMesh(data,model.mesh,_status,groups.empty() ? nullptr:&groups) ||
	    ((crestButtonItem(item) || item==22 || item==23 || item==24 || item==91 || item==92 || item==103) && !decodeSkeleton(data,model.bones,_status))) return false;
		break;
	}
	if (model.mesh.vertices.empty()) { _status="Examination model is absent: "+name; return false; }
	if (!loadModelMaterials(file,archive,name,model.mesh.materialNames,model.materials,model.textures,_status)) return false;
	if (crestButtonItem(item) || item==22 || item==23 || item==24 || item==91 || item==92 || item==103) {
		for (uint i=0;i<archive.entries().size();++i) if (archive.entries()[i].path==Common::String::format("motion\\item\\i%03uv",item) && archive.entries()[i].type==0x76820d81) {
			Common::Array<byte> data;
			if (!archive.readEntry(file,i,data,_status) || !decodeMotions(data,model.motions,_status)) return false;
		}
		const uint bones=crestButtonItem(item) || item==103 ? 3:item==22 ? 11:item==23 ? 6:(item==91 || item==92) ? 9:4, frames=item==59 ? 30:item==22 ? 54:item==24 ? 101:(item==91 || item==92) ? 41:31;
		if (model.bones.size()!=bones || model.motions.size()!=1 || model.motions[0].frames!=frames) { _status="Original item examination motion is absent"; return false; }
	}
	_examineModel=model; return true;
}

void ProbeEngine::openItemExamination() {
	if (!_inventoryOpen || _inventorySelection>=_progress.inventory.capacity) return;
	const uint item=_progress.inventory.slots[_inventorySelection].item;
	if (!item) { _inventoryNotice="This slot is empty."; return; }
	if (!loadExamineModel(item)) { _inventoryNotice="Cannot load the original examination model."; return; }
	_examineOpen=true; _examineSlot=_inventorySelection; _examineItem=item; _examinePitch=_examineYaw=0;
	_pendingExamineItem=0; _combineSource=-1; _examineDescriptionPage=0; _examineNotice.clear();
}

void ProbeEngine::examinationKey(Common::KeyCode key) {
	if (!_examineOpen || !_inventoryOpen) return;
	if (_bookRead==2 || _itemTransform) return;
	if (key==Common::KEYCODE_ESCAPE || key==Common::KEYCODE_x || key==Common::KEYCODE_i) { _examineOpen=false; return; }
	if (key==Common::KEYCODE_PAGEUP || key==Common::KEYCODE_PAGEDOWN) {
		const GameMessage *description=itemMessage(_examineItem,1); Common::Array<Common::String> pages;
		if (description && messagePages(description->text,pages)) {
			_examineDescriptionPage=MIN<uint>(_examineDescriptionPage,pages.size()-1);
			if (key==Common::KEYCODE_PAGEUP && _examineDescriptionPage) --_examineDescriptionPage;
			if (key==Common::KEYCODE_PAGEDOWN && _examineDescriptionPage+1<pages.size()) ++_examineDescriptionPage;
		}
		return;
	}
	const float step=float(M_PI/6);
	if (key==Common::KEYCODE_LEFT) _examineYaw-=step;
	else if (key==Common::KEYCODE_RIGHT) _examineYaw+=step;
	else if (key==Common::KEYCODE_UP) _examinePitch-=step;
	else if (key==Common::KEYCODE_DOWN) _examinePitch+=step;
	else if (key==Common::KEYCODE_r) _examinePitch=_examineYaw=0;
	else if (key==Common::KEYCODE_RETURN) {
  if(inspectJewelryBox())return;
		const ItemDefinition *definition=_itemRules.get(_examineItem);
		if(crestButtonItem(_examineItem) && _progress.campaign.get(6,_examineItem)){const auto *m=findMessageById(_itemMessages,definition ? definition->examineMessage:0);if(m)_examineNotice=m->text;return;}
		if (!definition || !_itemRules.canExamine(_examineItem,_examinePitch,_examineYaw)) { _examineNotice="Turn the item to inspect another side."; return; }
		if((_examineItem==91 || _examineItem==92) && definition->examineType==2){
			//550550 starts the original opening motion before publishing the
			// medal notice. These books have a concrete9-bone,41-frame model.
			const auto *message=findMessageById(_itemMessages,definition->examineMessage);Common::Array<Common::String> pages;
			if(!message || !messagePages(message->text,pages) || _examineModel.bones.size()!=9 || _examineModel.motions.size()!=1 || _examineModel.motions[0].frames!=41){_examineNotice="The original book opening could not be prepared.";return;}
			_pendingExamineItem=_examineItem;completeExamination(true);return;
		}
		if (definition->examineType==1) {
			if (_itemRules.examine(_progress,_examineSlot,_examineItem,_examinePitch,_examineYaw)) _examineNotice="Examined.";
		} else if (crestButtonItem(_examineItem) || ((definition->examineType==2 || definition->examineType==10 || (_examineItem==24 && definition->examineType==4)) && definition->examineResult) || (_examineItem==22 && definition->examineType==8)) {
			const GameMessage *message=findMessageById(_itemMessages,crestButtonItem(_examineItem) ? 199:_examineItem==22 ? 116 : definition->examineMessage);
			if (message && showMessage(message->text)) { _pendingExamineItem=_examineItem; _inventoryOpen=false; }
		} else if (_examineItem==99 && definition->examineType==10) {
			_pendingExamineItem=99; completeExamination(true); return;
		} else if (_examineItem==124 && definition->examineType==7) {
			_examineNotice="Aligned notches reveal four Roman numerals: IV - II - III - I";
		} else if (definition->examineType==2 && !definition->examineResult && definition->examineMessage) {
			const GameMessage *message=findMessageById(_itemMessages,definition->examineMessage);
			if (message && showMessage(message->text)) { _lastBookNotice=true; _inventoryOpen=false; }
		} else _examineNotice="No supported action on this side.";
	}
	if (_examineYaw>float(M_PI)) _examineYaw-=float(2*M_PI);
	if (_examineYaw<-float(M_PI)) _examineYaw+=float(2*M_PI);
	_examinePitch=CLIP(_examinePitch,-float(M_PI),float(M_PI));
}

void ProbeEngine::completeExamination(bool accept) {
	const uint expected=_pendingExamineItem;
	_pendingExamineItem=0; _inventoryOpen=true;
	if (!accept) { _examineNotice="Examination cancelled."; return; }
	ProgressState candidate=_progress;
	if (!_itemRules.examine(candidate,_examineSlot,expected,_examinePitch,_examineYaw)) { _examineNotice="The item could not be changed."; return; }
	const uint result=candidate.inventory.slots[_examineSlot].item;
	Common::String keyNotice;
	if (expected==22) {
		Common::String file; Common::Array<Common::String> pages;
		const GameMessage *message=findMessageById(_itemMessages,117), *name=findMessage(_itemMessages,"itemkeyhouse00");
		if (_examineModel.item!=22 || !bookFileText(file) || !message || !name) { _examineNotice="The original book text could not be loaded."; return; }
		keyNotice=message->text;
		const Common::String tag="<GM itemkeyhouse00>";
		const size_t at=keyNotice.find(tag);
		if (at==Common::String::npos) { _examineNotice="The original key message is unsupported."; return; }
		keyNotice=Common::String(keyNotice.c_str(),keyNotice.c_str()+at)+name->text+Common::String(keyNotice.c_str()+at+tag.size());
		if (!messagePages(keyNotice,pages)) { _examineNotice="The original key message is unsupported."; return; }
		_bookModel=_examineModel;
	}
	const PickupModel originalModel=_examineModel;
	if (!loadInventoryIcon(result) || !loadExamineModel(result)) { _examineNotice="The result could not be loaded. The original item is unchanged."; return; }
	if (crestButtonItem(expected) || expected==23 || expected==24 || expected==91 || expected==92) {
		// Keep the owned source item until its original motion finishes.
		// Preload the result first, so a failed asset cannot consume it.
		_itemTransformResult=_examineModel;
		_examineModel=originalModel;
		_itemTransform=expected; _itemTransformFrame=0;
		_examineNotice=crestButtonItem(expected) ? "Pressing the crest button...":expected==24 ? "Pressing the Collar button..." : expected==23 ? "Unfolding the Coin..." : "Opening the book...";
		return;
	}
	_progress=candidate; _examineItem=result; _examinePitch=_examineYaw=0; _examineDescriptionPage=0; _examineNotice="Item changed.";
	if (_sound) _sound->confirm();
	if (expected==22 && showMessage(keyNotice)) { _inventoryOpen=false; _bookRead=1; _fileReturnMode=1; }
}

bool ProbeEngine::updateItemTransform(uint32 elapsed) {
	if (!_itemTransform || !elapsed || _focusPaused || !_inventoryOpen || !_examineOpen || !_dialogPages.empty()) return false;
	if (_examineModel.item!=_itemTransform || _examineModel.motions.size()!=1) return false;
	const float end=_examineModel.motions[0].frames-1;
	_itemTransformFrame=MIN(end,_itemTransformFrame+MIN<uint32>(elapsed,100)*0.03f);
	if (_itemTransformFrame<end) return true;
	ProgressState candidate=_progress;
	if (!(_itemTransform==103 ? openJewelryBox(candidate,_examineSlot,_jewelryButtons):_itemRules.examine(candidate,_examineSlot,_itemTransform,_examinePitch,_examineYaw)) ||
	    candidate.inventory.slots[_examineSlot].item!=_itemTransformResult.item) {
		_itemTransform=0; _examineNotice="The selected item changed. Examination stopped."; return true;
	}
	const bool jewelry=_itemTransform==103,lastBook=_itemTransform==91 || _itemTransform==92;_progress=candidate; _examineModel=_itemTransformResult; _examineItem=_examineModel.item;
	_itemTransform=0; _itemTransformFrame=0; _examinePitch=_examineYaw=0; _examineDescriptionPage=0;
	_examineNotice="Item changed."; if (_sound) _sound->confirm();
 if(jewelry){_jewelryButtons=0;const auto *message=findMessageById(_itemMessages,327);if(message && showMessage(message->text)){_jewelryQuestion=-2;_inventoryOpen=false;}}
 if(lastBook){const auto *message=findMessageById(_itemMessages,288);if(message && showMessage(message->text)){_lastBookNotice=true;_inventoryOpen=false;}}
 return true;
}

bool ProbeEngine::bookFileText(Common::String &text) {
	return collectedFileText(2,text);
}

bool ProbeEngine::openBookFile() {
	if (!_progress.campaign.get(3,507)) { _status="No files have been collected yet."; return false; }
	Common::String text; if (!bookFileText(text)) return false;
	if (_bookModel.item!=22) { if (!loadExamineModel(22)) return false; _bookModel=_examineModel; }
	_examineModel=_bookModel; _examineItem=22; _examinePitch=_examineYaw=0; _examineDescriptionPage=0;
	_examineNotice="Book of Curses"; _examineOpen=true; _inventoryOpen=true;
	_bookRead=2; _bookFrame=0; _pendingExamineItem=0;
	memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _running=false; return true;
}

bool ProbeEngine::updateBookReading(uint32 elapsed) {
	if (_bookRead!=2 || _focusPaused || !_inventoryOpen || !_dialogPages.empty() || !elapsed) return false;
	_bookFrame=MIN(float(_bookModel.motions[0].frames-1),_bookFrame+MIN<uint32>(elapsed,100)*0.03f);
	if (_bookFrame>=_bookModel.motions[0].frames-1) {
		Common::String text; if (!bookFileText(text) || !showMessage(text)) return false;
		_bookRead=3; _examineOpen=false; _inventoryOpen=false;
	}
	return true;
}

void ProbeEngine::drawItemExamination(Graphics::Surface &screen) {
	if (!_examineOpen) return;
	const uint32 black=screen.format.RGBToColor(15,18,22), white=screen.format.RGBToColor(210,216,220), green=screen.format.RGBToColor(115,218,170);
	const float uiScale = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
	const Graphics::Font *bodyFont = (screen.w >= 1200 && _hudFont.loaded()) ? (const Graphics::Font *)&_hudFont : FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
	const Graphics::Font *titleFont = (screen.w >= 1200 && _dialogFont.loaded()) ? (const Graphics::Font *)&_dialogFont : bodyFont;
	const int panelH = sc(420), top = (screen.h - panelH) / 2;
	screen.fillRect(Common::Rect(sc(35), top, screen.w - sc(35), top + panelH), black);
	const int viewW = sc(340), viewH = sc(300);
	Graphics::Surface view; view.create(viewW, viewH, screen.format); view.fillRect(view.getRect(), black);
	const SceneMesh &mesh=_examineModel.mesh;
	const Math::Vector3d center=(mesh.minimum+mesh.maximum)*0.5f;
	const float radius=(mesh.maximum-mesh.minimum).length()*0.5f;
	Common::Array<Math::Vector3d> pose, animated;
	const bool pressedCrest=crestButtonItem(_examineItem) && _progress.campaign.get(6,_examineItem);
	if ((_bookRead==2 || _itemTransform || pressedCrest) && !posePlayer(mesh,_examineModel.bones,&_examineModel.motions[0],_itemTransform ? _itemTransformFrame : pressedCrest ? _examineModel.motions[0].frames-1:_bookFrame,animated,_status)) { view.free(); return; }
	for (uint i=0;i<mesh.vertices.size();++i) {
		const Math::Vector3d v=((animated.empty() ? mesh.vertices[i] : animated[i])-center)*(radius>0.001f ? 85/radius : 1);
		pose.push_back(Math::Vector3d(v.x(),v.y()*cosf(_examinePitch)-v.z()*sinf(_examinePitch),v.y()*sinf(_examinePitch)+v.z()*cosf(_examinePitch)));
	}
	RoomCamera camera={}; camera.position[2]=300; camera.fovY=45;
	Common::Array<float> depth; depth.resize(viewW * viewH); for (uint i=0;i<depth.size();++i) depth[i]=1;
	uint64 hidden=0;if(_examineItem==103)for(uint i=0;i<4;++i)if(!(_jewelryButtons&(1U<<i)))hidden|=uint64(1)<<(i+1);
	RoomProjection viewProj(camera,viewW,viewH,1,3000); viewProj.setLinearSampling(true);
	drawPlayer(view,mesh,viewProj,Math::Vector3d(),_examineYaw,depth,&_examineModel.materials,&_examineModel.textures,&pose,nullptr,nullptr,nullptr,hidden);
	screen.copyRectToSurface(view,sc(60),top+sc(50),view.getRect()); view.free();
	const GameMessage *name=itemMessage(_examineItem), *description=itemMessage(_examineItem,1);
	titleFont->drawString(&screen,name ? name->text : "EXAMINE ITEM",sc(60),top+sc(14),sc(680),green);
	Common::Array<Common::String> pages;
	if (description && messagePages(description->text,pages)) {
		const uint page=MIN<uint>(_examineDescriptionPage,pages.size()-1);
		if (pages.size()>1) bodyFont->drawString(&screen,Common::String::format("Description %u / %u",page+1,pages.size()),sc(425),top+sc(50),sc(310),green);
		Common::Array<Common::String> lines; bodyFont->wordWrapText(pages[page],sc(310),lines);
		for (uint i=0;i<MIN<uint>(14,lines.size());++i) bodyFont->drawString(&screen,lines[i],sc(425),top+sc(75)+int(i)*sc(16),sc(310),white);
	}
	bodyFont->drawString(&screen,_examineNotice,sc(60),top+sc(355),sc(680),white);
	bodyFont->drawString(&screen,_itemTransform ? "Inspecting the original item..." : _bookRead==2 ? "Opening the Book of Curses..." : _gamepad.used() ? "Stick: rotate   LB/RB: text   A: inspect   B: inventory" : "Arrows: rotate  PgUp/PgDn: text  Enter: inspect  R: reset  Esc: inventory",sc(60),top+sc(390),sc(680),green);
}

bool ProbeEngine::verifyItemExamination() {
	const ItemDefinition *arrow=_itemRules.get(21);
	if (!arrow || arrow->examineType!=2 || arrow->examineDirection!=6 || arrow->examineResult!=28 || arrow->examineMessage!=113 ||
	    _progress.inventory.count(21)!=1 || !_progress.campaign.get(3,105)) { _status="Original acquired Golden Arrow examination metadata is missing"; return false; }
	const Inventory acquired=_progress.inventory;
	for (uint i=0;i<_progress.inventory.capacity;++i) {
		if (_progress.inventory.slots[i].item==21) _inventorySelection=i;
		else if (!_progress.inventory.slots[i].item) { _progress.inventory.slots[i].item=2; _progress.inventory.slots[i].quantity=1; }
	}
	_inventoryOpen=true; openItemExamination();
	if (!_examineOpen || _examineModel.item!=21) { _status="Original examination mesh could not be opened"; return false; }
	const Math::Vector3d position=_playerPosition;
	if (updatePlayer(100) || updateCameraPan(100) || (_playerPosition-position).length()>0.001f) { _status="Item examination did not pause gameplay"; return false; }
	const auto capture=[&](const char *name) {
		Graphics::Surface screen; screen.create(kWideWidth,kWideHeight,Graphics::PixelFormat::createFormatRGBA32()); screen.fillRect(screen.getRect(),0); drawItemExamination(screen);
		uint32 hash=0; uint pixels=0;
		for (int y=156;y<876;++y) for (int x=144;x<960;++x) {
			const uint32 pixel=READ_UINT32(screen.getBasePtr(x,y)); hash=hash*33+pixel;
			if (pixel!=screen.format.RGBToColor(15,18,22)) ++pixels;
		}
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			if (!out || !Image::writePNG(*out,screen)) { screen.free(); return 0U; }
		}
		screen.free(); return pixels ? hash : 0U;
	};
	const uint32 front=capture("examine-arrow-front.png");
	examinationKey(Common::KEYCODE_RIGHT); examinationKey(Common::KEYCODE_UP);
	const uint32 turned=capture("examine-arrow-turned.png");
	if (!front || !turned || front==turned) { _status="Examination model is invisible or does not rotate"; return false; }
	examinationKey(Common::KEYCODE_RETURN);
	if (_pendingExamineItem!=21 || _dialogPages.empty()) { _status="Arrow extraction confirmation is missing"; return false; }
	closeDialog(false);
	if (_progress.inventory.count(21)!=1 || _progress.inventory.count(28) || !_inventoryOpen || !_examineOpen) { _status="Cancelled arrow extraction changed ownership"; return false; }
	examinationKey(Common::KEYCODE_RETURN);
	for (uint page=0;page<16 && !_dialogPages.empty();++page) closeDialog(true);
	if (_progress.inventory.count(21) || _progress.inventory.count(28)!=1 || _examineModel.item!=28 || !_progress.campaign.get(3,105) || !capture("examine-arrowhead.png")) {
		_status="Full-bag arrow extraction did not publish the original result"; return false;
	}
	const uint resultSlot=_examineSlot;
	_progress.inventory=acquired; _progress.inventory.slots[resultSlot]=InventorySlot();
	_progress.inventory.slots[resultSlot].item=28; _progress.inventory.slots[resultSlot].quantity=1;
	examinationKey(Common::KEYCODE_ESCAPE); _inventoryOpen=false;
	const ProgressState arrowheadState=_progress;
	// Verifier-only key exercises the same rotation/name callback. Normal
	// acquisition remains the Book of Curses handler, not a granted key.
	if (!_progress.inventory.addKey(45,3)) return false;
	for (uint i=0;i<_progress.inventory.capacity;++i) if (_progress.inventory.slots[i].item==45) _inventorySelection=i;
	_inventoryOpen=true; openItemExamination();
	if (!_examineOpen || _examineModel.item!=45) return false;
	const GameMessage *generic=itemMessage(45);
	if (!generic) return false;
	const uint genericId=generic->id;
	examinationKey(Common::KEYCODE_RETURN);
	if (_progress.campaign.get(6,45)) { _status="Key identified from the wrong side"; return false; }
	for (uint turn=0;turn<6;++turn) examinationKey(Common::KEYCODE_RIGHT);
	examinationKey(Common::KEYCODE_RETURN);
	const GameMessage *identified=itemMessage(45);
	if (!_progress.campaign.get(6,45) || !identified || identified->id==genericId ||
	    _progress.inventory.slots[_examineSlot].uses!=3 || !capture("examine-sword-key.png")) { _status="Rotated key examination did not identify the key"; return false; }
	examinationKey(Common::KEYCODE_ESCAPE); _inventoryOpen=false; _progress=arrowheadState;
	const char *prefix="openre-hd-examine-verify";
	Common::SaveFileManager &manager=*_system->getSavefileManager();
	manager.clearError(); manager.removeSavefile("openre-hd-examine-verify-a.sav"); manager.clearError(); manager.removeSavefile("openre-hd-examine-verify-b.sav");
	if (!saveProgress(prefix)) return false;
	_progress=ProgressState();
	if (!loadProgress(prefix) || _progress.inventory.count(21) || _progress.inventory.count(28)!=1 || !_progress.campaign.get(3,105)) {
		_status="Extracted arrowhead did not survive disk reload"; return false;
	}
	manager.clearError(); manager.removeSavefile("openre-hd-examine-verify-a.sav"); manager.clearError(); manager.removeSavefile("openre-hd-examine-verify-b.sav");
	debug("HD examination: PASS: original rotating item models, acquired Arrow cancellation/full-bag extraction, Arrowhead disk reload and key engraving/name/metadata");
	return true;
}
} // namespace HD
} // namespace Reevengi
