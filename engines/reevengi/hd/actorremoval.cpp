/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "actorremoval.h"
namespace Reevengi { namespace HD {
bool removeActorCommon5E26B0(ActorRemovalFields&fields,ActorRemovalHost&host,Common::String&e){
 bool anyEffect=false;for(const auto&h:fields.effects1610)anyEffect|=!h.invalid();
 //With all source-invalid handles the null/present-manager branches are
 //identical; no unavailable global manager needs to be guessed.
 if(anyEffect){bool manager=false;if(!host.effectManager(manager,e))return false;if(manager)for(auto&h:fields.effects1610)if(!h.invalid()){if(!host.removeEffect(h,e))return false;h=SourceEffectHandle();}}
 if(!host.remove1570(e)||!host.remove1574(e))return false;
 bool manager=false;if(!host.actorManager(manager,e))return false;
 if(manager)for(auto&h:fields.actors1558){bool found=false;if(!host.removeActor(h,found,e))return false;h=CabinNativeHandle();}
 return host.removeBase681400(e);
}
bool removeLisaMain5B4020(ActorRemovalFields&fields,CabinNativeHandle&chain,LisaMainRemovalHost&host,Common::String&e){
 if(!removeActorCommon5E26B0(fields,host,e))return false;
 bool manager=false;if(!host.actorManager(manager,e))return false;
 if(manager){bool found=false;if(!host.removeActor(chain,found,e))return false;if(found)chain=CabinNativeHandle();}
 for(uint i=0;i<5;++i)if(!host.removePointer17C8(i,e))return false;
 e.clear();return true;
}
} }
