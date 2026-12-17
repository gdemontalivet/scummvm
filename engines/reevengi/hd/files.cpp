/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/texture.h"
#include "common/config-manager.h"
#include "common/endian.h"
#include "common/fs.h"
#include "graphics/font.h"
#include "graphics/fontman.h"

namespace Reevengi {
namespace HD {

namespace {

uint resolveFileId(uint id, const CampaignFlags &flags) {
	return id == 13 ? (flags.get(3, 497) ? 23U : flags.get(3, 496) ? 24U : 29U)
	                : (id == 8 && flags.get(3, 490) ? 28U : id);
}

const char *fileDocumentStem(uint resolvedId) {
	switch (resolvedId) {
	case 0: return "file01_01";
	case 1: return "file01_02";
	case 2: return "file01_03";
	case 3: return "file01_04";
	case 4: return "file01_05";
	case 5: return "file02_01";
	case 6: return "file02_02";
	case 7: return "file02_03";
	case 8: return "file02_04";
	case 28: return "file02_04a";
	case 9: return "file02_05";
	case 10: return "file03_01";
	case 11: return "file03_02";
	case 12: return "file03_03";
	case 13:
	case 23:
	case 24: return "file03_04";
	case 29: return "file03_04a";
	case 14: return "file03_05";
	case 15: return "file04_01";
	case 16: return "file04_02";
	case 17: return "file04_03";
	case 18: return "file04_04";
	case 19: return "file04_05";
	default: return "file02_03";
	}
}

uint fileGroupForId(uint resolvedId) {
	if (resolvedId <= 4)
		return 0;
	if ((resolvedId >= 5 && resolvedId <= 9) || resolvedId == 28)
		return 1;
	if ((resolvedId >= 10 && resolvedId <= 14) || resolvedId == 23 || resolvedId == 24 || resolvedId == 29)
		return 2;
	if (resolvedId >= 15 && resolvedId <= 19)
		return 3;
	return 1;
}

uint inferFileIdFromText(const Common::String &firstPage, const CampaignFlags &flags) {
	if (firstPage.contains("S.T.A.R.S. Manual"))
		return 0;
	if (firstPage.contains("Kenneth") || firstPage.contains("film that belonged"))
		return 1;
	if (firstPage.contains("Book of Curses"))
		return 2;
	if (firstPage.contains("Trevor's diary") || firstPage.contains("Trevor's Diary") ||
	    firstPage.contains("Nov. 24, 1967") || firstPage.contains("Nov. 29, 1967") ||
	    firstPage.contains("something handwritten"))
		return 3;
	if (firstPage.contains("crumpled memo"))
		return 4;
	if (firstPage.contains("BOTANY"))
		return 5;
	if (firstPage.contains("disposal of dead bodies"))
		return 6;
	if (firstPage.contains("Keeper's Diary"))
		return 7;
	if (firstPage.contains("Researcher's Will"))
		return resolveFileId(8, flags);
	if (firstPage.contains("Mail to the Chief of Security"))
		return 9;
	if (firstPage.contains("Suicide") || firstPage.contains("Robert"))
		return 10;
	if (firstPage.contains("PLANT 42 REPORT"))
		return 11;
	if (firstPage.contains("Organic Chemistry"))
		return 12;
	if (firstPage.contains("A family picture and notes"))
		return 23;
	if (firstPage.contains("A family picture"))
		return resolveFileId(13, flags);
	if (firstPage.contains("Barry's photograph"))
		return 14;
	if (firstPage.contains("Researcher's letter"))
		return 15;
	if (firstPage.contains("V-ACT"))
		return 16;
	if (firstPage.contains("FAX"))
		return 17;
	if (firstPage.contains("SECURITY PROTOCOLS"))
		return 18;
	if (firstPage.contains("Observation Note"))
		return 19;
	return 7;
}

Common::String fileCatalogTitle(uint id, const Common::String &firstPage) {
	if (id == 1)
		return "Kenneth's Film";
	if (id == 3)
		return "Trevor's Diary";
	if (id == 6)
		return "Disposal of Dead Bodies";
	if (id == 16)
		return "V-ACT Researcher's Note";
	Common::String title = firstPage;
	title.trim();
	const size_t line = title.find('\n');
	if (line != Common::String::npos)
		title = title.substr(0, line);
	title.trim();
	return title;
}

void blendPixel(Graphics::Surface &screen, int x, int y, byte sr, byte sg, byte sb, uint alpha) {
	if (x < 0 || x >= screen.w || y < 0 || y >= screen.h || !alpha)
		return;
	uint32 *dst = static_cast<uint32 *>(screen.getBasePtr(x, y));
	byte dr, dg, db;
	screen.format.colorToRGB(*dst, dr, dg, db);
	*dst = screen.format.RGBToColor(
		(sr * alpha + dr * (255 - alpha)) / 255,
		(sg * alpha + dg * (255 - alpha)) / 255,
		(sb * alpha + db * (255 - alpha)) / 255);
}

void blendHLine(Graphics::Surface &screen, int x0, int x1, int y, byte sr, byte sg, byte sb, uint alpha) {
	if (y < 0 || y >= screen.h || !alpha)
		return;
	const int left = MAX(0, x0), right = MIN<int>(screen.w, x1);
	uint32 *row = static_cast<uint32 *>(screen.getBasePtr(0, y));
	for (int x = left; x < right; ++x) {
		byte dr, dg, db;
		screen.format.colorToRGB(row[x], dr, dg, db);
		row[x] = screen.format.RGBToColor(
			(sr * alpha + dr * (255 - alpha)) / 255,
			(sg * alpha + dg * (255 - alpha)) / 255,
			(sb * alpha + db * (255 - alpha)) / 255);
	}
}

void blendRectOutline(Graphics::Surface &screen, const Common::Rect &rect, byte sr, byte sg, byte sb, uint alpha) {
	if (rect.width() <= 1 || rect.height() <= 1 || !alpha)
		return;
	blendHLine(screen, rect.left, rect.right, rect.top, sr, sg, sb, alpha);
	blendHLine(screen, rect.left, rect.right, rect.bottom - 1, sr, sg, sb, alpha);
	for (int y = rect.top + 1; y < rect.bottom - 1; ++y) {
		blendPixel(screen, rect.left, y, sr, sg, sb, alpha);
		blendPixel(screen, rect.right - 1, y, sr, sg, sb, alpha);
	}
}

void blendReadingVignette(Graphics::Surface &screen, const Common::Rect &pane, int featherX, int featherY,
		byte vr, byte vg, byte vb, uint centerAlpha, uint edgeAlpha) {
	const int x0 = MAX<int>(0, pane.left), x1 = MIN<int>(screen.w, pane.right);
	const int y0 = MAX<int>(0, pane.top), y1 = MIN<int>(screen.h, pane.bottom);
	if (x0 >= x1 || y0 >= y1)
		return;
	const int fx = MAX(1, featherX), fy = MAX(1, featherY);
	for (int y = y0; y < y1; ++y) {
		const int dy = MIN(y - pane.top, pane.bottom - 1 - y);
		const uint wy = dy >= fy ? 256U : uint(CLIP<int>((dy * 256) / fy, 0, 256));
		uint32 *row = static_cast<uint32 *>(screen.getBasePtr(0, y));
		for (int x = x0; x < x1; ++x) {
			const int dx = MIN(x - pane.left, pane.right - 1 - x);
			const uint wx = dx >= fx ? 256U : uint(CLIP<int>((dx * 256) / fx, 0, 256));
			const uint w = (wx * wy) >> 8;
			const uint a = edgeAlpha + ((centerAlpha - edgeAlpha) * w) / 256;
			byte dr, dg, db;
			screen.format.colorToRGB(row[x], dr, dg, db);
			row[x] = screen.format.RGBToColor(
				(vr * a + dr * (255 - a)) / 255,
				(vg * a + dg * (255 - a)) / 255,
				(vb * a + db * (255 - a)) / 255);
		}
	}
}

void drawShadowedU32(Graphics::Surface &screen, const Graphics::Font *font, const Common::U32String &str,
		int x, int y, int w, uint32 color, uint32 shadow, int shadowOffset,
		Graphics::TextAlign align = Graphics::kTextAlignLeft) {
	if (str.empty())
		return;
	font->drawString(&screen, str, x + shadowOffset, y + shadowOffset, w, shadow, align);
	font->drawString(&screen, str, x, y, w, color, align);
}

void drawShadowedStr(Graphics::Surface &screen, const Graphics::Font *font, const Common::String &str,
		int x, int y, int w, uint32 color, uint32 shadow, int shadowOffset,
		Graphics::TextAlign align = Graphics::kTextAlignLeft) {
	if (str.empty())
		return;
	drawShadowedU32(screen, font, Common::U32String(str, Common::kUtf8), x, y, w, color, shadow, shadowOffset, align);
}

} // namespace

bool ProbeEngine::originalFileText(uint id, const CampaignFlags &flags, Common::String &text) {
	if (id >= 20 && id != 23 && id != 24 && id != 28 && id != 29) {
		_status = "Invalid original file definition";
		return false;
	}
	if (_fileMessages.empty() &&
	    !loadMessages("nativePC/arc/id/e_rom/subscr/file_eng.arc", "id\\e_rom\\common\\text\\eng\\FileMes_eng", _fileMessages))
		return false;
	const uint resolved = resolveFileId(id, flags);
	const auto *message = findMessageById(_fileMessages, resolved);
	Common::String result, formatted;
	// Only standard campaigns are admitted by the native front end: GAME+28
	// Real Survival mask0x4 is zero for both characters. Picture-only pages remain
	// outside this text viewer, as in the existing Cabin/Will presentation.
	if (!message || !resolveFileReferences(_fileMessages, message->label, flags, result, _status, 0) ||
	    !formatFileText(result, formatted, _status))
		return false;
	text = formatted;
	return true;
}

bool ProbeEngine::collectedFileText(uint id, Common::String &text) {
	return originalFileText(id, _progress.campaign, text);
}

Common::Array<uint> ProbeEngine::collectedFiles() const {
	return _itemRules.collectedFiles(_progress.campaign);
}

bool ProbeEngine::openFileDocument(uint id, const Common::String &text, uint returnMode) {
	const uint resolvedId = resolveFileId(id, _progress.campaign);
	if (!showMessage(text, false))
		return false;
	_readingFileId = int(resolvedId);
	_dialogRevealAll = true;
	_bookRead = 3;
	_fileReturnMode = returnMode;
	_inventoryOpen = false;
	_examineOpen = false;
	_filesOpen = false;
	return true;
}

bool ProbeEngine::showCollectedFile(uint id, uint returnMode) {
	bool collected = false;
	for (uint available : collectedFiles())
		if (id == available)
			collected = true;
	if (returnMode > 2 || !collected) {
		_status = "This file has not been collected.";
		return false;
	}
	Common::String text;
	if (!collectedFileText(id, text))
		return false;
	if (id == 2) {
		if (!openBookFile())
			return false;
		_filesOpen = false;
		_fileReturnMode = returnMode;
		return true;
	}
	return openFileDocument(id, text, returnMode);
}

bool ProbeEngine::loadFileUiArt() {
	const Common::String savedStatus = _status;
	if (!_dialogFont.loaded() || !_subtitleFont.loaded() || !_hudFont.loaded()) {
		if (!loadGameFonts()) {
			_status = savedStatus;
			return false;
		}
	}
	Common::String err;
	loadUiAtlas("nativePC/arc/id/e_rom/subscr/subscr_eng.arc",
		"id\\e_rom\\common\\tex\\eng\\sub\\sub_status_00_ID_HQ", 2048, _inventoryAtlas, 2048, &err);
	loadUiAtlas("nativePC/arc/id/e_rom/subscr/file_eng.arc",
		"id\\e_rom\\common\\tex\\eng\\sub\\file\\file_00_ID_HQ", 128, _fileControlsAtlas, 128, &err);
	loadUiAtlas("nativePC/arc/id/e_rom/subscr/subscr_eng.arc",
		"id\\e_rom\\common\\tex\\eng\\sub\\sub_file_00_ID_HQ", 2048, _fileSubscrAtlas, 1024, &err);
	_status = savedStatus;
	return !_fileControlsAtlas.pixels.empty();
}

const SceneTexture *ProbeEngine::loadFileDocumentArt(uint resolvedId) {
	const char *stem = fileDocumentStem(resolvedId);
	for (uint i = 0; i < _fileDocumentCache.size(); ++i) {
		if (_fileDocumentCache[i].stem == stem)
			return &_fileDocumentCache[i].texture;
	}
	const Common::String archiveRel = Common::String::format("nativePC/arc/id/e_rom/tex/common/file/%s_ID.arc", stem);
	const Common::String resource = Common::String::format("id\\e_rom\\common\\tex\\common\\sub\\file\\%s_ID", stem);
	Common::File file;
	ArcIndex archive;
	Common::String err;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join(archiveRel))) || !archive.load(file, err))
		return nullptr;
	for (uint i = 0; i < archive.entries().size(); ++i) {
		const ArcEntry &entry = archive.entries()[i];
		if (entry.path != resource || entry.type != 0x241f5deb)
			continue;
		Common::Array<byte> data;
		Graphics::Surface surface;
		if (!archive.readEntry(file, i, data, err) || !decodeTexture(data, surface, err))
			return nullptr;
		if (surface.w != 1024 || surface.h < 768) {
			surface.free();
			return nullptr;
		}
		// fmt=20 BC1 direct RGB; active 4:3 document region is Rect(0, 0, 1024, 768).
		FileDocumentArt doc;
		doc.stem = stem;
		doc.texture.width = 1024;
		doc.texture.height = 768;
		doc.texture.pixels.resize(1024 * 768);
		for (int y = 0; y < 768; ++y) {
			for (int x = 0; x < 1024; ++x) {
				byte a, r, g, b;
				surface.format.colorToARGB(READ_UINT32(surface.getBasePtr(x, y)), a, r, g, b);
				doc.texture.pixels[y * 1024 + x] = (uint32(255) << 24) | (uint32(r) << 16) | (uint32(g) << 8) | b;
			}
		}
		surface.free();
		if (_fileDocumentCache.size() >= 8)
			_fileDocumentCache.remove_at(0);
		_fileDocumentCache.push_back(doc);
		return &_fileDocumentCache.back().texture;
	}
	return nullptr;
}

