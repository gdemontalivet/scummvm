/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_CUPBOARD_H
#define REEVENGI_HD_CUPBOARD_H
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
// Original ordinary-zombie primary8/substate1 (0x5f5ac0). Keep its
// per-call blend distinct from the application-normalized motion clock.
struct CupboardState {
	uint primary=8,substate=1,phase=0,parameter=0;
	uint32 flags=0,commonFlags=0;
	uint16 bodyFlags=0;
	float blend=0,clocks[4]={};
	byte weight=0;
};
struct CupboardMotionRequest {
	uint kind=0,primary=0,secondary=0,flags=0,transition=0;
};
bool advanceCupboard(CupboardState &state,float units,bool specialGait,
	uint idle,uint walk,uint secondary,CupboardMotionRequest &request);
struct EnemyActor;
struct EnemyModel;
bool advanceCupboardActor(CupboardState &state,EnemyActor &actor,const EnemyModel &model,
	uint32 elapsed,Math::Vector3d &displacement);
// The source per-triangle query is one-sided. In particular, an authored
// actor entering from behind the cupboard wall must not be pushed back by
// the native ordinary two-sided wall adapter. Floor absence outside the SBC
// keeps the authored height. This controlled entry adapter refuses forward
// wall contact; it does not replace the retail scene sliding/filter driver.
bool cupboardEntryMove(const SceneMesh &mesh,const Math::Vector3d &position,
	const Math::Vector3d &delta,float radius,Math::Vector3d &result);
} }
#endif
