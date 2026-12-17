/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinmirror.h"
#include "common/endian.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
float add(float a,float b){volatile float v=a+b;return v;}
float sub(float a,float b){volatile float v=a-b;return v;}
float mul(float a,float b){volatile float v=a*b;return v;}
bool finite(float x){return std::isfinite(x)&&fabsf(x)<1e12f;}
bool norm(const CabinMirrorMatrix &m,CabinMirrorMatrix &out,bool transpose,Common::String &e){
 CabinMirrorMatrix n;for(uint r=0;r<3;++r){float s=add(add(mul(m.rows[r][3],m.rows[r][3]),mul(m.rows[r][2],m.rows[r][2])),add(mul(m.rows[r][0],m.rows[r][0]),mul(m.rows[r][1],m.rows[r][1])));if(!(s>0)||!finite(s)){e="Cabin mirror inverse-bind row is singular/nonfinite";return false;}volatile float reciprocal=1.f/sqrtf(s);for(uint c=0;c<4;++c){const float v=mul(m.rows[r][c],reciprocal);if(transpose){if(c<3)n.rows[c][r]=v;}else n.rows[r][c]=v;}}
 out=n;return true;
}
CabinMirrorMatrix product(const CabinMirrorMatrix&a,const CabinMirrorMatrix&b,uint order){CabinMirrorMatrix out;static const uint idx[][4]={{2,3,0,1},{3,2,1,0},{1,0,2,3}};for(uint r=0;r<4;++r)for(uint c=0;c<4;++c){const uint *i=idx[order];out.rows[r][c]=add(add(mul(a.rows[r][i[0]],b.rows[i[0]][c]),mul(a.rows[r][i[1]],b.rows[i[1]][c])),add(mul(a.rows[r][i[2]],b.rows[i[2]][c]),mul(a.rows[r][i[3]],b.rows[i[3]][c])));}return out;}
CabinMirrorMatrix pose(const Math::Vector3d&p,const Math::Vector4d&q){CabinMirrorMatrix m;float x=add(q.x(),q.x()),y=add(q.y(),q.y()),z=add(q.z(),q.z());m.rows[0][0]=sub(1,add(mul(q.z(),z),mul(q.y(),y)));m.rows[0][1]=add(mul(q.x(),y),mul(q.w(),z));m.rows[0][2]=sub(mul(q.x(),z),mul(q.w(),y));m.rows[1][0]=sub(mul(q.x(),y),mul(q.w(),z));m.rows[1][1]=sub(1,add(mul(q.z(),z),mul(q.x(),x)));m.rows[1][2]=add(mul(q.y(),z),mul(q.w(),x));m.rows[2][0]=add(mul(q.x(),z),mul(q.w(),y));m.rows[2][1]=sub(mul(q.y(),z),mul(q.w(),x));m.rows[2][2]=sub(1,add(mul(q.y(),y),mul(q.x(),x)));for(uint c=0;c<3;++c)m.rows[3][c]=p.getData()[c];return m;}
}
bool mirrorCabinLocalPose(const CabinMirrorInput &i,Math::Vector3d &p,Math::Vector4d &q,Common::String &e){
 for(uint k=0;k<4;++k)if(!finite(q.getData()[k])||(k<3&&!finite(p.getData()[k]))){e="Cabin mirror source pose is not finite";return false;}
 CabinMirrorMatrix target,source,targetParent,sourceParent;
 if(!norm(i.targetInverse,target,true,e)||!norm(i.sourceInverse,source,false,e)||(i.targetParentPresent&&!norm(i.targetParentInverse,targetParent,false,e))||(i.sourceParentPresent&&!norm(i.sourceParentInverse,sourceParent,true,e)))return false;
 auto mirrored=product(product(source,pose(p,q),0),sourceParent,1);
 for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)if((r==0)!=(c==0))mirrored.rows[r][c]=-mirrored.rows[r][c];
 auto out=product(product(target,mirrored,2),targetParent,1);auto result=q;
 float trace=add(add(out.rows[1][1],out.rows[0][0]),out.rows[2][2]);if(trace>0){volatile float s=sqrtf(add(trace,1.f));volatile float reciprocal=.5f/s;result.w()=mul(s,.5f);result.x()=mul(sub(out.rows[1][2],out.rows[2][1]),reciprocal);result.y()=mul(sub(out.rows[2][0],out.rows[0][2]),reciprocal);result.z()=mul(sub(out.rows[0][1],out.rows[1][0]),reciprocal);
 }else{uint a=out.rows[0][0]<out.rows[1][1]?1:0;if(out.rows[a][a]<=out.rows[2][2]&&out.rows[2][2]!=out.rows[a][a])a=2;uint b=(a+1)%3,c=(b+1)%3;volatile float s=sqrtf(add(sub(sub(out.rows[a][a],out.rows[b][b]),out.rows[c][c]),1.f));if(!(s>0)){e="Cabin mirror matrix quaternion is singular";return false;}volatile float reciprocal=.5f/s;result.getData()[a]=mul(s,.5f);result.w()=mul(sub(out.rows[b][c],out.rows[c][b]),reciprocal);result.getData()[b]=mul(add(out.rows[a][b],out.rows[b][a]),reciprocal);result.getData()[c]=mul(add(out.rows[a][c],out.rows[c][a]),reciprocal);}
 for(uint k=0;k<4;++k)if(!finite(result.getData()[k])||(k<3&&!finite(out.rows[3][k]))){e="Cabin mirror result is not finite";return false;}q=result;p=Math::Vector3d(out.rows[3][0],out.rows[3][1],out.rows[3][2]);e.clear();return true;
}
bool decodeCabinMirrorModel(const Common::Array<byte> &data,CabinMirrorModel &out,Common::String &e){
 if(data.size()<132||READ_BE_UINT32(data.data())!=MKTAG('M','O','D',0)||data[4]!=210){e="Cabin mirror owner requires original MOD v210";return false;}uint n=READ_LE_UINT16(data.data()+6),offset=READ_LE_UINT32(data.data()+36);if(!n||n>256||offset<132||uint64(offset)+uint64(n)*152+256>data.size()){e="Cabin mirror MOD inverse-bind extent is invalid";return false;}CabinMirrorModel next;bool ids[256]={};for(uint i=0;i<n;++i){const byte *b=data.data()+offset+i*24;CabinMirrorBone bone;bone.animationId=b[0];bone.parent=b[1];bone.mirror=b[2];if(bone.animationId==255||ids[bone.animationId]||(bone.parent!=255&&bone.parent>=i)||(bone.mirror!=255&&bone.mirror>=n)){e="Cabin mirror source animation/parent/mirror namespace is invalid";return false;}ids[bone.animationId]=true;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c){const float v=READ_LE_FLOAT32(data.data()+offset+n*88+i*64+(r*4+c)*4);if(!finite(v)){e="Cabin mirror MOD inverse-bind component is not finite";return false;}bone.inverse.rows[r][c]=v;}next.bones.push_back(bone);}out=next;e.clear();return true;
}
bool mirrorCabinBonePose(const CabinMirrorModel &m,uint physical,Math::Vector3d&p,Math::Vector4d&q,Common::String&e){if(physical>=m.bones.size()||m.bones[physical].mirror>=m.bones.size()){e="Cabin mirror actual model/counterpart is absent";return false;}const auto&t=m.bones[physical],&s=m.bones[t.mirror];CabinMirrorInput i;i.targetInverse=t.inverse;i.sourceInverse=s.inverse;if(t.parent!=255){if(t.parent>=m.bones.size())return false;i.targetParentPresent=true;i.targetParentInverse=m.bones[t.parent].inverse;}if(s.parent!=255){if(s.parent>=m.bones.size())return false;i.sourceParentPresent=true;i.sourceParentInverse=m.bones[s.parent].inverse;}return mirrorCabinLocalPose(i,p,q,e);}
} }
