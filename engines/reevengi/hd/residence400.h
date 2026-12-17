/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCE400_H
#define REEVENGI_HD_RESIDENCE400_H
#include "common/scummsys.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
using Residence400Actor=void *;
enum Residence400Operation {
 kR400SupplyCreate,kR400BindItem,kR400CampaignRead,kR400CampaignSet,kR400CampaignClear,
 kR400Factory,kR400ActorCreate,kR400ActorRotate,kR400ActorQueryOr,kR400ActorPost,
 kR400RoomWordRead,kR400RoomWordWrite,kR400EnemyIds,kR400EnemySpawn,kR400BindEnemy,
 kR400RegisterCallback,kR400QueueTask,kR400CameraSet,kR400CurrentCut,
 kR400Item,kR400Enemy,kR400EnemyFlagOr,kR400AevEnabled,kR400AevPointUpdate,
 kR400ContextBit,kR400RemoveEvent,kR400PauseWords,kR400SharedDispatch
};
struct Residence400Call {
 Residence400Operation operation;Residence400Actor actor=nullptr;
 uint32 event=0,a=0,b=0,c=0,d=0,e=0,f=0;Math::Vector3d p;
 explicit Residence400Call(Residence400Operation op):operation(op){}
};
struct Residence400Reply {Residence400Actor actor=nullptr;uint32 a=0;};
class Residence400Host {public:virtual ~Residence400Host(){};virtual bool call(const Residence400Call &,Residence400Reply &)=0;};
struct Residence400Room {bool initialized=false,refused=false;};
struct Residence400Task {uint32 event=0,phase=0;bool initialized=false,removed=false,refused=false;};
bool initializeResidence400(Residence400Room &,Residence400Host *);
bool initializeResidence400Task(uint32 event,Residence400Task &,Residence400Host *);
bool advanceResidence400Task(Residence400Task &,Residence400Host *);
} }
#endif