void ProbeEngine::openFiles() {
	if (!_inventoryOpen || _examineOpen)
		return;
	for (uint id : collectedFiles()) {
		Common::String text;
		if (!collectedFileText(id, text)) {
			_inventoryNotice = _status;
			return;
		}
	}
	loadFileUiArt();
	_filesOpen = true;
	_fileSelection = 0;
	_combineSource = -1;
	memset(_keys, 0, sizeof(_keys));
	_knifeInput = KnifeInput();
	_running = false;
}

void ProbeEngine::fileMenuKey(Common::KeyCode key) {
	if (!_filesOpen)
		return;
	if (key == Common::KEYCODE_ESCAPE || key == Common::KEYCODE_f || key == Common::KEYCODE_i) {
		_filesOpen = false;
		return;
	}
	const Common::Array<uint> files = collectedFiles();
	if (files.empty())
		return;
	_fileSelection = MIN<uint>(_fileSelection, files.size() - 1);
	if (key == Common::KEYCODE_UP)
		_fileSelection = (_fileSelection + files.size() - 1) % files.size();
	else if (key == Common::KEYCODE_DOWN)
		_fileSelection = (_fileSelection + 1) % files.size();
	else if ((key == Common::KEYCODE_RETURN || key == Common::KEYCODE_KP_ENTER) && !showCollectedFile(files[_fileSelection], 2))
		_inventoryNotice = _status;
}

