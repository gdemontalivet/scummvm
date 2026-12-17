/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/texture.h"
#include "engines/reevengi/hd/opening.h"
#include "engines/reevengi/hd/inventorynavigation.h"
#include "common/config-manager.h"
#include "common/endian.h"
#include "common/fs.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
namespace Reevengi { namespace HD {

bool ProbeEngine::loadGameFonts() {
	if (_dialogFont.loaded() && _subtitleFont.loaded() && _hudFont.loaded()) return true;
	Common::File file; ArcIndex archive; Common::Array<byte> gfd, tex;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/id/e_rom/common.arc"))) || !archive.load(file,_status)) return false;
	const Common::String name="id\\e_rom\\common\\font\\jpn\\font00_ex_jpn";
	for (uint i=0;i<archive.entries().size();++i) {
		const ArcEntry &entry=archive.entries()[i];
		if (entry.path==name && entry.type==0x2d462600 && !archive.readEntry(file,i,gfd,_status)) return false;
		if (entry.path==name+"_00_ID" && entry.type==0x241f5deb && !archive.readEntry(file,i,tex,_status)) return false;
	}
	Graphics::Surface atlas;
	if (gfd.empty() || tex.empty() || !decodeTexture(tex,atlas,_status)) { _status="Original Latin dialogue font was not found"; return false; }
	const bool ok=_dialogFont.load(gfd,atlas,48,_status) && _subtitleFont.load(gfd,atlas,58,_status) && _hudFont.load(gfd,atlas,28,_status);
	atlas.free(); return ok;
}

bool ProbeEngine::loadUiAtlas(const char *archivePath,const char *resource,uint width,SceneTexture &target,uint height,Common::String *errorOut) {
	if (!target.pixels.empty()) return true;
	Common::String &status = errorOut ? *errorOut : _status;
	const uint expectedH = height ? height : width;
	Common::File file; ArcIndex archive; Common::Array<byte> data; Graphics::Surface decoded;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join(archivePath))) || !archive.load(file,status)) return false;
	for (uint i=0;i<archive.entries().size();++i) {
		const ArcEntry &entry=archive.entries()[i];
		if (entry.path!=resource || entry.type!=0x241f5deb) continue;
		if (!archive.readEntry(file,i,data,status) || data.size()<20 || data[13]!=43 || !decodeTexture(data,decoded,status)) return false;
		if (decoded.w!=int(width) || decoded.h!=int(expectedH)) { decoded.free(); status="Unexpected original inventory atlas dimensions"; return false; }
		SceneTexture atlas; atlas.width=decoded.w; atlas.height=decoded.h; atlas.pixels.resize(atlas.width*atlas.height);
		// Original root pixel 55: BC3 stores Cr/opacity/Cb/Y, with chroma
		// offset 0.482353003 (not 0.5). Shader converts display RGB to linear
		// with pow(2.2); this software surface already uses display RGB.
		for (uint y=0;y<atlas.height;++y) for (uint x=0;x<atlas.width;++x) {
			byte yy,cr,alpha,cb; decoded.format.colorToARGB(READ_UINT32(decoded.getBasePtr(x,y)),yy,cr,alpha,cb);
			const float r=cr/255.0f-0.482353003f, b=cb/255.0f-0.482353003f;
			const byte red=byte(CLIP(yy+255*1.40199995f*r,0.0f,255.0f));
			const byte green=byte(CLIP(yy-255*(0.344139992f*b+0.714139997f*r),0.0f,255.0f));
			const byte blue=byte(CLIP(yy+255*1.771999952f*b,0.0f,255.0f));
			atlas.pixels[y*atlas.width+x]=(uint32(alpha)<<24)|(uint32(red)<<16)|(uint32(green)<<8)|blue;
		}
		decoded.free(); target=atlas; return true;
	}
	status="Original inventory artwork was not found"; return false;
}

