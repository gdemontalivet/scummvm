/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/subtitle.h"
namespace Reevengi {
namespace HD {
static bool validProgram(const SubtitleProgram &program) {
	if (program.tokens.empty() || program.tokens.size()>16384 || program.tokens[0].kind!=11) return false;
	for (const SubtitleToken &token:program.tokens) {
		if (token.kind!=4 && token.kind!=9 && token.kind!=11) return false;
		if (token.kind==4 && (!token.value || token.value>0x10ffff || (token.value>=0xd800 && token.value<=0xdfff))) return false;
		if (token.kind==9 && token.value>1000000) return false;
	}
	return true;
}
bool compileSubtitle(const Common::String &text,SubtitleProgram &program,Common::String &error,bool allowChoice) {
	error="Unsupported cinematic text command or encoding";
	if (text.empty() || text.size()>16384 || text.contains('\0')) return false;
	const Common::U32String decoded(text);
	if (decoded.encode()!=text) return false;
	SubtitleProgram parsed; bool instant=false,closed=false; SubtitleToken token; token.kind=11; parsed.tokens.push_back(token);
	for (uint i=0;i<decoded.size();++i) {
		const uint32 ch=decoded[i];
		if (ch=='<') {
			uint end=i+1; while (end<decoded.size() && decoded[end]!='>') ++end;
			if (end==decoded.size()) return false;
			const Common::String tag=Common::U32String(decoded.c_str()+i+1,decoded.c_str()+end).encode();
			token=SubtitleToken();
			if (closed) return false;
			if (allowChoice && tag=="SPD 0" && i==0) { instant=true; i=end; continue; }
			if (allowChoice && tag=="/SPD" && instant && !closed) { closed=true; i=end; continue; }
			if (allowChoice && tag=="YN" && !parsed.choice) { parsed.choice=true; i=end; continue; }
			if (parsed.choice) return false;
			if (tag=="PAGE") token.kind=11;
			else if (tag.hasPrefix("TIME ") && tag.size()>5) {
				token.kind=9;
				for (uint j=5;j<tag.size();++j) {
					if (tag[j]<'0' || tag[j]>'9' || token.value>100000) return false;
					token.value=token.value*10+tag[j]-'0';
				}
			} else return false;
			parsed.tokens.push_back(token); i=end;
		} else if (ch!='\r') {
			if (parsed.choice || closed) { if (ch!=' ' && ch!='\n' && ch!='\t') return false; continue; }
			if (ch<32 && ch!='\n') return false;
			token.kind=4; token.value=ch; parsed.tokens.push_back(token);
		}
	}
	if (!validProgram(parsed) || (instant && !closed)) return false;
	program=parsed; error.clear(); return true;
}
bool beginSubtitle(const SubtitleProgram &program,SubtitleState &state) {
	if (!validProgram(program)) return false;
	state=SubtitleState(); return true;
}
bool advanceSubtitle(const SubtitleProgram &program,float step,SubtitleState &state) {
	if (!validProgram(program) || !(step>=-1000000 && step<=1000000) || state.phase>4 || state.phase==3 || state.cursor>program.tokens.size() ||
		state.page>state.cursor || !(state.timer>=-100000000 && state.timer<=100000000) || (state.phase==2 && state.timer<0) ||
		!(state.typing>=0 && state.typing<=1000000)) return false;
	SubtitleState next=state; next.timer+=step<0 ? -step : step;
	if (next.phase==1) {
		const bool force=(next.flags&0x800)!=0; next.flags&=~0x800U;
		while (next.cursor<program.tokens.size()) {
			const SubtitleToken &token=program.tokens[next.cursor];
			if (token.kind==4) {
				if (next.timer<next.typing && !force) break;
				++next.shown; next.timer-=next.typing;
			} else if (token.kind==9) { next.timer=0; next.phase=2; break; }
			else if (token.kind==11 && next.cursor!=next.page) { next.phase=4; break; }
			++next.cursor;
		}
		if (next.cursor==program.tokens.size()) next.phase=0;
	} else if (next.phase==2) {
		if (next.cursor==program.tokens.size() || program.tokens[next.cursor].kind!=9) return false;
		const uint32 duration=program.tokens[next.cursor].value;
		if (uint32(next.timer)>=duration) { next.timer-=float(duration); next.phase=1; ++next.cursor; }
	} else if (next.phase==4 && (next.flags&0x200)) {
		if (next.cursor==program.tokens.size() || program.tokens[next.cursor].kind!=11) return false;
		next.flags&=~0x200U; next.phase=1; next.timer=0; next.shown=0; next.page=++next.cursor;
	}
	state=next; return true;
}
Common::U32String subtitleText(const SubtitleProgram &program,const SubtitleState &state) {
	Common::U32String text;
	if (!state.enabled || state.page>program.tokens.size()) return text;
	uint shown=0;
	for (uint i=state.page;i<program.tokens.size() && shown<state.shown;++i)
		if (program.tokens[i].kind==4) { text+=program.tokens[i].value; ++shown; }
	return text;
}
bool beginSubtitleCaption(const SubtitleProgram &program,SubtitleCaption &caption) {
	SubtitleCaption next;
	if (!beginSubtitle(program,next.text)) return false;
	caption=next; return true;
}
bool advanceSubtitleCaption(const SubtitleProgram &program,float step,SubtitleCaption &caption) {
	if (!validProgram(program) || !(step>=-1000000 && step<=1000000)) return false;
	SubtitleCaption next=caption;
	// The event controller owns the Y/N result. Keep its last page visible
	// until that controller receives an answer; automatic captions still end.
	if (program.choice && !next.text.phase) return true;
	// Original caption 0x510300 / 0x510160, automatic pages, no choices/cuts.
	if (next.phase==0) {
		if (!next.text.phase) next.phase=5;
		else if (next.text.phase==2) next.phase=4;
		else if (next.text.phase==4) next.text.flags|=0x200;
	} else if (next.phase==4) {
		if (!next.text.phase) next.phase=6;
		else if (next.text.phase==1) next.phase=0;
	} else if (next.phase==5) next.phase=6;
	else if (next.phase==6) { next.phase=7; next.visible=false; next.text.enabled=false; }
	else if (next.phase!=7) return false;
	if (next.visible && !advanceSubtitle(program,step,next.text)) return false;
	caption=next; return true;
}
} // namespace HD
} // namespace Reevengi
