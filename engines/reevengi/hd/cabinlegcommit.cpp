/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinlegcommit.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD { namespace {
float flip(float f){std::uint32_t b;std::memcpy(&b,&f,4);b^=0x80000000u;std::memcpy(&f,&b,4);return f;}
CabinLegMatrix product(const CabinLegMatrix &a,const CabinLegMatrix &b){CabinLegMatrix out;for(unsigned r=0;r<4;++r)for(unsigned c=0;c<4;++c){const float low=a.words[r*4]*b.words[c]+a.words[r*4+1]*b.words[4+c],high=a.words[r*4+3]*b.words[12+c]+a.words[r*4+2]*b.words[8+c];out.words[r*4+c]=high+low;}return out;}
float norm4(const float*p){return std::sqrt((p[3]*p[3]+p[2]*p[2])+(p[0]*p[0]+p[1]*p[1]));}
CabinLegMatrix inverseRigid(const CabinLegMatrix &m){CabinLegMatrix n;for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)n.words[r*4+c]=m.words[c*4+r];for(unsigned c=0;c<3;++c)n.words[12+c]=flip((m.words[13]*m.words[c*4+1]+m.words[12]*m.words[c*4])+m.words[14]*m.words[c*4+2]);n.words[15]=1;return n;}
} bool commitCabinLegScale8FC500(const CabinLegPhysicalModel &model,
 const CabinLegGatheredJoint (&gathered)[3],const CabinLegMatrix (&solved)[3],
 CabinLegCommittedJoint (&out)[3],std::uint64_t epoch){
 if(!model.currentWorldBound||model.epoch!=epoch)return false;
 for(unsigned k=0;k<3;++k)if(!gathered[k].gathered||gathered[k].epoch!=epoch||gathered[k].physical>=model.bones.size())return false;
 const int pi=model.bones[gathered[0].physical].parent;
 if(pi < -1||pi>=int(model.bones.size()))return false;
 CabinLegMatrix parent=pi<0?model.root:model.bones[pi].world;
 CabinLegCommittedJoint next[3];
 for(unsigned k=0;k<3;++k){CabinLegMatrix n=parent;float scale[3];for(unsigned r=0;r<3;++r){scale[r]=norm4(parent.words+r*4);if(!(scale[r]>1.1920928955078125e-7f)||!std::isfinite(scale[r]))return false;const float inv=1.0f/scale[r];for(unsigned c=0;c<4;++c)n.words[r*4+c]=n.words[r*4+c]*inv;}
  next[k].world=product(gathered[k].offset,solved[k]);
  next[k].local=product(next[k].world,inverseRigid(n));
  next[k].local.words[15]=1;
  for(unsigned c=0;c<3;++c)next[k].local.words[12+c]=next[k].local.words[12+c]/scale[c];
  parent=next[k].world;
 }
 for(unsigned k=0;k<3;++k)out[k]=next[k];return true;
} } }
