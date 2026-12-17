/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISABODYFRAME_H
#define REEVENGI_HD_LISABODYFRAME_H
#include "engines/reevengi/hd/yawnactor.h"
#include "common/str.h"
namespace Reevengi { namespace HD {
// Actual681410 root/body block68144C..681598, after culling/model-buffer
// preparation and BEFORE virtual90. This is not the complete dispatcher.
struct LisaRootFrameFields {
 Math::Vector3d position,home10C0,previous10B0,displacement10D0;
 uint32 flags1440=0;
};
class LisaRootFrameHost {
public:
 virtual ~LisaRootFrameHost(){}
 virtual bool cacheOnlyMove681070(const Math::Vector3d &,Common::String &)=0;
 virtual bool refreshCenters4741B0(Common::String &)=0;
 virtual void rootCenter1140(const Math::Vector3d &)=0;
};
//6811C0 accumulates without moving root/bones, clocks or visibility.
bool accumulateLisaDisplacement6811C0(Math::Vector3d &,const Math::Vector3d &,Common::String &);
bool prepareLisaRootFields681410(LisaRootFrameFields &,LisaRootFrameHost &,Common::String &);
 //681390: one-shot1440bit10, else strict squared XYZ change from10B0.
bool sourceLisaMoved681390(const Math::Vector3d&,const Math::Vector3d&,uint32&,bool&,Common::String&);
class LisaMotionAnchorHost:public YawnActorBaseHost {
public:
 virtual bool moveAnchor681070(const Math::Vector3d &,Common::String &)=0;
};
//572BC0 AFTER681BE0 has published the current skeletal pose.1500bit0
//pins selected1504/1508's current mapped bone XZ to cached1510/1520.
//The movement uses681070; bit10 requests the following98 ground pass.
//Bit1 clears ALL1500 only inside the bit0 branch, even on missing mapping
//or rejected distance. No root fallback, Y correction, clock or resampling.
bool finishLisaMotionAnchor572BC0(const YawnActorBaseState &,uint32 &parameter1500,
 uint32 &flags1440,LisaMotionAnchorHost &,Common::String &);
struct LisaBodyCommonFrame {
 YawnActorBaseState base;
 Math::Vector3d position;
 float distanceSquared1584=0,distance1588=0,timer13E0=0,units=1;
};
class LisaBodyCommonHost:public YawnActorBaseHost {
public:
 virtual bool playerPosition(bool &present,Math::Vector3d &)=0;
};
//5B3390->46FAB0 current30/34,targets44/48 and update count4C.
//The independent body40 extent is50;node38 upperheight120 is not this extent.
YawnBodyDimensions sourceLisaInitializedBodyDimensions();
//681B60 exact strict0<timer<18000 gate. Does not count model clocks.
bool advanceSourceBodyTimer(float &timer,float units);
//Actual Lisa5E2A40: real572730(B0=47ED70 no-op,462C70 no-op,two
//selected cached bones),then actual optionalplayer1584/1588,then681B60,
//then source virtualCC=462C70 no-op. Body dimension interpolation46FCD0
//belongs to later98/681410 and is deliberately not advanced here.
bool advanceLisaBodyCommonFrame(LisaBodyCommonFrame &,LisaBodyCommonHost &,
 Common::String &error);
} }
#endif
