/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinnativepost.h"
namespace Reevengi { namespace HD {
bool removeCabinNative5F6880(CabinNativeLife&life,CabinNativeLifeRegistry*registry,CabinNativeRemovalHost&host,Common::String&e){
 if(!(life.flags0C&0x2000)&&registry&&(life.handle.high>>16)!=0xffff){
  if(!registry->unregister4EC260(life,e))return false;
  life.handle.high|=0xffff0000U;
 }
 if(!host.removeLinkedFB4(e))return false;
 cabinNativeMarkRemovedFlags5356A0(life);e.clear();return true;
}
bool runCabinNativeDeferredRemoval5F68F0(const CabinNativeLife&life,CabinNativeDeferredRemovalHost&host,Common::String&e){
 if(life.deferredRemoveFE4)return host.removeVirtual3C(e);e.clear();return true;
}
} }
