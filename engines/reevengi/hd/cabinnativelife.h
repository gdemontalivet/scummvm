/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINNATIVELIFE_H
#define REEVENGI_HD_CABINNATIVELIFE_H
#include "common/array.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
// Original actor identity. These words are FC0/FC4, not persistent enemy IDs,
// renderer aliases, host addresses, or an independently invented generation.
struct CabinNativeHandle {
 uint32 low=0xffffffffU,high=0xffff0000U;
 uint64 token()const{return(uint64(high)<<32)|low;}
};
struct CabinNativeLife {
 CabinNativeHandle handle;
 uint32 flags0C=0,query=0;
 bool present=false,spatialBindingKnown=true,spatialBound=false;
 uint32 spatialFlags10=0;
 byte suppressRegisterFE0=0,registrationFE1=0,registrationFE2=0,deferredRemoveFE4=0;
 uint stateLow3()const{return flags0C&7;}
 uint executionGroup()const{return(flags0C>>3)&0x7f;}
 uint category()const{return(handle.low>>5)&31;}
 uint64 token()const{return handle.token();}
};
// Caller owns ONE global source counter (CC0968). Sharing it across all actual
// source actor constructors is mandatory; this class is not a per-room seed.
struct CabinNativeSerial { uint32 counter=0; };
uint32 cabinNativeNextSerial4EC850(CabinNativeSerial&);
void cabinNativeConstructIdentity5F66C0(CabinNativeSerial&,CabinNativeLife&);
// Constructor-proven bit operation, e.g. weapon6B6101 clear FFFFFC3F,set20.
// A caller must retain the actual derived constructor's clear/set words.
void cabinNativeIdentityBits(CabinNativeLife&,uint32 andWord,uint32 orWord);
void cabinNativeMarkRemovedFlags5356A0(CabinNativeLife&);
struct CabinNativeLifeBinding {
 CabinNativeLife *life=nullptr;void *owner=nullptr;
};
struct CabinNativeLifeNode {
 CabinNativeLifeBinding binding;
 uint32 low=0xffffffffU;uint16 level=0,index=0;
};
// Actual fixed-size 4EB8D0/4EC3A0/4EC610/4EC260 identity manager. Slots are
// address-stable; it is deliberately noncopyable because actors retain handles.
// Thread serialization is supplied by the real calling engine, not simulated
// Win32 critical sections. It does not own/remove model or effect resources.
class CabinNativeLifeRegistry {
public:
 CabinNativeLifeRegistry();
 CabinNativeLifeRegistry(const CabinNativeLifeRegistry&)=delete;
 CabinNativeLifeRegistry&operator=(const CabinNativeLifeRegistry&)=delete;
 bool register4EC3A0(CabinNativeLife&,void *owner,uint32 low,int32 level,bool &sourceResult,Common::String&);
 CabinNativeLifeBinding resolve4EC610(CabinNativeHandle)const;
 bool unregister4EC260(CabinNativeLife&,Common::String&);
 uint freeCount()const{return _free.size();}
 const CabinNativeLifeNode &node(uint index)const{return _nodes[index];}
 const Common::Array<uint> &freeOrder()const{return _free;}
 const Common::Array<uint> &levelOrder(uint category,uint level)const{return _levels[category][level];}
 int categoryMinimum(uint category)const{return _minimum[category];}
 int categoryMaximum(uint category)const{return _maximum[category];}
 uint categoryCount(uint category)const;
 //4EB650/4EC870 snapshot, including the constructor's first-state
 // asymmetry and the real occupied-level history. Bodies remain borrowed.
 bool enumerate4EB650(int first,int last,uint32 mask,uint32 excluded,bool forward,
  Common::Array<CabinNativeLifeBinding>&,Common::String&)const;
private:
 CabinNativeLifeNode _nodes[64];
 Common::Array<uint> _free,_levels[10][3];
 int _minimum[10],_maximum[10];
};
} }
#endif
