/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/filereferences.h"
#include "common/tokenizer.h"
namespace Reevengi { namespace HD {
namespace {
bool number(const Common::String &text,uint &value){
 if(text.empty() || text.size()>10)return false;uint base=10,at=0,out=0;
 if(text.size()>2 && text[0]=='0' && (text[1]=='x' || text[1]=='X')){base=16;at=2;}
 if(at==text.size())return false;
 for(;at<text.size();++at){const char c=text[at];uint digit=c>='0'&&c<='9' ? c-'0':c>='a'&&c<='f' ? c-'a'+10:c>='A'&&c<='F' ? c-'A'+10:16;
  if(digit>=base || out>(~0U-digit)/base)return false;out=out*base+digit;
 }value=out;return true;
}
bool expand(const Common::Array<GameMessage> &messages,const Common::String &label,const CampaignFlags &flags,uint32 gameFlags28,
 Common::Array<Common::String> &stack,Common::String &out){
 if(stack.size()>=16)return false;for(const auto &active:stack)if(active==label)return false;
 const auto *entry=findMessage(messages,label.c_str());if(!entry)return false;
 stack.push_back(label);Common::String next;
 for(uint i=0;i<entry->text.size();++i){
  const auto &text=entry->text;if(text[i]!='<'){next+=text[i];if(next.size()>131072)return false;continue;}
  uint end=i+1;while(end<text.size() && text[end]!='>')++end;if(end==text.size())return false;
  const Common::String command(text.c_str()+i+1,text.c_str()+end);
  if(command.hasPrefix("GM ") || command.hasPrefix("FC ")){
   Common::StringTokenizer tokens(command," \t\r\n");const auto kind=tokens.nextToken();Common::String target;
   if(kind=="GM"){target=tokens.nextToken();if(target.empty() || !tokens.empty())return false;}
   else {
    uint branch,index;const auto rawBranch=tokens.nextToken(),rawIndex=tokens.nextToken(),no=tokens.nextToken(),yes=tokens.nextToken();
    if(!number(rawBranch,branch) || !number(rawIndex,index) || no.empty() || yes.empty() || !tokens.empty())return false;
    const uint bank=branch==1 ? 0:branch==4 ? 1:branch==5 ? 3:branch==6 ? 6:~0U;
    bool condition;
    // 4D7EC5 reads GAME+28 mask0x4: Real Survival, NOT player gender.
    // The other kind7 selector (GAME+5110) is not used by FileMes.
    if(branch==7){if(index!=1 || gameFlags28==~0U)return false;condition=(gameFlags28&4)!=0;}
    else {if(bank==~0U || index>=CampaignFlags::capacity(bank))return false;condition=flags.get(bank,index);}
    target=condition ? yes:no;
   }
   Common::String reference;if(!expand(messages,target,flags,gameFlags28,stack,reference) || next.size()+reference.size()>131072)return false;next+=reference;
  }else next+=text.substr(i,end-i+1);
  i=end;if(next.size()>131072)return false;
 }
 stack.pop_back();out=next;return true;
}
}
bool resolveFileReferences(const Common::Array<GameMessage> &messages,const Common::String &label,const CampaignFlags &flags,Common::String &text,Common::String &error,uint32 gameFlags28){
 Common::String next;Common::Array<Common::String> stack;if(!expand(messages,label,flags,gameFlags28,stack,next)){error="Invalid or unsupported original file reference";return false;}
 text=next;error.clear();return true;
}
bool formatFileText(const Common::String &source,Common::String &text,Common::String &error){
 Common::String next;bool sized=false;
 for(uint i=0;i<source.size();++i){
  if(source[i]!='<'){next+=source[i];continue;}
  uint end=i+1;while(end<source.size() && source[end]!='>')++end;
  if(end==source.size()){error="Unterminated original file tag";return false;}
  const auto tag=source.substr(i+1,end-i-1);
  if(tag=="SIZE 32"){if(sized){error="Nested original file size";return false;}sized=true;}
  else if(tag=="/SIZE"){if(!sized){error="Unmatched original file size";return false;}sized=false;}
  else if(tag=="INDT 1")next+="  ";
  else if(tag.hasPrefix("ICN2 ")){
   const auto icon=tag.substr(5);const char *label=nullptr;
   if(icon=="STATUS")label="[Inventory]";else if(icon=="MAP")label="[Map]";
   else if(icon=="AIM")label="[Aim]";else if(icon=="ATK")label="[Attack]";
   else if(icon=="INVES" || icon=="DECIDE")label="[Action]";
   else if(icon=="MOVE_AL" || icon=="MOVE_CROSS")label="[Move]";
   else if(icon=="TURN")label="[Run]";else if(icon=="PLUSTURN")label="[Quick turn]";
   else if(icon=="SWEP")label="[Defensive item]";
   if(!label){error="Unsupported original file icon";return false;}next+=label;
  }else next+=source.substr(i,end-i+1);
  i=end;
 }
 Common::Array<Common::String> pages;
 if(sized || !messagePages(next,pages)){error="Invalid or unsupported original file layout";return false;}
 text=next;error.clear();return true;
}
uint specimenFileItem(const ProgressState &p){
 if(p.campaign.get(3,482) || p.campaign.get(3,490))return 0;
 if(!p.character)return 208;
 if(p.character!=1)return 0;
 const bool a=p.campaign.get(0,98),b=p.campaign.get(0,99),c=p.campaign.get(0,139),d=p.campaign.get(1,9);
 if(!a)return c ? 208:0;
 return b && !c && !d ? 0:228;
}
} }