void ProbeEngine::drawFileDocument(Graphics::Surface &screen) {
	if (_dialogPages.empty())
		return;
	loadFileUiArt();

	// Clear pillarboxes and screen backdrop to near-black (6, 6, 8).
	screen.fillRect(screen.getRect(), screen.format.RGBToColor(6, 6, 8));

	const float scale = MIN(screen.w / 800.0f, screen.h / 600.0f);
	const int viewW = int(roundf(800.0f * scale));
	const int viewH = int(roundf(600.0f * scale));
	const int xOff = (screen.w - viewW) / 2;
	const int yOff = (screen.h - viewH) / 2;
	const auto sx = [&](float x) { return xOff + int(roundf(x * scale)); };
	const auto sy = [&](float y) { return yOff + int(roundf(y * scale)); };
	const auto sc = [&](float v) { return MAX(1, int(roundf(v * scale))); };

	const uint resolvedId = _readingFileId >= 0
		? resolveFileId(uint(_readingFileId), _progress.campaign)
		: inferFileIdFromText(_dialogPages[0], _progress.campaign);
	const SceneTexture *docTex = loadFileDocumentArt(resolvedId);

	const Common::Rect viewRect(xOff, yOff, xOff + viewW, yOff + viewH);
	if (docTex && !docTex->pixels.empty()) {
		drawInventorySprite(screen, Common::Rect(0, 0, 1024, 768), viewRect, false, docTex);
	} else {
		screen.fillRect(viewRect, screen.format.RGBToColor(16, 15, 14));
	}

	// Smooth semi-transparent dark reading vignette over the central page area
	// with subtle double antique hairline border.
	const Common::Rect pane(sx(64), sy(146), sx(736), sy(454));
	blendReadingVignette(screen, pane, sc(28), sc(22), 8, 9, 12, 178, 122);
	blendRectOutline(screen, pane, 162, 148, 118, 96);
	const Common::Rect innerPane(pane.left + sc(4), pane.top + sc(4), pane.right - sc(4), pane.bottom - sc(4));
	blendRectOutline(screen, innerPane, 126, 116, 92, 56);

	const Graphics::Font *bodyFont = (scale >= 1.55f && _dialogFont.loaded())
		? (const Graphics::Font *)&_dialogFont
		: (scale >= 0.95f && _hudFont.loaded())
			? (const Graphics::Font *)&_hudFont
			: FontMan.getFontByUsage(Graphics::FontManager::kBigGUIFont);
	const Graphics::Font *titleFont = (scale >= 1.55f && _subtitleFont.loaded())
		? (const Graphics::Font *)&_subtitleFont
		: (scale >= 1.15f && _dialogFont.loaded())
			? (const Graphics::Font *)&_dialogFont
			: bodyFont;
	const Graphics::Font *uiFont = (scale >= 1.35f && _hudFont.loaded())
		? (const Graphics::Font *)&_hudFont
		: FontMan.getFontByUsage(Graphics::FontManager::kBigGUIFont);

	const uint32 titleGold = screen.format.RGBToColor(246, 228, 178);
	const uint32 bodyCream = screen.format.RGBToColor(240, 236, 222);
	const uint32 pageIvory = screen.format.RGBToColor(222, 216, 194);
	const uint32 hintBronze = screen.format.RGBToColor(156, 148, 128);
	const uint32 shadow = screen.format.RGBToColor(4, 4, 6);
	const int shadowOff = MAX(1, int(roundf(1.2f * scale)));

	const uint curPage = MIN<uint>(_dialogPage, _dialogPages.size() - 1);
	const Common::String &rawPage = _dialogPages[curPage];

	// Split explicit lines while trimming leading/trailing blank padding lines
	// so vertical centering sits balanced inside the reading pane.
	Common::Array<Common::String> rawLines;
	uint startPos = 0;
	for (uint i = 0; i <= rawPage.size(); ++i) {
		if (i == rawPage.size() || rawPage[i] == '\n') {
			Common::String seg = rawPage.substr(startPos, i - startPos);
			if (!seg.empty() && seg.lastChar() == '\r')
				seg.deleteLastChar();
			rawLines.push_back(seg);
			startPos = i + 1;
		}
	}
	while (!rawLines.empty()) {
		Common::String t = rawLines.front();
		t.trim();
		if (!t.empty())
			break;
		rawLines.remove_at(0);
	}
	while (!rawLines.empty()) {
		Common::String t = rawLines.back();
		t.trim();
		if (!t.empty())
			break;
		rawLines.pop_back();
	}

	const int textMaxW = MAX(1, sx(708) - sx(92));
	Common::Array<Common::U32String> lines;
	for (uint i = 0; i < rawLines.size(); ++i) {
		Common::String trimmed = rawLines[i];
		trimmed.trim();
		if (trimmed.empty()) {
			lines.push_back(Common::U32String());
			continue;
		}
		Common::Array<Common::U32String> wrapped;
		bodyFont->wordWrapText(Common::U32String(rawLines[i], Common::kUtf8), textMaxW, wrapped);
		for (uint w = 0; w < wrapped.size(); ++w)
			lines.push_back(wrapped[w]);
	}

	Common::String trimmedWhole = rawPage;
	trimmedWhole.trim();
	const bool singleLineTitle = (curPage == 0 && lines.size() == 1 && trimmedWhole.size() <= 48);
	const bool twoLineTitle = (curPage == 0 && lines.size() == 2 && !lines[0].empty() && !lines[1].empty() && trimmedWhole.size() <= 68);

	if (singleLineTitle) {
		const int th = titleFont->getFontHeight();
		const int ty = (pane.top + pane.bottom - th) / 2 - sc(2);
		const int ruleHalf = MIN<int>(sc(165), MAX<int>(sc(95), titleFont->getStringWidth(lines[0]) / 2 + sc(24)));
		const int cx = (pane.left + pane.right) / 2;
		blendHLine(screen, cx - ruleHalf, cx + ruleHalf, ty - sc(14), 196, 178, 136, 115);
		drawShadowedU32(screen, titleFont, lines[0], sx(84), ty, sx(716) - sx(84), titleGold, shadow, shadowOff, Graphics::kTextAlignCenter);
		blendHLine(screen, cx - ruleHalf, cx + ruleHalf, ty + th + sc(14), 196, 178, 136, 115);
	} else if (twoLineTitle) {
		const int th0 = titleFont->getFontHeight();
		const int th1 = bodyFont->getFontHeight();
		const int gap = sc(12);
		const int totalH = th0 + gap + th1;
		const int ty0 = (pane.top + pane.bottom - totalH) / 2 - sc(2);
		const int cx = (pane.left + pane.right) / 2;
		const int ruleHalf = sc(140);
		drawShadowedU32(screen, titleFont, lines[0], sx(84), ty0, sx(716) - sx(84), titleGold, shadow, shadowOff, Graphics::kTextAlignCenter);
		drawShadowedU32(screen, bodyFont, lines[1], sx(84), ty0 + th0 + gap, sx(716) - sx(84), bodyCream, shadow, shadowOff, Graphics::kTextAlignCenter);
		blendHLine(screen, cx - ruleHalf, cx + ruleHalf, ty0 + totalH + sc(14), 196, 178, 136, 105);
	} else if (!lines.empty()) {
		const int maxAvailH = MAX(1, pane.height() - sc(24));
		int lineStep = MAX<int>(bodyFont->getFontHeight() + sc(4), sc(30));
		if (int(lines.size()) * lineStep > maxAvailH)
			lineStep = MAX<int>(bodyFont->getFontHeight(), maxAvailH / int(lines.size()));
		const int totalH = int(lines.size()) * lineStep;
		const int startY = (pane.top + pane.bottom - totalH) / 2;

		int maxLineW = 0;
		for (uint i = 0; i < lines.size(); ++i)
			maxLineW = MAX<int>(maxLineW, bodyFont->getStringWidth(lines[i]));

		const bool centerShortNotice = (curPage == 0 && lines.size() <= 3 && maxLineW <= sc(520));
		const bool leadHeaderLine = (curPage == 0 && lines.size() >= 3 && !lines[0].empty() && lines[1].empty());
		const int blockLeft = CLIP<int>((pane.left + pane.right - maxLineW) / 2, sx(94), sx(134));
		const int blockW = MAX(1, sx(712) - blockLeft);

		for (uint i = 0; i < lines.size(); ++i) {
			if (lines[i].empty())
				continue;
			const int ly = startY + int(i) * lineStep;
			if (centerShortNotice || (leadHeaderLine && i == 0)) {
				drawShadowedU32(screen, bodyFont, lines[i], sx(84), ly, sx(716) - sx(84),
					(leadHeaderLine && i == 0) ? titleGold : bodyCream, shadow, shadowOff, Graphics::kTextAlignCenter);
			} else {
				drawShadowedU32(screen, bodyFont, lines[i], blockLeft, ly, blockW, bodyCream, shadow, shadowOff, Graphics::kTextAlignLeft);
			}
		}
	}

	// Original file_00_ID_HQ left/right page-turn arrows in the margins.
	if (!_fileControlsAtlas.pixels.empty()) {
		if (curPage > 0) {
			drawInventorySprite(screen, Common::Rect(0, 0, 48, 42),
				Common::Rect(sx(14), sy(280), sx(54), sy(315)), false, &_fileControlsAtlas);
		}
		if (curPage + 1 < _dialogPages.size()) {
			drawInventorySprite(screen, Common::Rect(0, 0, 48, 42),
				Common::Rect(sx(746), sy(280), sx(786), sy(315)), false, &_fileControlsAtlas, 0xffffffff, true);
		}
	}

	// Bottom center page counter & navigation prompt, plus file_00_ID_HQ Exit badge at bottom right.
	const Common::String pageCounter = Common::String::format("Page %u / %u", curPage + 1, _dialogPages.size());
	const Common::String navHint = _dialogPages.size() > 1
		? (_gamepad.used() ? "D-Pad / A: Turn Page     B: Exit" : "Left / Right / Enter: Turn Page     Esc: Exit")
		: (_gamepad.used() ? "A / B: Exit" : "Enter / Esc: Exit");
	drawShadowedStr(screen, uiFont, navHint, sx(130), sy(518), sx(670) - sx(130), hintBronze, shadow, 1, Graphics::kTextAlignCenter);
	drawShadowedStr(screen, uiFont, pageCounter, sx(240), sy(546), sx(560) - sx(240), pageIvory, shadow, 1, Graphics::kTextAlignCenter);

	if (!_fileControlsAtlas.pixels.empty()) {
		drawInventorySprite(screen, Common::Rect(0, 42, 96, 76),
			Common::Rect(sx(686), sy(538), sx(782), sy(572)), false, &_fileControlsAtlas);
	}
}

