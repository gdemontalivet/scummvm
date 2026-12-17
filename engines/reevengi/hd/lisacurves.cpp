/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/lisacurves.h"
namespace Reevengi { namespace HD {
bool dispatchLisaCurveCall(LisaCurveBank &bank,const LisaActorCall &call,LisaActorReply &reply,Common::String &error){
 uint address=0;
 switch(call.operation){
 case kLisaCurveBegin:address=0x4816d0;break;
 case kLisaCurveAppend:address=0x4815c0;break;
 case kLisaCurveValue:address=0x481630;break;
 case kLisaCurveSample:address=0x481710;break;
 default:error="Unbound Lisa curve operation";return false;
 }
 if(call.a>=3 || call.sourceAddress!=address){error="Lisa curve bank/address differs from its source owner";return false;}
 auto &curve=bank.axis[call.a];
 switch(call.operation){
 case kLisaCurveBegin:return beginSourceScalarCurve4816D0(curve,call.x,error);
 case kLisaCurveAppend:{int32 index=0;if(!appendSourceScalarCurve4815C0(curve,call.x,index,error))return false;reply.a=uint32(index);return true;}
 case kLisaCurveValue:{float value=0;if(!valueSourceScalarCurve481630(curve,call.b,value,error))return false;reply.x=value;return true;}
 case kLisaCurveSample:{float value=0;if(!sampleSourceScalarCurve481710(curve,call.x,call.b,value,error))return false;reply.x=value;return true;}
 default:return false;
 }
}
} }
