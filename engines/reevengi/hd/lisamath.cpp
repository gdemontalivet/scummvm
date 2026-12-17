/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/lisamath.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
static float product(float a,float b){volatile float v=a*b;return v;}
static float sum(float a,float b){volatile float v=a+b;return v;}
static const float windows[5][5]={
 {1.5707963705062866f,3.1415927410125732f,-2.356194496154785f,-3.1415927410125732f,16900.f},
 {0,.7853981852531433f,0,-.7853981852531433f,22500.f},
 {0,.2617993950843811f,0,-.2617993950843811f,22500.f},
 {0,.0872664675116539f,0,-2.356194496154785f,22500.f},
 {2.6179938316345215f,3.1415927410125732f,-2.6179938316345215f,-3.1415927410125732f,62500.f}
};
static const uint32 damageTable[5]={350,380,450,380,400};
static bool accepts(uint i,float angle,float rangeSquared,bool mirrored){
 const float *w=windows[i];float a=w[0],b=w[1],c=w[2],d=w[3];
 if(mirrored){a=-w[2];b=-w[3];c=-w[0];d=-w[1];}
 return rangeSquared<=w[4]&&((a<angle&&angle<b)||(angle<c&&d<angle));
}
} // namespace
static float packedSine(float value){
 const float scaled=product(value,.31830987334251404f),base=floorf(scaled),fraction=scaled-base;
 int whole=int(base);if(fraction>.5f || (fraction==.5f && (whole&1)))++whole;
 const float count=float(whole);float reduced=sum(value,-product(count,3.140625f));
 reduced=sum(reduced,-product(count,.0009675025939941406f));reduced=sum(reduced,-product(count,1.5099067240953445e-07f));
 const float precise=sum(reduced,-product(count,5.126688136514179e-12f)),square=product(reduced,reduced);
 float result=sum(product(2.6079999315697933e-06f,square),-.0001981069945031777f);
 result=sum(product(result,square),.008333074860274792f);result=sum(product(result,square),-.16666658222675323f);
 result=sum(product(product(result,square),precise),precise);return (whole&1)?-result:result;
}
bool lisaSourceSinCos(float angle,float &sine,float &cosine){
 if(!std::isfinite(angle)||fabsf(angle)>=10000)return false;
 const bool tiny=fabsf(angle)<.0001220703125f;sine=tiny?angle:packedSine(angle);
 cosine=tiny?sum(1,-product(product(angle,angle),.5f)):packedSine(sum(fabsf(angle),1.5707963705062866f));return true;
}
int32 lisaSourceHealth(uint configuration,int32 base){return configuration==3?int32(product(float(base),.75f)):base;}
int32 lisaSourceOutgoingDamage(uint configuration,int32 damage){return configuration==3?int32(product(float(damage),.75f)):damage;}
bool lisaTurnChoice(float value,byte &choice){
 if(!std::isfinite(value)||fabsf(value)>1.0e9f)return false;
 const bool negative=value<0;const int32 turns=int32(product(value,.15915493667125702f));
 float angle=sum(value,-product(float(turns),6.2831854820251465f));
 if(negative)angle=sum(angle,6.2831854820251465f);
 if(angle>3.1415927410125732f)angle=sum(angle,-6.2831854820251465f);
 const double magnitude=fabsf(angle);
 choice=magnitude<.7853981852531433?0:magnitude>2.35619455575943?1:angle>=0?3:2;return true;
}
bool lisaSourceIncomingDamage(uint kind,bool jill,float rangeSquared,bool superDamage,uint32 &damage,bool &closeShotgun){
 if(kind>=17||!std::isfinite(rangeSquared))return false;
 static const uint32 table[17]={0,80,80,400,180,10,9999,9999,200,180,180,180,400,80,500,180,400};
 damage=kind==0?0:superDamage?99999:table[kind];if(kind==1&&jill)damage=damage*3/5;
 closeShotgun=(kind==4||kind==8)&&rangeSquared<40000.f;if(closeShotgun)damage*=2;return true;
}
Math::Vector3d lisaAttackPrediction(const Math::Vector3d &current,const Math::Vector3d &previous,byte random){
 const float scale=sum(product(float(random),.09765625f),5.f);Math::Vector3d p;
 for(uint i=0;i<3;++i)p.getData()[i]=sum(product(current.getData()[i]-previous.getData()[i],scale),current.getData()[i]);return p;
}
bool lisaAttackCandidates(float angle,float rangeSquared,uint current,uint last,bool special,bool mirrored,LisaAttackCandidates &out){
 if(!std::isfinite(angle)||!std::isfinite(rangeSquared))return false;LisaAttackCandidates next;
 for(uint i=0;i<5;++i)if(current!=i+10&&last!=i+10&&(i!=4||special)&&accepts(i,angle,rangeSquared,mirrored))next.index[next.count++]=i;
 out=next;return true;
}
bool lisaSelectAttack(const LisaAttackCandidates &c,byte random,uint &motion,uint32 &damage){
 if(c.count>5)return false;uint selected=c.count?c.index[uint(random)*c.count>>8]:uint(random)&3;
 if(selected>=5)return false;motion=10+selected;damage=damageTable[selected];return true;
}
bool lisaCabinAttackCandidates(float angle,float rangeSquared,bool mirrored,LisaAttackCandidates &out){
 if(!std::isfinite(angle)||!std::isfinite(rangeSquared))return false;LisaAttackCandidates next;
 for(uint i=0;i<2;++i)if(accepts(i,angle,rangeSquared,mirrored))next.index[next.count++]=i;out=next;return true;
}
bool lisaSelectCabinAttack(const LisaAttackCandidates &c,byte random,uint &motion,uint32 &damage){
 if(c.count>2)return false;const uint selected=c.count==2?1:c.count==1?c.index[0]:uint(random)*2>>8;
 if(selected>=2)return false;motion=10+selected;damage=damageTable[selected];return true;
}
} }
