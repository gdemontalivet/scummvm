/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinplayerassets.h"
#include "common/file.h"
#include "common/fs.h"
namespace Reevengi { namespace HD { namespace {
bool resource(Common::SeekableReadStream &file,const ArcIndex &arc,const Common::String &name,uint32 type,Common::Array<byte>&out,Common::String&e){uint found=arc.entries().size();for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==name&&arc.entries()[i].type==type){if(found!=arc.entries().size()){e="Duplicate original player resource: "+name;return false;}found=i;}if(found==arc.entries().size()){e="Original player resource absent: "+name;return false;}return arc.readEntry(file,found,out,e);}
bool bank(Common::SeekableReadStream &file,const ArcIndex &arc,const Common::String &suffix,CabinPlayerMotionBank&out,Common::String&e){CabinPlayerMotionBank b;b.resource="motion\\pl\\"+suffix;if(!resource(file,arc,b.resource,0x76820d81,b.sourceLmt,e)||!resource(file,arc,"motseq\\pl\\"+suffix,0x54dc440a,b.sourceMsl,e)||!decodeMotions(b.sourceLmt,b.clips,e)||!decodeMotionChannelResources(b.sourceLmt,b.channels,e)||!decodeEnemySignals(b.sourceMsl,b.signals,e))return false;if(b.clips.empty()||b.clips.size()>256||b.channels.size()!=b.clips.size()||b.signals.empty()){e="Incomplete original player LMT/MSL bank";return false;}for(uint i=0;i<b.clips.size();++i)if(b.channels[i].bound!=(b.clips[i].frames!=0)){e="Player MOT/channel sparse slots disagree";return false;}out=b;return true;}
} // anonymous
const CabinPlayerMotionBank *cabinPlayerBank(const CabinPlayerAssets&a,uint n){return n==0?&a.common:n==1?&a.offset:n==2?&a.weapon:nullptr;}
bool loadCabinPlayerAssets(const Common::Path&game,uint character,uint weapon,CabinPlayerAssets&out,Common::String&e){
 if(character>1||weapon<1||weapon>4){e="Player character/current weapon resource owner unsupported";return false;}
 CabinPlayerAssets a;a.character=character;a.weaponResource=weapon;Common::File f;ArcIndex arc;const Common::String pl=Common::String::format("pl%02u",character),prefix=pl+"\\"+pl;
 if(!f.open(Common::FSNode(game.join("nativePC/arc/pl/"+pl+".arc")))||!arc.load(f,e)){e="Original player ARC unavailable";return false;}
 Common::Array<uint> groups;for(uint i:{0U,10U,30U})groups.push_back(i);
 const Common::String model="model\\pl\\"+prefix;
 if(!resource(f,arc,model,0x58a15856,a.sourceMod,e)||!loadSceneActorModel(f,arc,model,a.body,e,&groups)||!decodeCabinMirrorModel(a.sourceMod,a.rawBind,e)||!bank(f,arc,prefix+"_0cmn",a.common,e)||!bank(f,arc,prefix+"_1ofs",a.offset,e))return false;
 f.close();arc=ArcIndex();const Common::String wep=Common::String::format("wep%u%u",character,weapon);
 if(!f.open(Common::FSNode(game.join("nativePC/arc/wep/"+wep+".arc")))||!arc.load(f,e)){e="Original CURRENT weapon ARC unavailable";return false;}
 if(!bank(f,arc,prefix+Common::String::format("_2w%02u",weapon),a.weapon,e))return false;
 for(uint id:{0U,0x24U,0x42U,0x51U})if(id>=a.common.clips.size()||!a.common.clips[id].frames){e="Required Cabin player common motion absent";return false;}
 if(a.weapon.clips.size()<=6||!a.weapon.clips[6].frames){e="Required CURRENT weapon206 motion absent";return false;}
 if(a.rawBind.bones.size()!=a.body.bones.size()){e="Player raw/sampled skeleton physical namespace differs";return false;}a.loaded=true;out=a;e.clear();return true;
}
} }
