/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "graphics/font.h"
#include "graphics/fontman.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::originalFileText(uint id,const CampaignFlags &flags,Common::String &text) {
 if(id>=20 && id!=23 && id!=24 && id!=28 && id!=29){_status="Invalid original file definition";return false;}
 if(_fileMessages.empty() && !loadMessages("nativePC/arc/id/e_rom/subscr/file_eng.arc","id\\e_rom\\common\\text\\eng\\FileMes_eng",_fileMessages))return false;
 const uint resolved=id==13 ? (flags.get(3,497) ? 23:flags.get(3,496) ? 24:29):id==8 && flags.get(3,490) ? 28:id;
 const auto *message=findMessageById(_fileMessages,resolved);Common::String result,formatted;
 // Only standard campaigns are admitted by the native front end: GAME+28
 // Real Survival mask0x4 is zero for both characters. Picture-only pages remain
 // outside this text viewer, as in the existing Cabin/Will presentation.
 if(!message || !resolveFileReferences(_fileMessages,message->label,flags,result,_status,0) || !formatFileText(result,formatted,_status))return false;
 text=formatted;return true;
}
bool ProbeEngine::collectedFileText(uint id,Common::String &text){return originalFileText(id,_progress.campaign,text);}

Common::Array<uint> ProbeEngine::collectedFiles() const {
	return _itemRules.collectedFiles(_progress.campaign);
}

bool ProbeEngine::showCollectedFile(uint id, uint returnMode) {
	bool collected=false;for(uint available:collectedFiles())if(id==available)collected=true;
	if (returnMode>2 || !collected) { _status="This file has not been collected."; return false; }
	Common::String text; if (!collectedFileText(id,text)) return false;
	if (id==2) { if (!openBookFile()) return false; }
	else {
		if (!showMessage(text)) return false;
		_bookRead=3; _inventoryOpen=false; _examineOpen=false;
	}
	_filesOpen=false; _fileReturnMode=returnMode; return true;
}

void ProbeEngine::openFiles() {
	if (!_inventoryOpen || _examineOpen) return;
	for (uint id:collectedFiles()) { Common::String text; if (!collectedFileText(id,text)) { _inventoryNotice=_status; return; } }
	_filesOpen=true; _fileSelection=0; _combineSource=-1;
	memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _running=false;
}

void ProbeEngine::fileMenuKey(Common::KeyCode key) {
	if (!_filesOpen) return;
	if (key==Common::KEYCODE_ESCAPE || key==Common::KEYCODE_f || key==Common::KEYCODE_i) { _filesOpen=false; return; }
	const Common::Array<uint> files=collectedFiles(); if (files.empty()) return;
	_fileSelection=MIN<uint>(_fileSelection,files.size()-1);
	if (key==Common::KEYCODE_UP) _fileSelection=(_fileSelection+files.size()-1)%files.size();
	else if (key==Common::KEYCODE_DOWN) _fileSelection=(_fileSelection+1)%files.size();
	else if (key==Common::KEYCODE_RETURN && !showCollectedFile(files[_fileSelection],2)) _inventoryNotice=_status;
}

void ProbeEngine::drawFiles(Graphics::Surface &screen) {
	const float uiScale = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
	const uint32 black=screen.format.RGBToColor(15,18,22), white=screen.format.RGBToColor(210,216,220), green=screen.format.RGBToColor(115,218,170);
	const Graphics::Font *font=(screen.w>=1200 && _dialogFont.loaded()) ? (const Graphics::Font *)&_dialogFont : FontMan.getFontByUsage(Graphics::FontManager::kConsoleFont);
	const int panelH=sc(360), top=(screen.h-panelH)/2;
	screen.fillRect(Common::Rect(sc(55),top,screen.w-sc(55),top+panelH),black);
	font->drawString(&screen,"FILES",sc(80),top+sc(22),sc(640),green);
	const Common::Array<uint> files=collectedFiles();
	if (files.empty()) font->drawString(&screen,"No files collected.",sc(80),top+sc(70),sc(640),white);
	const uint visible=9,first=_fileSelection<visible ? 0:MIN<uint>(_fileSelection-visible+1,files.size()>visible ? files.size()-visible:0);
	for (uint i=first;i<MIN<uint>(files.size(),first+visible);++i) {
		Common::String text; Common::Array<Common::String> pages;
		if (!collectedFileText(files[i],text) || !messagePages(text,pages)) continue;
		Common::String title=files[i]==1 ? Common::String("Kenneth's Film"):pages[0];const uint line=title.find('\n');if(line!=Common::String::npos)title=title.substr(0,line);
		font->drawString(&screen,Common::String(i==_fileSelection ? "> " : "  ")+title,sc(80),top+sc(70)+int(i-first)*sc(26),sc(640),i==_fileSelection ? green : white);
	}
	if(!files.empty())font->drawString(&screen,Common::String::format("%u / %u",MIN<uint>(_fileSelection+1,files.size()),files.size()),sc(620),top+sc(22),sc(100),white);
	font->drawString(&screen,"Up / Down: select   Enter: read   Esc: inventory",sc(80),top+sc(322),sc(640),green);
}
} // namespace HD
} // namespace Reevengi
