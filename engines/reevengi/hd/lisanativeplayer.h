/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISANATIVEPLAYER_H
#define REEVENGI_HD_LISANATIVEPLAYER_H
#include "cabinnativelife.h"
#include "actorcapturelink.h"
#include "lisaplayerhit.h"
#include "playerhitingress.h"
#include "sourceeuler.h"
#include "cabinchildpresentation.h"
#include "common/ptr.h"
#include "common/array.h"
namespace Reevengi { namespace HD {
// Borrowed by source LisaActorState. The Engine retains these immutable
// identities for the room, including retired player generations. All actual
// Lisa actors see the same current reference; never substitute Engine*.
struct LisaNativePlayerReference {
 const CabinNativeHandle identity;
 explicit LisaNativePlayerReference(CabinNativeHandle h):identity(h){}
};
// Transient aliases/queue for the CURRENT Engine player. ProgressState remains
// the sole persistent HP/inventory/status authority. Never serialize handles.
//Represented family3/4 payload in the SENDER's1464 list, not a player-owned inbox.
struct LisaNativePlayerPacket {
 uint family=0;CabinNativeHandle target;
 PlayerDirectDamagePacket direct;PlayerHitIngressPacket contact;
};
struct LisaNativePlayer {
 CabinNativeLife life;ActorCaptureFields captureFields;
 // Published by the current native controller, never recomputed by69D990.
 // Bind/restore starts unknown until that actual lifetime executes a producer.
 uint32 playerState1A40=0;bool playerState1A40Known=false;
 // Exact current controller words, published by the SAME producer as1A40.
 // Retaining them avoids inferring an action from a derived classification.
 uint32 primary1430=0,action1434=0,phase1438=0,parameter143C=0;bool controllerKnown=false;
 uint32 character1580=0; //Actual698923/698C33 ->4FBB90 constructor0/1.
 // Actual start of the preceding eligible native gameplay step, not a
 // second motion clock or a predicted/reconstructed position.
 Math::Vector3d previousPosition;
 PlayerHitIngressState ingress;
 // CURRENT player4FBBD0 motion-source words, not another model clock.
 uint32 motionSource15EC=0,motionSource15F0=0,motionSource15F4=0;
 uint queuedDirect=0,queuedContact=0,receivedDirect=0,receivedContact=0;
 //69F9xx ->46FAB0 uses actual1894/189C=30/20 and height170.
 float radius1114=20,height1118=170;uint16 rootBone111C=1;
 // The remaining69F960/46FAB0 root-node fields. Contact radius1120
 // and movement radius1110 are separate; peers use lower1114.
 float radius1110=30;uint16 rootFlags111E=1;
 Math::Vector3d rootOffset1100=Math::Vector3d(0,-100,0);
 Math::Vector3d rootCenter1140;bool rootCenterKnown=false;
 Math::Vector3d home10C0;uint32 bodyFlags1440=0;
 // Actual normal-model B0 publication, distinct from current actor40 and
 // current physical-node681070 translations. No independent model clock.
 Common::SharedPtr<CabinParentPoseFrame> normalPhysical;
 Math::Vector4d normalRotation;uint64 normalWorldRevision=0;
 uint32 deferredFlags153C=0;float deferredYaw1C48=0;
 uint32 pairContact11B0=0,pairLow11B4=0xffffffffU,pairHigh11B8=0xffff0000U;
 CabinNativeHandle attached1130;
};
} }
#endif
