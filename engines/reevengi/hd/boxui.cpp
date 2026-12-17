/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/inventorynavigation.h"
#include "common/endian.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
#include "common/system.h"
namespace Reevengi {
namespace HD {
void ProbeEngine::drawWorldItemBox(Graphics::Surface &screen,const RoomProjection &projection,Common::Array<float> &depth,const ActorFlash &flash) {
 if(_customRoom || !_itemBoxScene.loaded)return;
 const auto &box=_itemBoxScene;
 const bool cached=_staticRaster.enabled;_staticRaster.enabled=cached && !box.opening;
 _staticRaster.draw(screen,box.model.mesh,projection,box.position,box.yaw,depth,&box.model.materials,&box.model.textures,&box.pose,&flash,&box.normals);
 _staticRaster.enabled=cached;
}
int ProbeEngine::currentItemBox() const {
	if (_customRoom) return -1;
	for (uint i = 0; i < _events.size(); ++i)
		if (_events[i].type == 8 && canReachEvent(_events[i],_playerPosition,_playerYaw)) return i;
	return -1;
}
static Common::Rect bagCell(uint index,uint capacity) {
	const int height=MIN<int>(92,286/((capacity+1)/2));
	return Common::Rect(555+(index%2)*117,90+(index/2)*height,667+(index%2)*117,90+(index/2)*height+height-3);
}
static const uint kBoxRows=6;
static uint boxTop(uint selection,uint top) {
	if(selection<top)return selection;
	if(selection>=top+kBoxRows)return selection-kBoxRows+1;
	return top;
}
static Common::Rect boxCell(uint index,uint top) {return Common::Rect(36,48+(index-top)*55,505,103+(index-top)*55);}
static Common::Rect boxIconCell(uint index,uint top) {const auto cell=boxCell(index,top);return Common::Rect(43,cell.top+4,112,cell.bottom-4);}
bool ProbeEngine::loadItemBoxIcons() {
	for(uint i=0;i<_progress.inventory.capacity;++i)if(!loadInventoryIcon(_progress.inventory.slots[i].item))return false;
	for(uint i=_boxTop;i<MIN<uint>(ItemBox::kSlots,_boxTop+kBoxRows);++i)if(!loadInventoryIcon(_progress.itemBox.slots[i].item))return false;
	return true;
}
void ProbeEngine::openItemBox() {
	if (_boxOpen || currentItemBox() < 0 || !loadItemBoxArt()) return;
	_progress.initializeStartingStorage(); // Retries later if an older save's box is full.
	compactInventoryUI();_progress.itemBox.compact();
	_boxSelection=_bagSelection=_boxTop=0;
	if(!loadItemBoxIcons()){_notice=_status;_noticeUntil=_system->getMillis()+4000;return;}
	if(!beginItemBoxOpening(_itemBoxScene,_status))return;
	_boxOpen = true; _boxPane = false; _boxNotice.clear();_boxTransferItem=_boxTransferMs=0;
	_inventoryOpen = false; _combineSource = -1; memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _handgunReload=false; _running = false;
}
bool ProbeEngine::updateItemBox(uint32 elapsed) {
	if(!_boxOpen || _focusPaused || _paused || _gameMenuOpen || !elapsed)return false;
	if(_itemBoxScene.opening){bool sound=false;const bool changed=advanceItemBoxOpening(_itemBoxScene,elapsed,sound,_status);if(sound && _sound)_sound->roomCue(0x33);return changed;}
	if(!_boxTransferItem)return false;
	_boxTransferMs=MIN<uint32>(320,_boxTransferMs+MIN<uint32>(elapsed,100));
	if(_boxTransferMs==320)_boxTransferItem=0;
	return true;
}
void ProbeEngine::itemBoxKey(Common::KeyCode key) {
	if (!_boxOpen) return;
	if(_itemBoxScene.opening){
  // A fresh confirm/cancel skips the world animation; it cannot transfer an item.
  if(key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER || key==Common::KEYCODE_ESCAPE || key==Common::KEYCODE_i){
   while(_itemBoxScene.opening)if(!updateItemBox(100))break;
  }
  return;
 }
 if (key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_i) {
  if(!closeItemBox(_itemBoxScene,_status))return;
  if(_sound)_sound->roomCue(0x34);
  _boxOpen=false;_boxTransferItem=0;return;
 }
	if(_boxTransferItem)return;
	const bool previousPane=_boxPane;const uint previousBag=_bagSelection,previousBox=_boxSelection,previousTop=_boxTop;
	if(navigateItemBox(key,_progress.inventory.capacity,ItemBox::kSlots,_boxPane,_bagSelection,_boxSelection)){
		_boxTop=boxTop(_boxSelection,_boxTop);
		if(!loadItemBoxIcons()){_boxPane=previousPane;_bagSelection=previousBag;_boxSelection=previousBox;_boxTop=previousTop;}
		_boxNotice.clear();return;
	}
	const uint selection=_boxPane ? _boxSelection : _bagSelection;
	if (key != Common::KEYCODE_RETURN && key != Common::KEYCODE_KP_ENTER) return;
	const InventorySlot source = _boxPane ? _progress.itemBox.slots[selection] : _progress.inventory.slots[selection];
	if (!source.item) { _boxNotice = "This slot is empty."; return; }
	if(!loadInventoryIcon(source.item)){_boxNotice=_status;return;}
	const ProgressState before=_progress;
	const bool toBox=!_boxPane;
	const bool moved = _boxPane ? _progress.retrieveItem(selection) : _progress.storeItem(selection);
	_boxNotice = moved ? (toBox ? "Item stored." : "Item retrieved.") : (_boxPane ? "There is no room in your inventory." : "The item box is full.");
	if(!moved)return;
	const InventorySlot *oldTarget=toBox ? before.itemBox.slots : before.inventory.slots;
	const InventorySlot *newTarget=toBox ? _progress.itemBox.slots : _progress.inventory.slots;
	const uint targetCount=toBox ? uint(ItemBox::kSlots) : _progress.inventory.capacity;
	uint target=0;
	for(uint i=0,occupied=0;i<targetCount;++i)if(newTarget[i].item){
		if(oldTarget[i].item!=newTarget[i].item || oldTarget[i].quantity!=newTarget[i].quantity)target=occupied;
		++occupied;
	}
	_boxTransferFrom=toBox ? bagCell(selection,_progress.inventory.capacity) : boxIconCell(selection,_boxTop);
	_progress.inventory.compact();_progress.itemBox.compact();
	_boxTransferTarget=target;_boxTransferToBox=toBox;
	if(toBox)_boxSelection=target;else _bagSelection=target;
	_boxTop=boxTop(_boxSelection,_boxTop);
	_boxTransferTo=toBox ? boxIconCell(target,_boxTop) : bagCell(target,_progress.inventory.capacity);
	_boxTransferItem=source.item;_boxTransferMs=0;
	if(_sound)_sound->confirm();
	loadItemBoxIcons();
}
void ProbeEngine::drawItemBox(Graphics::Surface &screen) {
	if (!_boxOpen || _itemBoxScene.opening || _inventoryAtlas.pixels.empty() || _itemBoxAtlas.pixels.empty()) return;
	// Fit the original 4:3 menu canvas uniformly directly at output resolution;
	// a wide room crop must not squash the paper, item icons or lettering vertically.
	const float scale = MIN(screen.w / 800.0f, screen.h / 600.0f);
	const int xOff = int(roundf((screen.w - 800.0f * scale) * 0.5f));
	const int yOff = int(roundf((screen.h - 600.0f * scale) * 0.5f));
	const auto sx = [&](float x) { return xOff + int(roundf(x * scale)); };
	const auto sy = [&](float y) { return yOff + int(roundf(y * scale)); };
	const auto srect = [&](const Common::Rect &r) { return Common::Rect(sx(r.left), sy(r.top), sx(r.right), sy(r.bottom)); };
	const auto rect = [&](int x,int y,int w,int h) { return Common::Rect(sx(x), sy(y), sx(x+w), sy(y+h)); };
	const uint32 ivory=screen.format.RGBToColor(208,210,182),muted=screen.format.RGBToColor(140,141,126);
	const Graphics::Font &smallFont = _hudFont.loaded() ? (const Graphics::Font &)_hudFont : (const Graphics::Font &)_dialogFont;
	const Graphics::Font &titleFont = (scale >= 1.6f && _dialogFont.loaded()) ? (const Graphics::Font &)_dialogFont : smallFont;
	const auto sprite=[&](int l,int t,int r,int b,int x,int y,int w,int h,bool dim=false){drawInventorySprite(screen,Common::Rect(l,t,r,b),rect(x,y,w,h),dim);};
	const auto overlay=[&](const Common::Rect &source,const Common::Rect &target,bool dim=false,uint32 tint=0xffffffff){drawInventorySprite(screen,source,srect(target),dim,&_itemBoxAtlas,tint);};
	const auto text=[&](const Common::String &s,int x,int y,int width,bool dim=false){smallFont.drawString(&screen,s,sx(x),sy(y),MAX(1,int(roundf(width*scale))),dim ? muted : ivory);};
	const auto frame=[&](const Common::Rect &r,bool dim=false){sprite(1792,944,1984,1072,r.left,r.top,r.width(),r.height(),dim);};
	const auto amount=[&](const InventorySlot &slot){return Common::String::format("%u",slot.item==27 ? _progress.fuelCanteenCharges : (slot.item==3 || slot.item==6) ? slot.ammunition : slot.quantity);};
	screen.fillRect(screen.getRect(),screen.format.RGBToColor(0,0,0));
	// Unmodified artwork extracted at runtime from the installed game's two
	// subscr atlases: parchment, metalwork, labels, STARS, cursor and arrows.
	sprite(1044,0,1490,832,539,64,261,536);
	sprite(144,1344,860,1386,36,48,469,27);
	sprite(144,1344,860,1816,36,75,469,303);
	sprite(0,1440,128,1990,0,42,36,340);
	sprite(0,1440,128,1990,505,42,34,340);
	sprite(352,1204,1174,1298,0,0,539,48);
	sprite(1176,1204,1632,1344,539,0,261,80);
	sprite(1636,1296,1788,1320,207,19,124,20);
	if(_progress.character==1)sprite(1708,1264,1952,1288,571,30,199,20);
	else sprite(1691,1231,1972,1260,557,28,229,24);
	sprite(0,870,1044,1008,0,378,539,65);
	sprite(0,1440,128,1990,0,440,27,160);
	sprite(0,1440,128,1990,512,440,27,160);
	for(uint row=0;row<kBoxRows;++row){const uint index=_boxTop+row;if(index>=ItemBox::kSlots)break;
		const auto cell=boxCell(index,_boxTop);const auto &slot=_progress.itemBox.slots[index];
		if(index==_boxSelection && _boxPane){
			overlay(Common::Rect(0,0,96,96),cell,false,0x64e67d64);
			overlay(Common::Rect(0,100,96,108),Common::Rect(cell.left,cell.top,cell.right,cell.top+2),false,0xb4e67d64);
			overlay(Common::Rect(0,116,96,124),Common::Rect(cell.left,cell.bottom-2,cell.right,cell.bottom),false,0xb4e67d64);
		}
		const bool arriving=_boxTransferItem && _boxTransferToBox && index==_boxTransferTarget;
		if(slot.item){if(!arriving)drawInventoryIcon(screen,slot.item,srect(boxIconCell(index,_boxTop)));
			const GameMessage *name=itemMessage(slot.item);if(name){const int nw=MAX(1,int(roundf(367*scale)));titleFont.drawString(&screen,name->text,sx(129),sy(cell.top+15),nw,screen.format.RGBToColor(0,0,0));titleFont.drawString(&screen,name->text,sx(128),sy(cell.top+14),nw,screen.format.RGBToColor(235,235,223));}
			if(slot.item==3 || slot.item==6 || slot.item==27 || slot.quantity>1)text(amount(slot),53,cell.bottom-20,57);
		}
	}
	if(_boxTop)overlay(Common::Rect(96,0,128,32),Common::Rect(478,50,496,68),!_boxPane);
	if(_boxTop+kBoxRows<ItemBox::kSlots)overlay(Common::Rect(96,32,128,64),Common::Rect(478,358,496,376),!_boxPane);
	for(uint i=0;i<_progress.inventory.capacity;++i){const auto cell=bagCell(i,_progress.inventory.capacity);const auto &slot=_progress.inventory.slots[i];
		sprite(352,1216,1174,1290,cell.left,cell.bottom,112,3);sprite(0,1440,72,1990,cell.right+1,cell.top,3,cell.height());
		if(!(_boxTransferItem && !_boxTransferToBox && i==_boxTransferTarget))drawInventoryIcon(screen,slot.item,srect(Common::Rect(cell.left+5,cell.top+5,cell.right-5,cell.bottom-5)));
		if(slot.item==3 || slot.item==6 || slot.item==27 || slot.quantity>1)text(amount(slot),cell.right-30,cell.bottom-20,30);
		if(slot.item && slot.item==_progress.equippedWeapon)text("E",cell.left+5,cell.top+5,20);
		if(i==_bagSelection)frame(Common::Rect(cell.left-2,cell.top-2,cell.right+4,cell.bottom+5),_boxPane);
	}
	const auto selectedCell=bagCell(_bagSelection,_progress.inventory.capacity);
	sprite(866,404,922,466,523,(selectedCell.top+selectedCell.bottom)/2-18,35,38,_boxPane);
	sprite(1348,1346,1526,1382,607,390,142,28);sprite(400,720,738,766,562,431,220,28);
	const auto &selected=_boxPane ? _progress.itemBox.slots[_boxSelection] : _progress.inventory.slots[_bagSelection];
	const uint preview=_boxTransferItem ? _boxTransferItem : selected.item;
	if(preview){const auto *name=itemMessage(preview);if(name)titleFont.drawString(&screen,name->text,sx(40),sy(459),MAX(1,int(roundf(465*scale))),ivory);}
	text(_boxNotice,40,505,465);
	text(_gamepad.used() ? "D-pad: select   A: transfer   B: close" : "Arrows: select   Enter: transfer   Esc: close",40,566,465,true);
	if(_boxTransferItem){const float t=_boxTransferMs/320.f,s=t*t*(3-2*t);
		const float fromX=(_boxTransferFrom.left+_boxTransferFrom.right)/2.f,fromY=(_boxTransferFrom.top+_boxTransferFrom.bottom)/2.f;
		const float toX=(_boxTransferTo.left+_boxTransferTo.right)/2.f,toY=(_boxTransferTo.top+_boxTransferTo.bottom)/2.f;
		const float cx=fromX+(toX-fromX)*s,cy=fromY+(toY-fromY)*s;
		const float w=_boxTransferFrom.width()+(float(_boxTransferTo.width())-_boxTransferFrom.width())*s,h=_boxTransferFrom.height()+(float(_boxTransferTo.height())-_boxTransferFrom.height())*s;
		drawInventoryIcon(screen,_boxTransferItem,Common::Rect(sx(cx-w*0.5f),sy(cy-h*0.5f),sx(cx+w*0.5f),sy(cy+h*0.5f)));
	}
}
} // namespace HD
} // namespace Reevengi
