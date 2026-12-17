/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "sourceworld.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD { namespace {
static float add(float a,float b){volatile float v=a+b;return v;}
static float sub(float a,float b){volatile float v=a-b;return v;}
static float mul(float a,float b){volatile float v=a*b;return v;}
static float div(float a,float b){volatile float v=a/b;return v;}
static bool finite(const float *v,uint n){for(uint i=0;i<n;++i)if(!std::isfinite(v[i]))return false;return true;}
static float identity(uint i){return i==0||i==5||i==10||i==15?1.f:0.f;}
// Literal scalar reduction grouping from78E1B6/78E603..78E9DF, row vectors.
static CabinSourceWorldMatrix product(const CabinSourceWorldMatrix &l,const CabinSourceWorldMatrix &p){
 CabinSourceWorldMatrix out;
 for(uint i=0;i<4;++i)for(uint j=0;j<4;++j){
  const float a=add(mul(l.words[i*4+3],p.words[12+j]),mul(l.words[i*4+2],p.words[8+j]));
  const float b=add(mul(l.words[i*4],p.words[j]),mul(l.words[i*4+1],p.words[4+j]));
  out.words[i*4+j]=i==3&&j==0?add(b,a):add(a,b);
 }
 return out;
}
static float length(const float *r,bool diagonalAlternate=false){
 const float xy=diagonalAlternate?add(mul(r[1],r[1]),mul(r[0],r[0])):add(mul(r[0],r[0]),mul(r[1],r[1]));
 const float zw=diagonalAlternate?add(mul(r[2],r[2]),mul(r[3],r[3])):add(mul(r[3],r[3]),mul(r[2],r[2]));
 return std::sqrt(diagonalAlternate?add(xy,zw):add(zw,xy));
}
static void attachedMode(CabinSourceWorldMatrix &world,uint mode){
 if(mode==0){for(uint i=0;i<12;++i)world.words[i]=identity(i);}
 else if(mode==1){for(uint i=0;i<3;++i){float *r=world.words+i*4;const float n=length(r);if(n>=1.1920928955078125e-7f){const float scale=div(1,n);for(uint j=0;j<4;++j)r[j]=mul(r[j],scale);}}}
 else if(mode==2){float sizes[3];for(uint i=0;i<3;++i)sizes[i]=length(world.words+i*4,i!=0);for(uint i=0;i<12;++i)world.words[i]=i==0?sizes[0]:i==5?sizes[1]:i==10?sizes[2]:0;}
}
static float transformed(const float *world,const float *p,uint j){return add(add(add(mul(world[4+j],p[1]),mul(world[j],p[0])),mul(world[8+j],p[2])),world[12+j]);}
} // anonymous
bool CabinPoseWorldMatrixOwner::matrix50(int32 selector,CabinSourceWorldMatrix &matrix,Common::String &error){bool root;return selectCabinParentWorldMatrix(frame,epoch,selector,matrix,root,error);}
bool sourceLocalMatrix78DFE0(SourceActorWorldState &state,Common::String &error){
 error="Source local matrix requires finite position/quaternion";
 if(!finite(state.position,3)||!finite(state.quaternion,4))return false;
 const float x=state.quaternion[0],y=state.quaternion[1],z=state.quaternion[2],w=state.quaternion[3];
 const float xx=add(x,x),yy=add(y,y),zz=add(z,z),x2=mul(x,xx),xz=mul(x,zz),xy=mul(x,yy),yz=mul(y,zz),z2=mul(z,zz),y2=mul(y,yy),wx=mul(w,xx),wy=mul(w,yy),wz=mul(w,zz);
 CabinSourceWorldMatrix m;
 m.words[0]=sub(1,add(z2,y2));m.words[1]=add(xy,wz);m.words[2]=sub(xz,wy);
 m.words[4]=sub(xy,wz);m.words[5]=sub(1,add(z2,x2));m.words[6]=add(yz,wx);
 m.words[8]=add(xz,wy);m.words[9]=sub(yz,wx);m.words[10]=sub(1,add(y2,x2));
 m.words[12]=state.position[0];m.words[13]=state.position[1];m.words[14]=state.position[2];m.words[15]=1;
 if(!finite(m.words,16)){error="Nonfinite source local matrix";return false;}
 state.local=m;error.clear();return true;
}
bool sourceWorldMatrix78E180(SourceActorWorldState &state,const SourceWorldParent *parent,uint64 expectedEpoch,Common::String &error){
 error="Source world requires finite local matrix and XYZ scale";
 if(!finite(state.local.words,16)||!finite(state.scale,3))return false;
 auto next=state;
 if(state.parentToken==0){next.parentToken=0;next.world=state.local;}
 else{
  error="Source parent handle has no matching bound owner";if(!parent||parent->token!=state.parentToken)return false;
  const uint kind=parent->flags0c&7;
  if(kind!=1&&kind!=2){next.parentToken=0;next.world=state.local;}
  else{
   error="Source parent requires current completed world/hierarchy epoch";
   if(!parent->worldAndHierarchyComplete||parent->epoch!=expectedEpoch)return false;
   CabinSourceWorldMatrix p;
   if(state.parentSelector<0)p=parent->root;
   else{error="Source parent virtual50 owner missing";if(!parent->matrixOwner||!parent->matrixOwner->matrix50(state.parentSelector,p,error))return false;}
   error="Nonfinite source parent matrix";if(!finite(p.words,16))return false;
   next.world=product(state.local,p);attachedMode(next.world,(state.orderAndFlags>>16)&0xffff);
  }
 }
 for(uint i=0;i<3;++i)for(uint j=0;j<4;++j)next.world.words[i*4+j]=mul(state.scale[i],next.world.words[i*4+j]);
 error="Nonfinite source composed world matrix";if(!finite(next.world.words,16))return false;
 if(state.parentToken==0||next.parentToken==0)state.parentToken=0;
 state.world=next.world;error.clear();return true;
}
bool sourceModelBounds7F3DD0(SourceActorWorldState &state,const SourceModelBounds *model,Common::String &error){
 if(!model){error.clear();return true;}
 error="Source model bounds require finite source bounds/world/XYZ scale";
 if(!finite(model->sphere,4)||!finite(model->minimum,3)||!finite(model->maximum,3)||!finite(state.world.words,16)||!finite(state.scale,3))return false;
 float c[27];const float *w=state.world.words;
 for(uint j=0;j<3;++j)c[j]=transformed(w,model->sphere,j);
 float maxScale=state.scale[0];if(state.scale[1]>maxScale)maxScale=state.scale[1];if(state.scale[2]>maxScale)maxScale=state.scale[2];c[3]=mul(maxScale,model->sphere[3]);
 memcpy(c+4,w,12*sizeof(float));float middle[3];for(uint j=0;j<3;++j){middle[j]=mul(add(model->minimum[j],model->maximum[j]),.5f);c[20+j]=sub(model->maximum[j],middle[j]);}
 for(uint j=0;j<3;++j)c[16+j]=transformed(w,middle,j);
 c[19]=1;c[23]=0;memcpy(c+24,c,3*sizeof(float));
 if(!finite(c,27)){error="Nonfinite source bounds cache";return false;}
 memcpy(state.boundsCache,c,sizeof(c));error.clear();return true;
}
bool sourceModelWorld7F41D0(SourceActorWorldState &state,const SourceWorldParent *parent,uint64 epoch,const SourceModelBounds *model,Common::String &error){
 auto next=state;if(!sourceWorldMatrix78E180(next,parent,epoch,error))return false;
 bool basis=true,translation=true;for(uint i=0;i<12;++i)basis&=next.world.words[i]==identity(i);for(uint i=12;i<16;++i)translation&=next.world.words[i]==identity(i);
 next.modelFlags108=basis?next.modelFlags108&~0xc0U:next.modelFlags108|0xc0U;
 next.modelFlags108=translation?next.modelFlags108&~0x100U:next.modelFlags108|0x100U;
 if(!sourceModelBounds7F3DD0(next,model,error))return false;
 if(state.parentToken==0||next.parentToken==0)state.parentToken=0;
 state.world=next.world;state.modelFlags108=next.modelFlags108;
 if(model)memcpy(state.boundsCache,next.boundsCache,sizeof(state.boundsCache));
 error.clear();return true;
}
} }
