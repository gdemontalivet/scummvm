/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_SUBTITLE_H
#define REEVENGI_HD_SUBTITLE_H
#include "common/array.h"
#include "common/str.h"
#include "common/ustr.h"
namespace Reevengi {
namespace HD {
struct SubtitleToken {
	uint32 kind=0,value=0;
};
struct SubtitleProgram { Common::Array<SubtitleToken> tokens; bool choice=false; };
struct SubtitleState {
	uint32 phase=1,cursor=0,page=0,shown=0,flags=0;
	float timer=0,typing=0;
	bool enabled=true;
};
// Bounded cinematic text subset: Unicode glyphs, CR/LF, TIME and PAGE. The
// explicit interactive profile also accepts terminal YN and an outer SPD0
// wrapper. Other commands refuse transactionally.
bool compileSubtitle(const Common::String &text,SubtitleProgram &program,Common::String &error,bool allowChoice=false);
bool beginSubtitle(const SubtitleProgram &program,SubtitleState &state);
// Original GUI object update 0x9ed930 and token interpreter 0x9ec560.
// Caller supplies GUI frame units, separately from the scene clock. Pause by
// withholding the call. Page acknowledgement is a separate controller phase.
bool advanceSubtitle(const SubtitleProgram &program,float step,SubtitleState &state);
Common::U32String subtitleText(const SubtitleProgram &program,const SubtitleState &state);
struct SubtitleCaption {
	SubtitleState text;
	uint32 phase=0;
	bool visible=true;
};
// Instant typing and automatic PAGE acknowledgements. An owned choice retains
// its final page; the caller collects its answer. Preserve controller/GUI phases.
bool beginSubtitleCaption(const SubtitleProgram &program,SubtitleCaption &caption);
bool advanceSubtitleCaption(const SubtitleProgram &program,float step,SubtitleCaption &caption);
} // namespace HD
} // namespace Reevengi
#endif
