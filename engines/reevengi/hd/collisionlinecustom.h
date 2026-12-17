/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_COLLISIONLINECUSTOM_H
#define REEVENGI_HD_COLLISIONLINECUSTOM_H
#include "engines/reevengi/hd/collisionlineframe.h"
namespace Reevengi { namespace HD {
// Exact geometric payload beginning at original shape+10 (kind20 uses+8). The registration
// owner copies authored values; this layer supplies no model dimensions.
//4 plane(normalXYZ,offset);5 sphere(centerXYZ,radius);6/19 capsule(Axyz,pad,
//Bxyz,pad,radius);7 AABB(minXYZ,pad,maxXYZ);8 OBB(matrix16,halfExtentXYZ);
//11 triangle(Axyz,pad,Bxyz,pad,Cxyz);20 horizontal plane(offset at+8).
// Kind10 requires the original GJK support-shape path and refuses explicitly.
// Other unbound kinds also refuse.
struct CollisionLineCustomShape {
 uint kind=0;
 Common::Array<float> data;
};
struct CollisionLineCustomSelection {
 CollisionLineSelection selected;
 // Source context1b8/1c0/e0/e8. Generic ordering needs the actual prior1b8;
// it cannot be reconstructed from only a selected point/fraction.
 float separation=3.4028234663852886e+38f,travel=0;
 // customScope mirrors source e8: a selected scope is present. Ordinary
 // accepted SBC singleton scopes also set it; accepted height cells clear it.
 bool initialContact=false,customScope=false,travelAssigned=false;
 uint subtriangle=0;
};
// Sourcea4d150/a4d5b0: reset fraction/separation toFLTMAX and hit/e0/e8,
// preserving unwritten raw payload and travel1c0 (travelAssigned=false).
void initializeCollisionLineCustomSelection(CollisionLineCustomSelection &state);
// Sourcea478b0 ordering, including strict equal-positive-fraction rejection
// and deeper zero-fraction overlap replacement.
bool acceptCollisionLineCustom(float priorSeparation,float priorFraction,float separation,float fraction,bool &accepted);
// Source c0b5f0 -> kind-specific line primitive, then fulla4ad50 fold. Uses
// proven73b1a0/739500 sphere/capsule primitives. query is the CURRENT prepared
// scope; fraction divides source travel by endpoint length, not a guessed
// world distance. A valid miss preserves all selection fields; false is an
// unavailable/unsupported kind or invalid geometry, never a clear query.
bool accumulateCollisionLineCustom(const CollisionLineCustomShape &shape,const CollisionPreparedLine &query,
 CollisionLineCustomSelection &state,bool &accepted);
struct CollisionLineHeightGrid {
 uint columns=0,rows=0; // Source header+64/+68: CELLS, vertex pitchcolumns+1.
 float stepX=0,stepZ=0,originX=0,originZ=0;
 Common::Array<float> heights; // Current source resource+84, already in units.
};
struct CollisionLineHeightCell {
 int16 x0=0,z0=0,x1=0,z1=0; // Source cell190..196 signed indices.
 Math::Vector3d normal;
 bool flat=false,planeEnabled=false,diagonal=false; // Source1f/1e/198.
};
struct CollisionPreparedLineHeightCell {
 // 78f690 order: (x0,z0),(x0,z1),(x1,z0),(x1,z1).
 Math::Vector3d corners[4],normal;
 bool flat=false,planeEnabled=false,diagonal=false;
};
// Exact78f690 corner construction from actual resource values. Index bounds
// are validated before reads; source diagonal determines the two triangles.
bool prepareCollisionLineHeightCell(const CollisionLineHeightGrid &grid,const CollisionLineHeightCell &cell,
 CollisionPreparedLineHeightCell &prepared);
// Completea4a380 geometric cell path, includinga4be40/a4b030/a4b2a0 and
//6e7d30 finite-plane test. Both cell paths are front-only in the source,
// independent of ordinary SBC alternate callback choice. Equal fractions
// replace. Copies source side0/1 into subtriangle; separation/travel and
// initialContact retain their prior values, while customScope becomes false.
bool accumulateCollisionLineHeightCell(const CollisionPreparedLineHeightCell &cell,const CollisionPreparedLine &query,
 CollisionLineCustomSelection &state,bool &accepted);
} }
#endif
