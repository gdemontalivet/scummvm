/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinposecache.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool snapshotCabinPartPoints5E2E60(const CabinParentPoseFrame &frame,Common::Array<CabinPreviousPartPoint> &parts,Common::String &e){
 if(!frame.modelClockAndHierarchyComplete){e="Cabin previous-part snapshot has no actual cached world owner";return false;}auto next=parts;
 for(auto &part:next){CabinSourceWorldMatrix matrix;bool fallback;if(!selectCabinParentWorldMatrix(frame,frame.epoch,int32(part.selector),matrix,fallback,e))return false;part.position=Math::Vector3d(matrix.words[12],matrix.words[13],matrix.words[14]);}
 parts=next;e.clear();return true;
}
Math::Vector3d cabinPreviousPartPoint5E2550(const Common::Array<CabinPreviousPartPoint> &parts,uint32 selector){for(const auto &part:parts)if(part.selector==selector)return part.position;return Math::Vector3d();}
bool translateCabinCachedWorldJoints(CabinParentPoseFrame &frame,const Math::Vector3d &delta,Common::String&e){
 if(!frame.modelClockAndHierarchyComplete){e="Cabin body translation has no actual cached physical world nodes";return false;}for(uint k=0;k<3;++k)if(!std::isfinite(delta.getData()[k])||fabsf(delta.getData()[k])>=1e10f){e="Cabin body translation is nonfinite/unbounded";return false;}auto next=frame;
 for(auto &matrix:next.physicalJoints){for(uint k=0;k<3;++k){volatile float v=matrix.words[12+k]+delta.getData()[k];if(!std::isfinite(v)||fabsf(v)>=1e12f){e="Cabin cached physical-node translation overflow";return false;}matrix.words[12+k]=v;}matrix.words[15]=1;}
 frame=next;e.clear();return true;
}
} }
