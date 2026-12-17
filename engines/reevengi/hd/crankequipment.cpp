/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/crankequipment.h"
namespace Reevengi { namespace HD {
struct NativeCrankEquipment::Entry:NativeExecutionCallbacks {
 NativeCrankProp prop;NativeExecutionNode node;
 Entry(CabinNativeLifeRegistry&r,CabinNativeSerial&s,CrankPropPlayerBinding&p,const Common::Path&game,const Math::Vector3d&offset,bool hex,Common::String&e):prop(r,s,p,game,offset,hex,e),node(prop.life,*this){}
 // Actual crank C58F68 virtual18=479C10;1C=7EFB90.
 bool phaseMask18(uint64 &out,Common::String&)override{out=0;return true;}
 bool phaseMask1C(uint64 &out,Common::String&)override{out=0x20;return true;}
 bool load14(Common::String&e)override{return prop.activate(e);}
 bool update20(float units,Common::String&e)override{return prop.update(units,e);}
 bool remove3C(Common::String&e)override{return prop.removeVirtual3C(e);}
 bool destroy00(Common::String&e)override{return prop.releaseExecutionResources(e);}
};
NativeCrankEquipment::~NativeCrankEquipment()=default;
bool NativeCrankEquipment::createCrankProp(CabinPlayerControlState &s,bool hex,CabinPlayerOwnerHandle &handle,bool &created,Common::String &e){
 created=false;
 if(_player.parts110!=s.parts110||_player.queryFF4!=&s.script.queryFF4){e="Crank factory must alias the current player control fields";return false;}
 const auto&o=s.crankOffset1A20;Common::SharedPtr<Entry> entry(new Entry(_registry,_serial,_player,_game,Math::Vector3d(o.x(),o.y(),o.z()),hex,e));
 if(!entry->prop.life.present)return false;
 // Keep even a partially registered node alive if a mandatory owner refuses.
 _entries.push_back(entry);bool registered=false;
 Common::SharedPtr<NativeExecutionCallbacks> retained(entry);
 if(!_execution.registerOwned753BB0(19,entry->node,retained,0,registered,e)||!registered)return false;
 // Source captures FC0/FC4 before awake14 registers identity. Resolution must
// subsequently use the source fallback path when this cached high wordFFFF.
 handle.low=entry->prop.life.handle.low;handle.high=entry->prop.life.handle.high;created=true;e.clear();return true;
}
CabinPlayerOwnedActor *NativeCrankEquipment::resolveCrank(CabinPlayerOwnerHandle h)const{
 CabinNativeHandle key;key.low=h.low;key.high=h.high;const auto found=_registry.resolve4EC610(key);
 if(!found.life||found.life->category()!=6)return nullptr;
 for(const auto&entry:_entries)if(found.life==&entry->prop.life&&found.owner==&entry->prop)return &entry->prop;
 return nullptr;
}
const NativeCrankProp &NativeCrankEquipment::prop(uint i)const{return _entries[i]->prop;}
const NativeExecutionNode &NativeCrankEquipment::node(uint i)const{return _entries[i]->node;}
void NativeCrankEquipment::collectRetired(){for(uint i=_entries.size();i>0;--i)if(!_entries[i-1]->node.linked()&&!_entries[i-1]->prop.life.present)_entries.remove_at(i-1);}
} }
