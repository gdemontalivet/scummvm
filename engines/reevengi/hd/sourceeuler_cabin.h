/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef OPENRE_STAGED_SOURCEEULER_CABIN_H
#define OPENRE_STAGED_SOURCEEULER_CABIN_H
#include "sourceeuler.h"
#include "cabinchildpresentation.h"
namespace Reevengi { namespace HD {
// Supplies the real, bounded78D510 owner to the separately staged5B6560 port.
// Never owns78E180 parent-world composition or any model-clock phase.
class CabinPackedEulerHost:public CabinChildEulerHost {
public:
 explicit CabinPackedEulerHost(SourcePackedTrigBackend b):backend(b){}
 bool setEuler78D510(CabinChildLocalTransform &local,const Math::Vector3d &euler)override;
 SourcePackedTrigBackend backend;Common::String error;uint successfulCalls=0;
};
} }
#endif
