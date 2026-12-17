/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/capsulepair.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
float add(float a,float b){volatile float v=a+b;return v;}
float sub(float a,float b){volatile float v=a-b;return v;}
float mul(float a,float b){volatile float v=a*b;return v;}
float divide(float a,float b){volatile float v=a/b;return v;}
float clampParameter(float value){
 // COMISS0,value followed by MINSSvalue,1: unordered takes the MINSS
 // branch, whose SECOND operand wins for NaN. Parallel0/0 therefore1.
 if(0.f>value)return 0.f;
 return value<1.f ? value:1.f;
}
bool valid(const SourceContactCapsule &c){
 if(!(c.radius>=0 && c.radius<=1000000))return false;
 for(uint i=0;i<3;++i)if(!std::isfinite(c.start.getData()[i]) || !std::isfinite(c.end.getData()[i]) ||
  fabsf(c.start.getData()[i])>10000000 || fabsf(c.end.getData()[i])>10000000)return false;
 return true;
}
}
bool sourceCapsulePairContact(const SourceContactCapsule &a,const SourceContactCapsule &b,bool &hit){
 if(!valid(a) || !valid(b))return false;
 float av[3],bv[3],relative[3];
 for(uint i=0;i<3;++i){av[i]=sub(a.end.getData()[i],a.start.getData()[i]);bv[i]=sub(b.end.getData()[i],b.start.getData()[i]);relative[i]=sub(b.start.getData()[i],a.start.getData()[i]);}
 // The actual SSE scalar accumulation order is Y,X,Z for every dot.
 const float aa=add(add(mul(av[1],av[1]),mul(av[0],av[0])),mul(av[2],av[2]));
 const float bb=add(add(mul(bv[1],bv[1]),mul(bv[0],bv[0])),mul(bv[2],bv[2]));
 const float ar=add(add(mul(relative[1],av[1]),mul(relative[0],av[0])),mul(relative[2],av[2]));
 const float br=add(add(mul(relative[1],bv[1]),mul(relative[0],bv[0])),mul(relative[2],bv[2]));
 const float ab=add(add(mul(av[1],bv[1]),mul(av[0],bv[0])),mul(av[2],bv[2]));
 const float inverse=divide(1.f,sub(mul(bb,aa),mul(ab,ab)));
 const float t=clampParameter(mul(sub(mul(ar,bb),mul(ab,br)),inverse));
 const float u=clampParameter(mul(sub(mul(ab,ar),mul(br,aa)),inverse));
 const float oneT=sub(1.f,t),oneU=sub(1.f,u);
 float delta[3];
 for(uint i=0;i<3;++i){
  const float first=add(mul(a.start.getData()[i],oneT),mul(a.end.getData()[i],t));
  const float second=add(mul(b.start.getData()[i],oneU),mul(b.end.getData()[i],u));
  delta[i]=sub(first,second);
 }
 const float distance=add(add(mul(delta[1],delta[1]),mul(delta[0],delta[0])),mul(delta[2],delta[2]));
 const float radius=add(a.radius,b.radius);
 hit=mul(radius,radius)>=distance;return true;
}
} }
