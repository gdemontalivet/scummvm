/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinsourcebounds.h"
#include "arc.h"
#include "common/file.h"
#include "common/fs.h"
namespace Reevengi { namespace HD {
bool loadCabinSourceBounds(const Common::Path &game,CabinSourceBounds &out,Common::String &e) {
 Common::File file;ArcIndex arc;CabinSourceBounds next;
 e="Original Cabin bounds archive is missing";
 if(!file.open(Common::FSNode(game.join("nativePC/arc/em/em0a.arc")))||!arc.load(file,e))return false;
 const char *names[]={"model\\em\\em0a\\em0a","model\\em\\em0a\\em0aa","model\\em\\em0a\\em0af"};
 SourceModelBounds *values[]={&next.main,&next.child,&next.chain};
 for(uint n=0;n<3;++n){
  uint found=arc.entries().size();
  for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==names[n]&&arc.entries()[i].type==0x58a15856){
   if(found!=arc.entries().size()){e="Duplicate original Cabin bounds resource";return false;}found=i;
  }
  if(found==arc.entries().size()){e="Missing original Cabin bounds resource";return false;}
  Common::Array<byte> data;
  if(!arc.readEntry(file,found,data,e)||!decodeSourceModelBounds210(data,*values[n],e))return false;
 }
 next.loaded=true;out=next;e.clear();return true;
}
} }