void ProbeEngine::drawFiles(Graphics::Surface &screen) {
	loadFileUiArt();

	// Authentic 4:3 RE HD Remaster FILES sub-screen with near-black pillarboxes.
	screen.fillRect(screen.getRect(), screen.format.RGBToColor(6, 6, 8));

	const float scale = MIN(screen.w / 800.0f, screen.h / 600.0f);
	const int viewW = int(roundf(800.0f * scale));
	const int viewH = int(roundf(600.0f * scale));
	const int xOff = (screen.w - viewW) / 2;
	const int yOff = (screen.h - viewH) / 2;
	const auto sx = [&](float x) { return xOff + int(roundf(x * scale)); };
	const auto sy = [&](float y) { return yOff + int(roundf(y * scale)); };
	const auto sc = [&](float v) { return MAX(1, int(roundf(v * scale))); };
	const auto rectangle = [&](int x, int y, int w, int h) {
		return Common::Rect(sx(x), sy(y), sx(x + w), sy(y + h));
	};
	const auto invSprite = [&](int l, int t, int r, int b, int x, int y, int w, int h, bool dim = false) {
		if (!_inventoryAtlas.pixels.empty())
			drawInventorySprite(screen, Common::Rect(l, t, r, b), rectangle(x, y, w, h), dim);
	};
	const auto frame = [&](int x, int y, int w, int h) {
		if (!_inventoryAtlas.pixels.empty()) {
			invSprite(250, 658, 260, 768, x, y, 5, h);
			invSprite(390, 658, 400, 768, x + w - 5, y, 5, h);
			invSprite(260, 658, 390, 668, x + 5, y, w - 10, 5);
			invSprite(260, 758, 390, 768, x + 5, y + h - 5, w - 10, 5);
		} else {
			blendRectOutline(screen, rectangle(x, y, w, h), 160, 146, 112, 160);
		}
	};

	screen.fillRect(Common::Rect(xOff, yOff, xOff + viewW, yOff + viewH), screen.format.RGBToColor(14, 14, 15));

	// Top header metalwork, outer side rails & highlighted FILE medallion (matching drawInventory).
	invSprite(0, 0, 1024, 142, 0, 0, 800, 96);
	invSprite(0, 142, 50, 880, 0, 96, 20, 444);
	invSprite(1000, 142, 1024, 880, 782, 96, 18, 444);

	invSprite(450, 1100, 540, 1198, 216, 16, 58, 64, true);
	invSprite(354, 1100, 446, 1198, 366, 16, 58, 64, false);
	invSprite(450, 1008, 540, 1100, 516, 16, 58, 64, true);
	invSprite(1920, 492, 2008, 524, 279, 38, 72, 25, true);
	invSprite(1920, 524, 2016, 556, 429, 38, 76, 25, false);
	invSprite(1920, 584, 2008, 616, 579, 38, 72, 25, true);
	frame(360, 10, 152, 74);
	drawInventoryIcon(screen, _progress.personalItem, rectangle(682, 15, 96, 64));

	const Graphics::Font *listFont = (scale >= 1.4f && _hudFont.loaded())
		? (const Graphics::Font *)&_hudFont
		: FontMan.getFontByUsage(Graphics::FontManager::kBigGUIFont);
	const Graphics::Font *titleFont = (scale >= 1.6f && _dialogFont.loaded())
		? (const Graphics::Font *)&_dialogFont
		: listFont;

	const uint32 gold = screen.format.RGBToColor(244, 224, 174);
	const uint32 ivory = screen.format.RGBToColor(214, 210, 190);
	const uint32 muted = screen.format.RGBToColor(160, 154, 134);
	const uint32 shadow = screen.format.RGBToColor(6, 6, 8);
	const int shadowOff = MAX(1, int(roundf(scale)));

	// Left panel: original sub_file_00_ID_HQ ruled "Index" parchment panel.
	const Common::Rect leftPanel = rectangle(24, 104, 390, 434);
	if (!_fileSubscrAtlas.pixels.empty()) {
		drawInventorySprite(screen, Common::Rect(0, 0, 576, 456), leftPanel, false, &_fileSubscrAtlas);
	} else {
		screen.fillRect(leftPanel, screen.format.RGBToColor(38, 32, 26));
		frame(24, 104, 390, 434);
		drawShadowedStr(screen, listFont, "Index", sx(40), sy(118), sc(358), gold, shadow, shadowOff, Graphics::kTextAlignCenter);
	}

	const Common::Array<uint> files = collectedFiles();
	if (!files.empty()) {
		const uint selIdx = MIN<uint>(_fileSelection, files.size() - 1);
		drawShadowedStr(screen, listFont,
			Common::String::format("%u / %u", selIdx + 1, files.size()),
			sx(314), sy(118), sc(84), gold, shadow, shadowOff, Graphics::kTextAlignRight);
	}

	if (files.empty()) {
		drawShadowedStr(screen, listFont, "No files collected.",
			sx(48), sy(296), sc(342), ivory, shadow, shadowOff, Graphics::kTextAlignCenter);
	} else {
		const uint selIdx = MIN<uint>(_fileSelection, files.size() - 1);
		const uint visible = 9;
		const uint first = selIdx < visible
			? 0
			: MIN<uint>(selIdx - visible + 1, files.size() > visible ? files.size() - visible : 0);

		for (uint i = first; i < MIN<uint>(files.size(), first + visible); ++i) {
			Common::String text;
			Common::Array<Common::String> pages;
			if (!collectedFileText(files[i], text) || !messagePages(text, pages) || pages.empty())
				continue;
			const Common::String title = fileCatalogTitle(files[i], pages[0]);
			const int rowY = 172 + int(i - first) * 34;
			const bool isSelected = (i == selIdx);
			if (isSelected) {
				if (!_fileSubscrAtlas.pixels.empty()) {
					drawInventorySprite(screen, Common::Rect(4, 930, 514, 996),
						rectangle(38, rowY - 4, 362, 28), false, &_fileSubscrAtlas);
				} else {
					screen.fillRect(rectangle(38, rowY - 4, 362, 28), screen.format.RGBToColor(24, 52, 36));
				}
				invSprite(866, 404, 922, 466, 42, rowY, 18, 20);
			}
			drawShadowedStr(screen, listFont, title,
				sx(66), sy(rowY + 1), sc(324), isSelected ? gold : ivory, shadow, shadowOff);
		}

		if (first > 0)
			drawShadowedStr(screen, listFont, "^", sx(200), sy(152), sc(38), gold, shadow, 1, Graphics::kTextAlignCenter);
		if (first + visible < files.size())
			drawShadowedStr(screen, listFont, "v", sx(200), sy(506), sc(38), gold, shadow, 1, Graphics::kTextAlignCenter);
	}

	// Right panel: dark preview frame with original group banner, live 4:3 file illustration & page count.
	const Common::Rect rightPanel = rectangle(428, 104, 348, 434);
	screen.fillRect(rightPanel, screen.format.RGBToColor(18, 17, 16));
	invSprite(1044, 0, 1490, 832, 428, 104, 348, 434, true);
	blendReadingVignette(screen, rightPanel, sc(16), sc(16), 10, 11, 13, 195, 165);
	frame(428, 104, 348, 434);

	if (!files.empty()) {
		const uint selIdx = MIN<uint>(_fileSelection, files.size() - 1);
		const uint selId = files[selIdx];
		const uint resolvedId = resolveFileId(selId, _progress.campaign);
		const uint group = fileGroupForId(resolvedId);

		// Original sub_file_00_ID_HQ group plaque (I. Mansion 1 .. IV. Laboratory).
		if (!_fileSubscrAtlas.pixels.empty()) {
			const int bannerTop = 323 + int(group) * 80;
			drawInventorySprite(screen, Common::Rect(1391, bannerTop, 1793, bannerTop + 76),
				rectangle(450, 116, 304, 42), false, &_fileSubscrAtlas);
		} else {
			static const char *const groupNames[4] = {
				"I. Mansion 1", "II. Mansion 2", "III. Courtyard / Residence", "IV. Laboratory"
			};
			drawShadowedStr(screen, listFont, groupNames[group & 3],
				sx(450), sy(126), sc(304), gold, shadow, shadowOff, Graphics::kTextAlignCenter);
		}

		// Live 4:3 preview of the selected file's file0X_0Y_ID illustration.
		const Common::Rect previewRect = rectangle(446, 168, 312, 234);
		screen.fillRect(previewRect, screen.format.RGBToColor(6, 6, 8));
		const SceneTexture *docTex = loadFileDocumentArt(resolvedId);
		if (docTex && !docTex->pixels.empty()) {
			drawInventorySprite(screen, Common::Rect(0, 0, 1024, 768), previewRect, false, docTex);
		}
		frame(444, 166, 316, 238);

		Common::String text;
		Common::Array<Common::String> pages;
		if (collectedFileText(selId, text) && messagePages(text, pages) && !pages.empty()) {
			const Common::String title = fileCatalogTitle(selId, pages[0]);
			uint totalPages = pages.size();
			if (_dialogFont.loaded()) {
				const int wrapW = int(roundf(690 * (kSceneWidth / 800.0f)));
				uint wrappedPages = 0;
				for (uint p = 0; p < pages.size(); ++p) {
					Common::Array<Common::U32String> wlines;
					_dialogFont.wordWrapText(Common::U32String(pages[p], Common::kUtf8), wrapW, wlines);
					wrappedPages += MAX<uint>(1, (wlines.size() + 6) / 7);
				}
				if (wrappedPages)
					totalPages = wrappedPages;
			}

			Common::Array<Common::U32String> titleLines;
			titleFont->wordWrapText(Common::U32String(title, Common::kUtf8), MAX(1, sc(312)), titleLines);
			for (uint l = 0; l < MIN<uint>(2, titleLines.size()); ++l) {
				drawShadowedU32(screen, titleFont, titleLines[l],
					sx(446), sy(416 + int(l) * 26), sc(312), gold, shadow, shadowOff, Graphics::kTextAlignCenter);
			}

			const int metaY = titleLines.size() > 1 ? 474 : 458;
			const Common::String pageLabel = Common::String::format("%u %s", totalPages, totalPages == 1 ? "Page" : "Pages");
			drawShadowedStr(screen, listFont, pageLabel,
				sx(446), sy(metaY), sc(312), ivory, shadow, shadowOff, Graphics::kTextAlignCenter);
			drawShadowedStr(screen, listFont, _gamepad.used() ? "Press A to Read" : "Press Enter to Read",
				sx(446), sy(502), sc(312), muted, shadow, 1, Graphics::kTextAlignCenter);
		}
	} else {
		drawShadowedStr(screen, listFont, "Collect documents and journals to inspect them here.",
			sx(454), sy(296), sc(296), muted, shadow, 1, Graphics::kTextAlignCenter);
	}

	// Lower footer controls & original file_00_ID_HQ Exit badge.
	drawShadowedStr(screen, listFont,
		_gamepad.used() ? "Up / Down: Select     A: Read     B: Inventory" : "Up / Down: Select     Enter: Read     Esc: Inventory",
		sx(32), sy(554), sc(636), ivory, shadow, 1, Graphics::kTextAlignLeft);

	if (!_fileControlsAtlas.pixels.empty()) {
		drawInventorySprite(screen, Common::Rect(0, 42, 96, 76),
			Common::Rect(sx(684), sy(546), sx(776), sy(578)), false, &_fileControlsAtlas);
	}
}

} // namespace HD
} // namespace Reevengi