bool ProbeEngine::loadInventoryArt() {
	return loadGameFonts() && loadUiAtlas("nativePC/arc/id/e_rom/subscr/subscr_eng.arc",
		"id\\e_rom\\common\\tex\\eng\\sub\\sub_status_00_ID_HQ",2048,_inventoryAtlas);
}
bool ProbeEngine::loadItemBoxArt() {
	return loadInventoryArt() && loadUiAtlas("nativePC/arc/id/e_rom/subscr/subscr.arc",
		"id\\e_rom\\common\\tex\\common\\sub\\sub_item_00_ID_HQ",128,_itemBoxAtlas);
}

// Atlas source rectangles are in original HQ texture pixels; target is in physical screen pixels.
static uint32 sampleUiBilinear(const SceneTexture &atlas, const Common::Rect &source, float u, float v) {
	const int x0 = CLIP<int>(int(floorf(u)), source.left, source.right - 1);
	const int y0 = CLIP<int>(int(floorf(v)), source.top, source.bottom - 1);
	const int x1 = MIN<int>(x0 + 1, source.right - 1);
	const int y1 = MIN<int>(y0 + 1, source.bottom - 1);
	const uint fx = uint(CLIP<int>(int((u - floorf(u)) * 256.0f), 0, 256));
	const uint fy = uint(CLIP<int>(int((v - floorf(v)) * 256.0f), 0, 256));
	const uint w00 = (256 - fx) * (256 - fy), w10 = fx * (256 - fy), w01 = (256 - fx) * fy, w11 = fx * fy;
	const uint32 p00 = atlas.pixels[y0 * atlas.width + x0], p10 = atlas.pixels[y0 * atlas.width + x1];
	const uint32 p01 = atlas.pixels[y1 * atlas.width + x0], p11 = atlas.pixels[y1 * atlas.width + x1];
	const uint a = (((p00 >> 24) & 255) * w00 + ((p10 >> 24) & 255) * w10 + ((p01 >> 24) & 255) * w01 + ((p11 >> 24) & 255) * w11 + 32768) >> 16;
	const uint r = (((p00 >> 16) & 255) * w00 + ((p10 >> 16) & 255) * w10 + ((p01 >> 16) & 255) * w01 + ((p11 >> 16) & 255) * w11 + 32768) >> 16;
	const uint g = (((p00 >> 8) & 255) * w00 + ((p10 >> 8) & 255) * w10 + ((p01 >> 8) & 255) * w01 + ((p11 >> 8) & 255) * w11 + 32768) >> 16;
	const uint b = ((p00 & 255) * w00 + (p10 & 255) * w10 + (p01 & 255) * w01 + (p11 & 255) * w11 + 32768) >> 16;
	return (a << 24) | (r << 16) | (g << 8) | b;
}

void ProbeEngine::drawInventorySprite(Graphics::Surface &screen,
	const Common::Rect &source,const Common::Rect &target,bool dim,const SceneTexture *texture,uint32 tint,bool flipX) {
	const SceneTexture &atlas=texture ? *texture : _inventoryAtlas;
	if (source.isEmpty() || target.isEmpty() || source.left<0 || source.top<0 || source.right>int(atlas.width) || source.bottom>int(atlas.height)) return;
	const float du = float(source.width()) / MAX(1, int(target.width()));
	const float dv = float(source.height()) / MAX(1, int(target.height()));
	const uint tintA = (tint >> 24) & 255, tintR = (tint >> 16) & 255, tintG = (tint >> 8) & 255, tintB = tint & 255;
	const uint gain = dim ? 140 : 255;
	for (int y=MAX<int>(0,target.top);y<MIN<int>(screen.h,target.bottom);++y) {
		const float v = source.top + (y - target.top + 0.5f) * dv - 0.5f;
		uint32 *dstRow = static_cast<uint32 *>(screen.getBasePtr(0, y));
		for (int x=MAX<int>(0,target.left);x<MIN<int>(screen.w,target.right);++x) {
			const float u = flipX ? (source.right - (x - target.left + 0.5f) * du - 0.5f) : (source.left + (x - target.left + 0.5f) * du - 0.5f);
			const uint32 pixel = sampleUiBilinear(atlas, source, u, v);
			const uint a = ((pixel >> 24) * tintA) / 255;
			if (!a) continue;
			byte r, g, b;
			screen.format.colorToRGB(dstRow[x], r, g, b);
			dstRow[x] = screen.format.RGBToColor(
				(((pixel >> 16) & 255) * tintR / 255 * a * gain / 255 + r * (255 - a)) / 255,
				(((pixel >> 8) & 255) * tintG / 255 * a * gain / 255 + g * (255 - a)) / 255,
				((pixel & 255) * tintB / 255 * a * gain / 255 + b * (255 - a)) / 255);
		}
	}
}

