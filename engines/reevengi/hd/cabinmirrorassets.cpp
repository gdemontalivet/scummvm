/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinmirrorassets.h"
#include "engines/reevengi/hd/arc.h"
#include "common/file.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
bool loadCabinMirrorAssets(const Common::Path &game,CabinMirrorAssets &out,Common::String &e){Common::File file;ArcIndex arc;CabinMirrorAssets next;
 if(!file.open(Common::FSNode(game.join("nativePC/arc/em/em0a.arc")))){e="Cabin mirror original Lisa ARC is absent";return false;}if(!arc.load(file,e))return false;
 const char *paths[]={"model\\em\\em0a\\em0a","model\\em\\em0a\\em0aa"};
 for(uint p=0;p<2;++p){uint found=arc.entries().size();for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==paths[p]&&arc.entries()[i].type==0x58a15856){if(found!=arc.entries().size()){e="Duplicate Cabin original mirror MOD";return false;}found=i;}
 if(found==arc.entries().size()){e=Common::String(paths[p])+": original mirror MOD is absent";return false;}auto &bytes=p?next.sourceChildMod:next.sourceMainMod;if(!arc.readEntry(file,found,bytes,e)||!decodeCabinMirrorModel(bytes,p?next.child:next.main,e))return false;
 }
 if(next.main.bones.size()!=27||next.child.bones.size()!=16){e="Cabin original mirror MOD physical counts differ";return false;}out=next;e.clear();return true;
}
} }
