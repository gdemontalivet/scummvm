/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/nativeexecution.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String&e,const char*s){e=s;return false;}
}
bool NativeExecution::unbind754C20(NativeExecutionNode *n,Common::String&e){
 if(!n){e.clear();return true;}
 if(_phaseCount>64)return fail(e,"Execution phase count exceeds the original64 slots");
 const uint64 mask=n->mask20;
 for(uint p=0;p<_phaseCount;++p)if(mask&(uint64(1)<<p)){
  auto &a=_phases[p];for(uint i=0;i<a.size();++i)if(a[i]==n){
   if(_phaseOwns[p]&&!n->callbacks.destroy00(e))return false;
   a.remove_at(i);break;
  }
 }
 n->mask20=0;e.clear();return true;
}
bool NativeExecution::bind754E60(NativeExecutionNode *n,uint64 mask,Common::String&e){
 if(!n||!_phaseCount){e.clear();return true;}
 if(_phaseCount>64)return fail(e,"Execution phase count exceeds the original64 slots");
 if(!unbind754C20(n,e))return false;
 if(!mask&&!n->callbacks.phaseMask18(mask,e))return false;
 n->mask20=mask;uint64 extra=0;if(!n->callbacks.phaseMask1C(extra,e))return false;
 n->mask20|=extra;
 for(uint p=0;p<_phaseCount;++p)if(n->mask20&(uint64(1)<<p))_phases[p].push_back(n);
 e.clear();return true;
}
bool NativeExecution::register753BB0(uint group,NativeExecutionNode *n,uint64 mask,bool &result,Common::String&e){
 result=false;if(!n){e.clear();return true;}
 if(_groupCount>64||group>=_groupCount||_phaseCount>64)return fail(e,"Execution group/phase ownership is outside original64 slots");
 if(n->_manager)return fail(e,"Execution node already belongs to a live group");
 auto &g=_groups[group];if(g.last30)g.last30->_next=n;
 n->_next=nullptr;n->_previous=g.last30;g.last30=n;if(!g.first2C){g.first2C=n;n->_previous=nullptr;}
 n->life.flags0C=(n->life.flags0C&~0x3f8U)|((group&0x7f)<<3);n->_manager=this;
 if(!bind754E60(n,mask,e))return false;result=true;e.clear();return true;
}
bool NativeExecution::detach(NativeExecutionNode &n,Common::String&e){
 const uint group=n.life.executionGroup();
 if(group==127)return true;
 if(group>=_groupCount||n._manager!=this)return fail(e,"Execution unlink lacks its actual linked group");
 auto &g=_groups[group];if(n._previous)n._previous->_next=n._next;else g.first2C=n._next;
 if(n._next)n._next->_previous=n._previous;else g.last30=n._previous;
 n.life.flags0C|=0x3f8;n._next=n._previous=nullptr;n._manager=nullptr;
 return unbind754C20(&n,e);
}
void NativeExecution::releaseRetained(NativeExecutionNode *n){for(uint i=0;i<_retained.size();++i)if(_retained[i].node==n){_retained.remove_at(i);return;}}
bool NativeExecution::registerOwned753BB0(uint group,NativeExecutionNode &n,const Common::SharedPtr<NativeExecutionCallbacks> &owner,uint64 mask,bool &result,Common::String&e){
 result=false;if(!owner||owner.get()!=&n.callbacks||n.linked())return fail(e,"Execution lifetime owner does not own this fresh node");
 Retained r;r.node=&n;r.owner=owner;_retained.push_back(r);
 const bool ok=register753BB0(group,&n,mask,result,e);
 if(!n.linked())releaseRetained(&n);return ok;
}
uint NativeExecution::count754500(uint group)const{
 if(group>=_groupCount||group>=64)return 0;
 uint n=0;for(auto *a=_groups[group].first2C;a;a=a->_next)++n;return n;
}
bool NativeExecution::removeGroup754630(uint group,Common::String&e){
 if(group>=_groupCount||group>=64)return fail(e,"Execution removal group is unavailable");
 // Source reads NEXT after callback here, unlike754730's prefetch.
 for(auto *n=_groups[group].first2C;n;n=n->_next)if(n->life.stateLow3()!=3&&n->life.stateLow3()!=4)if(!n->callbacks.remove3C(e))return false;
 e.clear();return true;
}
bool NativeExecution::updateGroup754730(uint group,float global,uint32 owner,byte pause,Common::String&e){
 if(group>=_groupCount||_groupCount>64||_phaseCount>64)return fail(e,"Execution update group/phase ownership is unavailable");
 if(!owner&&pause){e.clear();return true;}
 auto &g=_groups[group];if(g.flags28&2){e.clear();return true;}
 if(_stepping)return fail(e,"Execution group reentry lacks a source dispatcher owner");
 if(!std::isfinite(global)||!std::isfinite(g.scale34))return fail(e,"Execution source clock is nonfinite");
 const float units=g.scale34*global;const bool batch=(g.flags28&1)!=0;
 const uint64 allowed=allowedD30;Common::Array<NativeExecutionNode*> queued;
 _stepping=true;bool ok=true;
 for(auto *n=g.first2C;n&&ok;){auto *next=n->_next;
  if(!(n->mask20&~allowed)){
   n->units1C=units;const uint state=n->life.stateLow3();
   if(state==1){n->life.flags0C=(n->life.flags0C&0xfffffffaU)|2;ok=n->callbacks.load14(e);}
   else if(state==3){n->life.flags0C=(n->life.flags0C&0xfffffffcU)|4;n=next;continue;}
   else if(state==4){n->life.flags0C&=~7U;ok=detach(*n,e);if(ok)ok=n->callbacks.destroy00(e);if(ok)releaseRetained(n);n=next;continue;}
   if(ok&&n->life.stateLow3()==2&&(n->life.flags0C&0x400)){
    if(batch)queued.push_back(n);else ok=n->callbacks.update20(n->units1C,e);
   }
  }
  n=next;
 }
 // A gathered source callback is not filtered a second time after another
 // actor mutates state. Preserve that distinction from immediate traversal.
 if(ok)for(auto *n:queued)if(!(ok=n->callbacks.update20(n->units1C,e)))break;
 _stepping=false;if(ok)e.clear();return ok;
}
} }
