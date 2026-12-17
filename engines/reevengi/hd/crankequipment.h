/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CRANKEQUIPMENT_H
#define REEVENGI_HD_CRANKEQUIPMENT_H
#include "engines/reevengi/hd/crankprop.h"
#include "engines/reevengi/hd/nativeexecution.h"
#include "common/ptr.h"
namespace Reevengi { namespace HD {
// Successful6A4C50 modes2/3 factory owner. Keeps actual props and execution
// links alive through source3->4->unlink/deleting callback. It shares the real
// global identity/serial/execution owners; no per-use or per-room manager reset.
// Player/weapon creation, part publication, normal reset/IK and world physics
// remain separate mandatory owners of CabinPlayerControlHost.
class NativeCrankEquipment {
 struct Entry;
 CabinNativeLifeRegistry &_registry;CabinNativeSerial &_serial;
 NativeExecution &_execution;CrankPropPlayerBinding &_player;Common::Path _game;
 Common::Array<Common::SharedPtr<Entry>> _entries;
public:
 NativeCrankEquipment(CabinNativeLifeRegistry &r,CabinNativeSerial &s,NativeExecution &x,CrankPropPlayerBinding &p,const Common::Path &game):_registry(r),_serial(s),_execution(x),_player(p),_game(game){}
 NativeCrankEquipment(const NativeCrankEquipment&)=delete;
 NativeCrankEquipment&operator=(const NativeCrankEquipment&)=delete;
 ~NativeCrankEquipment();
 bool createCrankProp(CabinPlayerControlState &,bool hex,CabinPlayerOwnerHandle &,bool &created,Common::String &);
 // Only this owner's real registered class6 props. Caller resolves other
// actual weapon classes with their own native actor view, not a guessed cast.
 CabinPlayerOwnedActor *resolveCrank(CabinPlayerOwnerHandle)const;
 uint size()const{return _entries.size();}
 const NativeCrankProp &prop(uint i)const;
 const NativeExecutionNode &node(uint i)const;
 void collectRetired();
};
} }
#endif