bool ProbeEngine::updateInventoryPulse(uint32 elapsed){
	if(!_inventoryOpen || _focusPaused || _gameMenuOpen || _examineOpen || _filesOpen || _mapOpen || _boxOpen || _saveMenuMode!=kSaveMenuNone)return false;
	return advanceInventoryPulse(_inventoryPulse,_inventoryPulseData,inventoryHealthRow(_progress.health,_progress.maxHealth),elapsed);
}

void ProbeEngine::compactInventoryUI() {
	// Defer packing while an examination/confirmation owns a physical slot.
	if(_examineOpen || !_dialogPages.empty() || !_progress.inventory.valid())return;
	uint mapping[Inventory::kMaxSlots];_progress.inventory.compact(mapping);
	const auto selected=[&](uint old){return old<_progress.inventory.capacity && mapping[old]<_progress.inventory.capacity ? mapping[old] : MIN<uint>(old,_progress.inventory.capacity-1);};
	_inventorySelection=selected(_inventorySelection);
	if(_combineSource>=0)_combineSource=uint(_combineSource)<_progress.inventory.capacity && mapping[_combineSource]<_progress.inventory.capacity ? int(mapping[_combineSource]) : -1;
}

void ProbeEngine::drawInventory(Graphics::Surface &screen) {
	compactInventoryUI();
	screen.fillRect(screen.getRect(),screen.format.RGBToColor(0,0,0));
	if (_inventoryAtlas.pixels.empty()) return;
	const float scale = MIN(screen.w / 800.0f, screen.h / 600.0f);
	const int xOff = int(roundf((screen.w - 800.0f * scale) * 0.5f));
	const int yOff = int(roundf((screen.h - 600.0f * scale) * 0.5f));
	const auto sx = [&](float x) { return xOff + int(roundf(x * scale)); };
	const auto sy = [&](float y) { return yOff + int(roundf(y * scale)); };
	const auto rectangle = [&](int x,int y,int w,int h) { return Common::Rect(sx(x), sy(y), sx(x + w), sy(y + h)); };
	const auto sprite=[&](int l,int t,int r,int b,int x,int y,int w,int h,bool dim=false) {
		drawInventorySprite(screen,Common::Rect(l,t,r,b),rectangle(x,y,w,h),dim);
	};
	const auto frame=[&](int x,int y,int w,int h) {
		sprite(250,658,260,768,x,y,5,h);sprite(390,658,400,768,x+w-5,y,5,h);
		sprite(260,658,390,668,x+5,y,w-10,5);sprite(260,758,390,768,x+5,y+h-5,w-10,5);
	};
	const Graphics::Font *smallFont = (scale >= 1.4f && _hudFont.loaded()) ? (const Graphics::Font *)&_hudFont : FontMan.getFontByUsage(Graphics::FontManager::kBigGUIFont);
	const Graphics::Font *titleFont = (scale >= 1.6f && _dialogFont.loaded()) ? (const Graphics::Font *)&_dialogFont : smallFont;
	const uint32 ivory=screen.format.RGBToColor(208,210,182);
	const auto text=[&](const Common::String &s,int x,int y,int width) { smallFont->drawString(&screen,s,sx(x),sy(y),MAX(1,int(roundf(width*scale))),ivory); };
	// Original metalwork, right-panel STARS texture and lower message roller.
	sprite(1044,0,1490,832,540,88,260,512);
	sprite(0,0,1024,142,0,0,800,96);
	sprite(0,142,50,880,0,96,22,334);
	sprite(1000,142,1024,880,522,96,18,334);
	sprite(0,870,1044,1008,0,422,540,66);
	sprite(0,1440,72,1990,0,488,24,112);
	// Header medallions and their original lettering.
	sprite(450,1100,540,1198,216,16,58,64,_inventoryHeader!=0);
	sprite(354,1100,446,1198,366,16,58,64,_inventoryHeader!=1);
	sprite(450,1008,540,1100,516,16,58,64,_inventoryHeader!=2);
	sprite(1920,492,2008,524,279,38,72,25);
	sprite(1920,524,2016,556,429,38,76,25);
	sprite(1920,584,2008,616,579,38,72,25);
	drawInventoryIcon(screen,_progress.personalItem,rectangle(682,15,96,64));
	if(_inventoryHeader==3) frame(674,8,112,78);
	// Original ECG housing, graph paper and health-dependent waveform history.
	sprite(1490,628,1910,846,30,110,216,148);
	sprite(1536,0,2048,128,81,129,149,91);
	const uint label=inventoryHealthRow(_progress.health,_progress.maxHealth,_progress.poisonFlags);
	sprite(1564,944+label*32,1730,972+label*32,85,230,135,22);
	if(!_inventoryPulse.initialized)resetInventoryPulse(_inventoryPulse,_inventoryPulseData,inventoryHealthRow(_progress.health,_progress.maxHealth));
	const Common::Rect graph=rectangle(82,130,147,89);
	for(uint i=1;i<50;++i){
		const int x0=sx(82.0f+(49-i)*147.0f/49.0f), x1=MIN<int>(graph.right-1, sx(82.0f+(50-i)*147.0f/49.0f));
		const int y0=CLIP<int>(sy(CLIP(176.0f+_inventoryPulse.trace[i],130.0f,218.0f)), graph.top, graph.bottom-1);
		const int y1=CLIP<int>(sy(CLIP(176.0f+_inventoryPulse.trace[i-1],130.0f,218.0f)), graph.top, graph.bottom-1);
		const uint32 rgb=_inventoryPulse.colors[i-1];
		const uint32 ink=screen.format.RGBToColor((rgb>>16)&255,(rgb>>8)&255,rgb&255);
		screen.drawLine(x0,y0,x1,y1,ink);
		if(scale>=1.5f && y0+1<graph.bottom && y1+1<graph.bottom)screen.drawLine(x0,y0+1,x1,y1+1,ink);
	}

	sprite(400,658,748,720,305,125,195,36);
	sprite(250,658,400,768,417,165,83,83);
	sprite(40,776,170,818,328,220,80,22);
	sprite(736,1180,1328,1196,305,214,105,5);
	if(_progress.defensiveBatteries){drawInventoryIcon(screen,121,rectangle(421,169,75,70));text(Common::String::format("%u",_progress.defensiveBatteries),477,225,25);}
	else if(_progress.defensiveDaggers){drawInventoryIcon(screen,112,rectangle(421,169,75,70));text(Common::String::format("%u",_progress.defensiveDaggers),477,225,25);}
	// The original item grid and selection border, six slots for Chris.
	const int rows=(_progress.inventory.capacity+1)/2, cellHeight=MIN(92,286/rows);
	for(uint i=0;i<_progress.inventory.capacity;++i) {
		const int x=555+(i%2)*117,y=112+(i/2)*cellHeight;
		sprite(352,1216,1174,1290,x,y+cellHeight-3,112,3);
		sprite(0,1440,72,1990,x+113,y,3,cellHeight);
		const InventorySlot &slot=_progress.inventory.slots[i];
		drawInventoryIcon(screen,slot.item,rectangle(x+5,y+5,104,cellHeight-10));
		if(firearmItem(slot.item) || slot.item==27 || slot.quantity>1)text(Common::String::format("%u",slot.item==27 ? _progress.fuelCanteenCharges : (firearmItem(slot.item)) ? slot.ammunition : slot.quantity),x+82,y+cellHeight-20,30);
		if(slot.item && slot.item==_progress.equippedWeapon)text("E",x+5,y+5,20);
		if(i==_inventorySelection && _inventoryHeader<0) frame(x-2,y-2,116,cellHeight+2);
	}
	sprite(1348,1346,1526,1382,615,414,142,28);
	sprite(400,720,738,766,562,449,220,28);
	const InventorySlot &selected=_progress.inventory.slots[MIN<uint>(_inventorySelection,_progress.inventory.capacity-1)];
	// This panel belongs to equipment; cursor selection only changes the description.
	const uint weapon=_progress.equippedWeapon;
	if(weapon==1 || weapon==2 || firearmItem(weapon))drawInventoryIcon(screen,weapon,rectangle(583,490,188,103));
	if(selected.item) { const GameMessage *name=itemMessage(selected.item); if(name)titleFont->drawString(&screen,name->text,sx(48),sy(506),MAX(1,int(roundf(465*scale))),ivory); }
	if(!_inventoryNotice.empty()) {
		const int wrapW = MAX(1, int(roundf(450 * scale)));
		Common::Array<Common::String> lines;smallFont->wordWrapText(_inventoryNotice,wrapW,lines);
		for(uint i=0;i<MIN<uint>(2,lines.size());++i)text(lines[i],48,548+i*18,450);
	}
	if(_inventoryMenu>=0) {
		const bool weapon=selected.item==1 || selected.item==2 || firearmItem(selected.item);
		for(int action=0;action<3;++action) {
			const int l=action==0 ? (weapon ? 1504 : 1712) : action==1 ? 1504 : 1712;
			const int t=action==0 ? 496 : 560;
			sprite(l,t,l+208,t+56,292,285+action*43,200,39,action!=_inventoryMenu);
			if(action==_inventoryMenu)sprite(866,404,922,466,263,289+action*43,27,30);
		}
	}
}

