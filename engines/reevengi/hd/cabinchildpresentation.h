/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_CABINCHILDPRESENTATION_H
#define REEVENGI_HD_CABINCHILDPRESENTATION_H
#include "common/array.h"
#include "common/str.h"
#include "math/vector3d.h"
namespace Reevengi { namespace HD {
struct CabinChildLocalTransform {
 float position[4]={},quaternion[4]={0,0,0,1},scale[4]={1,1,1,0};
 uint32 eulerOrder=0; // Original actor38 low16, consumed by78D510.
};
struct CabinChildPresentation {
 uint index=0;                 // Source1684; >=5 aliases profile0.
 uint motionOwnerMode=0;       // Source1004, not actor primary1430.
 float scaleY=0;               // Source1694, from REAL5B6320 frame owner.
 CabinChildLocalTransform local;
};
struct CabinChildAttachmentProfile {
 uint animationId=0;
 Math::Vector3d euler,offset;
};
CabinChildAttachmentProfile cabinChildAttachmentProfile(uint index);
class CabinChildEulerHost {
public:
 virtual ~CabinChildEulerHost(){}
 // Mandatory78D510 boundary: use local.eulerOrder and publish the real
 // source quaternion. A generic XYZ quaternion or recorded bind-pose is not
 // this owner. Failure must not publish external state (caller stages host).
 virtual bool setEuler78D510(CabinChildLocalTransform &local,const Math::Vector3d &euler)=0;
};
// Complete5B6560 local write/call order. Does not own the preceding5B6320
// stochastic-scale/controller update or subsequent source model-clock phases.
// Failure preserves state; callback side effects need a staged host.
bool publishCabinChildLocal(CabinChildPresentation &state,CabinChildEulerHost &host);

// Raw source row-vector matrix: parent actorB0 or physical joint record+10.
// These are CURRENT WORLD joint transforms, not inverse-bind skinning rows.
struct CabinSourceWorldMatrix {float words[16]={};};
struct CabinParentPoseFrame {
 bool modelClockAndHierarchyComplete=false;
 uint64 epoch=0;
 byte animationMap[256]; // Original MOD/model+488 ID→physical-index table.
 CabinSourceWorldMatrix root;
 Common::Array<CabinSourceWorldMatrix> physicalJoints;
 CabinParentPoseFrame(){for(uint i=0;i<256;++i)animationMap[i]=255;}
};
//7F6020 semantics: negative→root; otherwise low8 selector→animationMap;
// FF→root, else actual physical record+10. Epoch/readiness checks are native
// defensive admission; source assumes its real producer completed this phase.
// Invalid native table fails without publishing; never use ID as an index.
bool selectCabinParentWorldMatrix(const CabinParentPoseFrame &frame,uint64 expectedEpoch,int32 selector,
 CabinSourceWorldMatrix &matrix,bool &rootFallback,Common::String &error);
// Resolve all five child anchors and the separate CTC chain actor anchor22
// against ONE fully published parent frame. Does not run chain simulation or
// apply local child transforms;78E180 composition is its own source owner.
bool cabinAttachmentParentPrerequisites(const CabinParentPoseFrame &frame,uint64 expectedEpoch,
 CabinSourceWorldMatrix (&children)[5],CabinSourceWorldMatrix &chain,Common::String &error);
} }
#endif
