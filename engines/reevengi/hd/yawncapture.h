/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_YAWNCAPTURE_H
#define REEVENGI_HD_YAWNCAPTURE_H
#include "engines/reevengi/hd/beecapture.h"
namespace Reevengi { namespace HD {
// Additional PLAYER fields read/written by504BA0/5036C0. Existing BeeCaptureActor
// retains the actual1490 link, identities, busy/query/controller/model fields.
struct YawnPlayerCaptureState {
 int32 health13BC=0;
 uint32 parameter14D8=0,statusOn14DC=0,statusOff14E0=0; //14D4 already capture.phase44.
};
struct YawnCaptureNotificationFields {
 uint32 parameter48=0,statusOn4C=0,statusOff50=0;
};
struct YawnCaptureAnchorResult {
 Math::Vector3d position;
 bool positionChanged=false,headingChanged=false;
 float rawHeading=0,heading=0;
};
//504BA0 numeric anchor block. CURRENT physical Euler is required; if flags10
// selects bone0 Euler, its actual6C41F0 result must also be supplied. Output
// rawHeading is the first78DF50 argument; heading is the following499110
// normalized value. The scene owns both physical setter calls/pose lifetime.
bool yawnCaptureAnchor(const BeeCaptureLink &link,const Math::Vector3d &physicalEuler,
 const Math::Vector3d *bone0Euler,const Math::Vector3d &position,float heading,YawnCaptureAnchorResult &result);
enum YawnCaptureOperation {
 kYawnCaptureAssignMotion=0x680fb0,kYawnCaptureMotionFinished=0x487290,
 kYawnCaptureRumble=0x5723c0,kYawnCaptureBodyClear=0x46fd40,
 kYawnCaptureBodyPair=0x46f9a0,kYawnCaptureOtherClear=0x46fd20,
 kYawnCaptureOtherPair=0x46f980,kYawnCaptureParameter=0xffff00c0,
 kYawnCaptureStatus=0x4fbba0
};
struct YawnCaptureCall {
 YawnCaptureOperation operation;uint32 a=0,b=0,c=0,d=0;
 explicit YawnCaptureCall(YawnCaptureOperation value):operation(value){}
};
struct YawnCaptureReply {uint32 value=0;};
class YawnCaptureHost:public BeeCaptureOwner {
public:
 //504BA0 anchor block, only called after its actual one-shot bit800 is
 // consumed and capturer identity resolves. It must honor requestflags4
 // (skipposition),2(skipyaw),10(bone0Euler instead of physicalEuler), origin,
 // localoffset and yaw+PI normalization using CURRENT source transforms.
 // Source owner refusal is false; no yaw-only/bone default is supplied.
 virtual bool anchor(BeeCaptureActor &player,const BeeCaptureActor &capturer)=0;
 // AssignMotion:a350,b0,c10,d5. Finished returns487290 result. Rumble:a16.
 // BodyPair/OtherPair:aFC0,bFC4. Parameter:a14D8. Status:aMask,bEnabled.
 // Cleanup/query/gameflag remain existing BeeCaptureOwner operations.
 virtual bool captureCall(BeeCaptureActor &player,const YawnCaptureCall &call,YawnCaptureReply &reply)=0;
};
// Literal571B70 request from Yawn attack7: profile19, offset(0,0,174.2),
// yaw0,flags1. Existing5047A0 accept and4E4CF0 release are reused unchanged.
bool requestYawnPlayerCapture(BeeCaptureActor &yawn,BeeCaptureActor &player,
 BeeCaptureManager &manager,BeeCaptureOwner &owner,bool &accepted);
// Source4E5320/4E52E0 link notification publication. Call in actual enemy
// post-body phase. It transfers only source pending bits, never captures,
// damages, poisons or resolves a fake actor. Supports attack19's anchorbit.
bool publishYawnCaptureLink(BeeCaptureActor &yawn,YawnCaptureNotificationFields &fields,
 BeeCaptureActor &player,YawnPlayerCaptureState &state,BeeCaptureOwner &owner);
// Actual5036C0 fatal profile19 leaf: no poison, mash or time advancement.
bool advanceYawnPlayerCapture19(BeeCaptureActor &player,YawnPlayerCaptureState &state,YawnCaptureHost &host);
// Full504BA0 notification order followed by the selected profile19 leaf.
// Pausing belongs to the caller: withhold this update and model clocks.
bool advanceYawnPlayerCapture(BeeCaptureActor &player,YawnPlayerCaptureState &state,YawnCaptureHost &host);
} }
#endif
