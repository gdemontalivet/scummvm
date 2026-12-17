/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/routeactorregistry.h"
namespace Reevengi { namespace HD {
static uint category(const RouteActorRegistryEntry &entry){return (entry.packedCategory>>5)&31;}
static bool validEntry(const RouteActorRegistryEntry &entry){return entry.identity && category(entry)<10 && entry.slot<3 && entry.stateLow3<8;}
static bool validRegistry(const RouteActorRegistry &registry){
 if(!registry.bound || registry.entries.size()>64)return false;
 for(uint c=0;c<10;++c)if(registry.minimumSlot[c]<0 || registry.minimumSlot[c]>2 || registry.maximumSlot[c]<0 || registry.maximumSlot[c]>2)return false;
 for(uint i=0;i<registry.entries.size();++i){
  if(!validEntry(registry.entries[i]))return false;
  for(uint j=0;j<i;++j)if(registry.entries[i].identity==registry.entries[j].identity)return false;
 }
 return true;
}
bool registerRouteActor(RouteActorRegistry &registry,const RouteActorRegistryEntry &entry){
 if(!validRegistry(registry) || !validEntry(entry) || registry.entries.size()==64)return false;
 for(const auto &old:registry.entries)if(old.identity==entry.identity)return false;
 registry.entries.push_back(entry);const uint c=category(entry);
 registry.minimumSlot[c]=MIN(registry.minimumSlot[c],int(entry.slot));registry.maximumSlot[c]=MAX(registry.maximumSlot[c],int(entry.slot));return true;
}
static bool occupied(const RouteActorRegistry &registry,uint cat,uint slot){
 for(const auto &entry:registry.entries)if(category(entry)==cat && entry.slot==slot)return true;return false;
}
bool removeRouteActor(RouteActorRegistry &registry,uint32 identity){
 if(!validRegistry(registry) || !identity)return false;
 for(uint i=0;i<registry.entries.size();++i)if(registry.entries[i].identity==identity){
  const uint c=category(registry.entries[i]),slot=registry.entries[i].slot;registry.entries.remove_at(i);
  if(!occupied(registry,c,slot)){
   const int low=registry.minimumSlot[c],high=registry.maximumSlot[c];registry.minimumSlot[c]=2;registry.maximumSlot[c]=0;
   for(int n=low;n<=high;++n)if(occupied(registry,c,n)){
    registry.minimumSlot[c]=n;
    // Exact4ec35e..378: after decrement, comparison against the original
    // high prevents another iteration. Do not silently repair that loop.
    if(occupied(registry,c,high))registry.maximumSlot[c]=high;
    break;
   }
  }
  return true;
 }
 return false;
}
bool updateRouteActor(RouteActorRegistry &registry,const RouteActorRegistryEntry &entry){
 if(!validRegistry(registry) || !validEntry(entry))return false;
 for(auto &old:registry.entries)if(old.identity==entry.identity){
  if(old.packedCategory!=entry.packedCategory || old.slot!=entry.slot)return false;
  old=entry;return true;
 }
 return false;
}
bool lookupRouteActor(const RouteActorRegistry &registry,uint32 identity,const RouteActorRegistryEntry *&entry){
 if(!validRegistry(registry) || !identity)return false;
 for(const auto &candidate:registry.entries)if(candidate.identity==identity){entry=&candidate;return true;}
 return false;
}
bool enumerateRouteActors(const RouteActorRegistry &registry,int firstCategory,int lastCategory,
 uint32 slotMask,uint32 excludedIdentity,bool forward,Common::Array<uint32> &identities){
 if(!validRegistry(registry))return false;
 Common::Array<uint32> next;const int first=MAX(0,firstCategory),last=MIN(9,lastCategory);
 bool constructorFirst=true;const uint32 masks[]={0xffffffff,2,4};
 for(int cat=first;cat<=last;++cat)for(uint slot=constructorFirst ? registry.minimumSlot[cat]:0;slot<=uint(registry.maximumSlot[cat]);++slot){
  if(!(masks[slot]&slotMask))continue;
  for(uint n=0;n<registry.entries.size();++n){
   const auto &entry=registry.entries[forward ? n:registry.entries.size()-n-1];
   if(category(entry)!=uint(cat) || entry.slot!=slot || entry.identity==excludedIdentity)continue;
   if(constructorFirst || entry.stateLow3==1 || entry.stateLow3==2)next.push_back(entry.identity);
   constructorFirst=false;
  }
 }
 identities=next;return true;
}
} }