void ProbeEngine::inventoryKey(Common::KeyCode key) {
	compactInventoryUI();
	if(key==Common::KEYCODE_i) { _inventoryOpen=false;_inventoryMenu=_inventoryHeader=_combineSource=-1;return; }
	if(key==Common::KEYCODE_ESCAPE) {
		if(_inventoryMenu>=0)_inventoryMenu=-1;
		else if(_combineSource>=0){_combineSource=-1;_inventoryNotice.clear();}
		else {_inventoryOpen=false;_inventoryHeader=-1;}
		return;
	}
	if(_inventoryMenu>=0) {
		if(key==Common::KEYCODE_UP)_inventoryMenu=(_inventoryMenu+2)%3;
		if(key==Common::KEYCODE_DOWN)_inventoryMenu=(_inventoryMenu+1)%3;
		if(key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER) {
			const int action=_inventoryMenu;_inventoryMenu=-1;
			if(action==0)useInventoryItem(); else if(action==1)combineInventoryItems(); else openItemExamination();
		}
		return;
	}
	if(key==Common::KEYCODE_m){openMap();return;}
	if(key==Common::KEYCODE_f){_inventoryHeader=-1;openFiles();return;}
	if(key==Common::KEYCODE_p){_inventoryHeader=-1;usePersonalItem();return;}
	if(_inventoryHeader>=0) {
		if(key==Common::KEYCODE_LEFT)_inventoryHeader=(_inventoryHeader+3)%4;
		if(key==Common::KEYCODE_RIGHT)_inventoryHeader=(_inventoryHeader+1)%4;
		if(key==Common::KEYCODE_DOWN)_inventoryHeader=-1;
		if(key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER) {
			const int header=_inventoryHeader;_inventoryHeader=-1;
			if(header==0)_inventoryOpen=false;
			else if(header==1)openFiles();
			else if(header==3)usePersonalItem();
			else openMap();
		}
		return;
	}
	if(key==Common::KEYCODE_c){combineInventoryItems();return;}
	if(key==Common::KEYCODE_x){openItemExamination();return;}
	if(key==Common::KEYCODE_RETURN || key==Common::KEYCODE_KP_ENTER) {
		if(_combineSource>=0)combineInventoryItems();
		else if(_progress.inventory.slots[_inventorySelection].item){_inventoryMenu=0;_inventoryNotice.clear();}
		return;
	}
	if(key==Common::KEYCODE_UP && _inventorySelection<2 && _combineSource<0){_inventoryHeader=0;return;}
	const uint selection=inventoryGridSelection(_inventorySelection,_progress.inventory.capacity,key);
	if(selection!=_inventorySelection){_inventorySelection=selection;_inventoryNotice.clear();}
}
} }
