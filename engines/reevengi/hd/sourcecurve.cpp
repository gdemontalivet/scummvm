/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sourcecurve.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
static float add(float a,float b){volatile float v=a+b;return v;}
static float sub(float a,float b){volatile float v=a-b;return v;}
static float mul(float a,float b){volatile float v=a*b;return v;}
static float div(float a,float b){volatile float v=a/b;return v;}
static bool count(const SourceScalarCurve &c,Common::String &e){if(c.offsets.size()>kSourceScalarCurveMaximumKeys){e="Source scalar curve exceeds native key admission";return false;}return true;}
static bool base(const SourceScalarCurve &c,uint32 flag,float &v,Common::String &e){v=byte(flag)?c.base:0.f;if(!std::isfinite(v)){e="Nonfinite consumed source curve base";return false;}return true;}
static int32 cvtt(float v){return v>=2147483648.f||v< -2147483648.f?int32(-2147483647-1):int32(v);}
} // anonymous
bool beginSourceScalarCurve4816D0(SourceScalarCurve &curve,float value,Common::String &error){
 error="Source curve begin requires finite base";if(!std::isfinite(value))return false;
 SourceScalarCurve next;next.base=value;next.offsets.push_back(0.f);curve=next;error.clear();return true;
}
bool appendSourceScalarCurve4815C0(SourceScalarCurve &curve,float increment,int32 &keyIndex,Common::String &error){
 if(!count(curve,error))return false;
 error="Source curve append requires finite increment and native key capacity";
 if(curve.offsets.size()==kSourceScalarCurveMaximumKeys||!std::isfinite(increment))return false;
 const float previous=curve.offsets.empty()?0.f:curve.offsets.back();const float value=add(previous,increment);
 error="Nonfinite source cumulative curve key";if(!std::isfinite(previous)||!std::isfinite(value))return false;
 const int32 index=curve.offsets.size();curve.offsets.push_back(value);keyIndex=index;error.clear();return true;
}
bool valueSourceScalarCurve481630(const SourceScalarCurve &curve,uint32 relativeFlag,float &value,Common::String &error){
 if(!count(curve,error))return false;float offset;if(!base(curve,relativeFlag,offset,error))return false;
 const float result=curve.offsets.empty()?offset:add(offset,curve.offsets.back());
 error="Nonfinite source curve terminal value";if(!std::isfinite(result))return false;
 value=result;error.clear();return true;
}
bool sampleSourceScalarCurve481710(SourceScalarCurve &curve,float delta,uint32 relativeFlag,float &value,Common::String &error){
 if(!count(curve,error))return false;
 error="Source curve sample requires finite clock and delta";if(!std::isfinite(curve.clock)||!std::isfinite(delta))return false;
 const float clock=add(delta,curve.clock);if(!std::isfinite(clock)){error="Nonfinite advanced source curve clock";return false;}
 float offset;if(!base(curve,relativeFlag,offset,error))return false;
 const int32 truncated=cvtt(clock);int32 index=-1;
 if(truncated>=0&&!curve.offsets.empty())index=truncated>=int32(curve.offsets.size())?int32(curve.offsets.size())-1:truncated;
 float result=offset;
 if(index>=0){
  const float a=curve.offsets[index];float sampled=a;
  if(uint32(index)+1<curve.offsets.size()){
   const float b=curve.offsets[index+1],start=float(index),end=float(index+1);
   const float fraction=div(sub(clock,start),sub(end,start));sampled=add(mul(sub(b,a),fraction),a);
  }
  result=add(sampled,offset);
 }
 error="Nonfinite source curve sample";if(!std::isfinite(result))return false;
 curve.clock=clock;curve.complete=int32(curve.offsets.size())<=index+1;value=result;error.clear();return true;
}
} }
