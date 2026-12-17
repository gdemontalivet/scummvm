/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinnativelife.h"
#include "routeactorregistry.h"
namespace Reevengi { namespace HD {
uint32 cabinNativeNextSerial4EC850(CabinNativeSerial &s){
 uint32 old=s.counter;s.counter=old+1;return((old+1)&0x1fffffU)+0x200000U;
}
void cabinNativeConstructIdentity5F66C0(CabinNativeSerial &s,CabinNativeLife &a){
 // Base identity is copied from the original CC098C/CC0990 constants first.
 a.handle.low=0xffffffffU;a.handle.high=0xffff0000U;
 a.handle.high&=0xffff0000U;
 a.handle.low=(a.handle.low&0x3e0U)|(cabinNativeNextSerial4EC850(s)<<10);
 a.suppressRegisterFE0=0;a.deferredRemoveFE4=0;
}
void cabinNativeIdentityBits(CabinNativeLife &a,uint32 mask,uint32 set){a.handle.low=(a.handle.low&mask)|set;}
void cabinNativeMarkRemovedFlags5356A0(CabinNativeLife &a){
 if(!(a.flags0C&0x2000U)&&(a.stateLow3()==1||a.stateLow3()==2))a.flags0C=(a.flags0C&~4U)|3U;
}
CabinNativeLifeRegistry::CabinNativeLifeRegistry(){
 for(uint c=0;c<10;++c){_minimum[c]=2;_maximum[c]=0;}
 for(uint i=0;i<64;++i){_nodes[i].index=i;_free.push_back(i);}
}
uint CabinNativeLifeRegistry::categoryCount(uint c)const{
 return _levels[c][0].size()+_levels[c][1].size()+_levels[c][2].size();
}
bool CabinNativeLifeRegistry::enumerate4EB650(int first,int last,uint32 mask,uint32 excluded,bool forward,Common::Array<CabinNativeLifeBinding>&out,Common::String&e)const{
 RouteActorRegistry snapshot;snapshot.bound=true;
 for(uint c=0;c<10;++c){
  for(uint level=0;level<3;++level)for(uint index:_levels[c][level]){
   const auto &n=_nodes[index];if(!n.binding.life||!n.binding.owner){e="Native actor enumeration has an unbound registration";return false;}
   RouteActorRegistryEntry entry;entry.identity=n.low;entry.packedCategory=n.low;entry.slot=level;
   entry.stateLow3=n.binding.life->stateLow3();entry.queryFlags=n.binding.life->query;
   if(!registerRouteActor(snapshot,entry)){e="Native actor enumeration snapshot refused";return false;}
  }
  snapshot.minimumSlot[c]=_minimum[c];snapshot.maximumSlot[c]=_maximum[c];
 }
 Common::Array<uint32> ids;if(!enumerateRouteActors(snapshot,first,last,mask,excluded,forward,ids)){e="Native actor enumeration order refused";return false;}
 Common::Array<CabinNativeLifeBinding> next;
 for(uint32 id:ids){bool found=false;for(const auto &n:_nodes)if(n.binding.life&&n.low==id){next.push_back(n.binding);found=true;break;}
  if(!found){e="Native actor enumeration lost a retained owner";return false;}
 }
 out=next;e.clear();return true;
}
bool CabinNativeLifeRegistry::register4EC3A0(CabinNativeLife &a,void *owner,uint32 low,int32 level,bool &result,Common::String &error){
 result=false;uint category=(low>>5)&31;
 // Negative source levels index before the manager's level array; the native
 // owner refuses that invalid input instead of reproducing memory corruption.
 if(level<0){error="4EC3A0 negative level is outside the source manager storage";return false;}
 if(category>=10||level>=3||_free.empty())return true; // Literal source false.
 for(uint i=0;i<64;++i)if(_nodes[i].binding.life==&a){error="4EC3A0 duplicate actor registration";return false;}
 if(!a.present||!owner){error="4EC3A0 requires the actual retained actor and owner";return false;}
 uint index=_free[0];_free.remove_at(0);CabinNativeLifeNode &n=_nodes[index];
 n.binding.life=&a;n.binding.owner=owner;n.low=low;n.level=(uint16)level;
 _levels[category][level].push_back(index);
 if(level<_minimum[category])_minimum[category]=level;
 if(level>_maximum[category])_maximum[category]=level;
 a.handle.low=low;a.handle.high=(index<<16)|(uint16)level;result=true;return true;
}
CabinNativeLifeBinding CabinNativeLifeRegistry::resolve4EC610(CabinNativeHandle h)const{
 uint index=h.high>>16;
 if(index<64){const CabinNativeLifeNode &n=_nodes[index];
  if(n.binding.life&&(n.binding.life->stateLow3()==1||n.binding.life->stateLow3()==2)&&n.low==h.low)return n.binding;
 }
 uint c=(h.low>>5)&31;if(c>=10)return CabinNativeLifeBinding();
 for(uint l=0;l<3;++l)for(uint j=0;j<_levels[c][l].size();++j){
  const CabinNativeLifeNode &n=_nodes[_levels[c][l][j]];
  if(((n.low^h.low)&0xfffffc00U)==0){
   if(n.binding.life->stateLow3()==1||n.binding.life->stateLow3()==2)return n.binding;
   return CabinNativeLifeBinding();
  }
 }
 return CabinNativeLifeBinding();
}
bool CabinNativeLifeRegistry::unregister4EC260(CabinNativeLife &a,Common::String &error){
 uint index=a.handle.high>>16;
 if(index>=64){error="4EC260 requires an actual registered slot index";return false;}
 CabinNativeLifeNode &n=_nodes[index];
 if(n.binding.life!=&a)return true; // Original pointer mismatch: no change.
 uint c=a.category(),l=a.handle.high&0xffff;
 if(c>=10||l>=3)return true;
 Common::Array<uint> &order=_levels[c][l];uint at=0;
 while(at<order.size()&&order[at]!=index)++at;
 if(at==order.size()){error="4EC260 actor identity no longer matches its source bucket";return false;}
 order.remove_at(at);n.binding=CabinNativeLifeBinding();n.low=0xffffffffU;
 // Original recycle retains the node's level/index high word. The actor's
 // FC6 invalidation belongs to its caller5F6880/5F6750, not this manager.
 _free.push_back(index);
 if(order.empty()){
  int oldMin=_minimum[c],oldMax=_maximum[c];_minimum[c]=2;_maximum[c]=0;
  for(int k=oldMin;k<=oldMax;++k)if(!_levels[c][k].empty()){
   _minimum[c]=k;
   // Preserve literal 4EC36F..374: after testing oldMax once its decrement
   // is compared against oldMax, not oldMin. Do not "repair" this source.
   if(!_levels[c][oldMax].empty())_maximum[c]=oldMax;
   break;
  }
 }
 return true;
}
} }
