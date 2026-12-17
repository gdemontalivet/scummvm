/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_NATIVEEXECUTION_H
#define REEVENGI_HD_NATIVEEXECUTION_H
#include "engines/reevengi/hd/cabinnativelife.h"
#include "common/ptr.h"
namespace Reevengi { namespace HD {
struct NativeExecutionNode;
class NativeExecutionCallbacks {
public:
 virtual ~NativeExecutionCallbacks(){}
 virtual bool phaseMask18(uint64 &,Common::String &)=0;
 virtual bool phaseMask1C(uint64 &,Common::String &)=0;
 virtual bool load14(Common::String &)=0;
 virtual bool update20(float units,Common::String &)=0;
 virtual bool remove3C(Common::String &)=0;
 // Source deleting virtual00(1). Storage must survive any already gathered
 // native callback until the owning dispatcher releases it; no implicit delete.
 virtual bool destroy00(Common::String &)=0;
};
class NativeExecution;
struct NativeExecutionNode {
 CabinNativeLife &life;NativeExecutionCallbacks &callbacks;
 float units1C=0;uint64 mask20=0;
 NativeExecutionNode(CabinNativeLife &l,NativeExecutionCallbacks &c):life(l),callbacks(c){}
 NativeExecutionNode(const NativeExecutionNode&)=delete;
 NativeExecutionNode&operator=(const NativeExecutionNode&)=delete;
 bool linked()const{return _manager!=nullptr;}
 NativeExecutionNode *next14()const{return _next;}
 NativeExecutionNode *previous18()const{return _previous;}
private:
 friend class NativeExecution;
 NativeExecution *_manager=nullptr;NativeExecutionNode *_next=nullptr,*_previous=nullptr;
};
struct NativeExecutionGroup {
 uint32 flags28=0x1fd;float scale34=1;
 NativeExecutionNode *first2C=nullptr,*last30=nullptr;
};
// Serial engine realization of753BB0/754E60/754C20 and754730. Bit0 batches
// update20 callbacks until after the group scan, retaining source prefetched
// next links and load-before-update ordering. This is not worker-thread parity,
// rendering7540C0, second-pass7549C0 or the complete application dispatcher.
// Caller supplies actual global60/64/68 clock fields and source maskD30/D34.
// Actor storage/lifetimes, identity registration and callback bodies remain
// concrete mandatory owners. No successful lifecycle/model defaults exist.
class NativeExecution {
 NativeExecutionGroup _groups[64];
 Common::Array<NativeExecutionNode*> _phases[64];
 bool _phaseOwns[64]={};uint _groupCount,_phaseCount;
 struct Retained {NativeExecutionNode *node;Common::SharedPtr<NativeExecutionCallbacks> owner;};
 Common::Array<Retained> _retained;
 bool _stepping=false;
 bool detach(NativeExecutionNode &,Common::String &);
 void releaseRetained(NativeExecutionNode *);
public:
 uint64 allowedD30=~uint64(0);
 NativeExecution(uint groups,uint phases):_groupCount(groups),_phaseCount(phases){}
 NativeExecution(const NativeExecution&)=delete;
 NativeExecution&operator=(const NativeExecution&)=delete;
 bool register753BB0(uint,NativeExecutionNode *,uint64,bool &sourceResult,Common::String &);
 // Native storage retention for heap actors. Source deleting virtual00 releases
// the final scheduler reference after its callback returns, never on equipment
// selection/owner destruction. The supplied owner must own this exact node.
 bool registerOwned753BB0(uint,NativeExecutionNode &,const Common::SharedPtr<NativeExecutionCallbacks> &,uint64,bool &sourceResult,Common::String &);
 bool bind754E60(NativeExecutionNode *,uint64,Common::String &);
 bool unbind754C20(NativeExecutionNode *,Common::String &);
 bool removeGroup754630(uint,Common::String &);
 bool updateGroup754730(uint,float global68,uint32 owner60,byte pause64,Common::String &);
 uint count754500(uint)const;
 NativeExecutionGroup &group(uint i){return _groups[i];}
 const NativeExecutionGroup &group(uint i)const{return _groups[i];}
 const Common::Array<NativeExecutionNode*> &phase(uint i)const{return _phases[i];}
 // Actual array63C owner bit; ordinarily constructor0. Owned arrays issue
// their own deleting callback while unlinking, before group destruction.
 void phaseOwns(uint i,bool b){_phaseOwns[i]=b;}
};
} }
#endif
