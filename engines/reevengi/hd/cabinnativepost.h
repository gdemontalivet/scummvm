/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINNATIVEPOST_H
#define REEVENGI_HD_CABINNATIVEPOST_H
#include "cabinnativelife.h"
namespace Reevengi { namespace HD {
class CabinNativeRemovalHost {
public:
 virtual ~CabinNativeRemovalHost(){}
 //Actual5356A0 linked FB4: known absence, or virtual3C THEN clear pointer.
 //This is not blanket resource destruction; its concrete owner is required.
 virtual bool removeLinkedFB4(Common::String&)=0;
};
class CabinNativeDeferredRemovalHost {
public:
 virtual ~CabinNativeDeferredRemovalHost(){}
 //Actual actor virtual3C, e.g. main5B4020. A partial cleanup is insufficient.
 virtual bool removeVirtual3C(Common::String&)=0;
};
//Full5F6880 ->5356A0 with explicit linked-object owner. Does not destroy
//the actor object or clear FE4/pending post lists, nor invent present=false.
bool removeCabinNative5F6880(CabinNativeLife&,CabinNativeLifeRegistry*,CabinNativeRemovalHost&,Common::String&);
//Actual5F68F0; preserves pending byte after invoking the real virtual3C.
bool runCabinNativeDeferredRemoval5F68F0(const CabinNativeLife&,CabinNativeDeferredRemovalHost&,Common::String&);
} }
#endif
