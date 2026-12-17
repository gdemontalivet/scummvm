/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CORPSEMEMORY_H
#define REEVENGI_HD_CORPSEMEMORY_H
#include "common/array.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
struct CampaignRandom;
// Original4EADB0's32-byte record, plus its explicit native global identity.
struct CorpseMemory {
 uint id=1024;
 Math::Vector3d position;
 float yaw=0;
 uint subtype=0,flags=0;
 float deadline=0;
};
struct CorpseManager {
 float clock=0;
 uint rank=3;
 Common::Array<CorpseMemory> records;
};
const CorpseMemory *findCorpse(const CorpseManager &manager,uint id);
bool validCorpseManager(const CorpseManager &manager);
// Source4EA3A0:0 ordinary corpse,1 Crimson recreation,2 permanent omission.
uint corpseRestoreKind(const CorpseMemory &record,float clock,bool enabled);
float corpseDelay(uint rank,uint word);
void corpseMilestone(CorpseManager &manager,uint item);
bool armCorpse(CorpseManager &manager,uint id,const Math::Vector3d &position,float yaw,
 uint subtype,uint flags,bool positionGuard,CampaignRandom &random);
void refreshCorpse(CorpseManager &manager,uint id,const Math::Vector3d &position,float yaw,uint flags);
void finishCorpse(CorpseManager &manager,uint id);
} }
#endif
