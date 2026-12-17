/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawnclearance.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float product(float a,float b){volatile float v=a*b;return v;}
static float normalized(float value){
 const float pi=3.1415927410125732f,twoPi=6.2831854820251465f;
 float result=value-product(float(int(product(value,.15915493667125702f))),twoPi);
 if(value<0)result+=twoPi;if(result>pi)result-=twoPi;return result;
}
static float relative(float first,float second){
 const float pi=3.1415927410125732f,twoPi=6.2831854820251465f;
 float result=second-first;if(result<0)result+=twoPi;
 if(result<pi)return MIN(result,pi);result-=twoPi;return pi> -result ? result:-pi;
}
// Sourcec00920/c02050 polynomial and scalar rounding, also used by the
// separately proven contact VFX direction. Do not substitute libc sin/cos.
static float packedSine(float value){
 const float scaled=product(value,.31830987334251404f),base=floorf(scaled),fraction=scaled-base;
 int whole=int(base);if(fraction>.5f || (fraction==.5f && (whole&1)))++whole;
 const float count=float(whole);float reduced=value-product(count,3.140625f);
 reduced-=product(count,.0009675025939941406f);reduced-=product(count,1.5099067240953445e-07f);
 const float precise=reduced-product(count,5.126688136514179e-12f),square=product(reduced,reduced);
 float result=product(2.6079999315697933e-06f,square)-.0001981069945031777f;
 result=product(result,square)+.008333074860274792f;result=product(result,square)-.16666658222675323f;
 result=product(product(result,square),precise)+precise;return (whole&1) ? -result:result;
}
bool queryYawnReactionClearance(float heading,float turn,const Math::Vector3d &head,
 const YawnSceneSphere &sphere,const YawnSceneLineQueries &lines,bool &clear){
 if(!(fabsf(heading)<10000 && fabsf(turn)<10000) || !std::isfinite(head.x()) || !std::isfinite(head.y()) || !std::isfinite(head.z()))return false;
 const float target=normalized(turn+heading),half=product(relative(heading,target),.5f),angle=normalized(heading+half);
 const bool tiny=fabsf(angle)<.0001220703125f;
 const float sine=tiny ? angle:packedSine(angle),cosine=tiny ? 1-product(product(angle,angle),.5f):packedSine(fabsf(angle)+1.5707963705062866f);
 for(float distance:{100.f,200.f,300.f}){
  const Math::Vector3d point(product(sine,distance)+head.x(),head.y(),product(cosine,distance)+head.z());
  bool free=false;if(!sphere.clearArea(point,100,free))return false;
  if(!free){clear=false;return true;}
 }
 const Math::Vector3d first(head.x(),head.y()+50.f,head.z());
 const Math::Vector3d second(product(sine,400)+head.x(),first.y(),product(cosine,400)+head.z());
 bool hit=false;Math::Vector3d normal;if(!lines.path(first,second,hit,normal))return false;
 clear=!hit;return true;
}
} }
