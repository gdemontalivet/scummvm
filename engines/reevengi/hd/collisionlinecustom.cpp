/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionlinecustom.h"
#include <cmath>
namespace Reevengi { namespace HD {
static float mul(float a,float b){volatile float v=a*b;return v;}
static float dot(const Math::Vector3d &a,const Math::Vector3d &b){return (mul(a.y(),b.y())+mul(a.x(),b.x()))+mul(a.z(),b.z());}
static float dotXY(const Math::Vector3d &a,const Math::Vector3d &b){return (mul(a.x(),b.x())+mul(a.y(),b.y()))+mul(a.z(),b.z());}
static bool finite(float v){return std::isfinite(v);}
static bool vector(const Math::Vector3d &v){return finite(v.x()) && finite(v.y()) && finite(v.z());}
static Math::Vector3d scaled(const Math::Vector3d &v,float s){return Math::Vector3d(mul(v.x(),s),mul(v.y(),s),mul(v.z(),s));}
static Math::Vector3d dataPoint(const Common::Array<float> &d,uint i){return Math::Vector3d(d[i],d[i+1],d[i+2]);}
static bool unit(const Math::Vector3d &v,Math::Vector3d &out,float &length){length=sqrtf(dot(v,v));if(!(length>0 && finite(length)))return false;out=scaled(v,1.f/length);return vector(out);}
void initializeCollisionLineCustomSelection(CollisionLineCustomSelection &state){state.selected.fraction=state.separation=3.4028234663852886e+38f;state.selected.hit=false;state.initialContact=state.customScope=state.travelAssigned=false;}
bool acceptCollisionLineCustom(float priorSeparation,float priorFraction,float separation,float fraction,bool &accepted){
 if(!finite(priorSeparation) || !finite(priorFraction) || !finite(separation) || !finite(fraction))return false;
 accepted=!(((priorFraction>0) || priorSeparation<=separation) && priorFraction<=fraction);return true;
}
static bool finitePlane(const Math::Vector3d endpoints[2],const CollisionPlane &plane,float &travel,Math::Vector3d &point,bool &hit){
 const auto delta=endpoints[1]-endpoints[0];Math::Vector3d direction;float length;if(!unit(delta,direction,length))return false;
 const float denominator=dot(direction,plane.normal);if(denominator>-.000009999999747378752f && denominator<.000009999999747378752f){hit=false;return true;}
 const float t=-((dot(endpoints[0],plane.normal)+plane.offset)/denominator);
 if(t<0 || dot(delta,delta)+1.1920928955078125e-7f<mul(t,t)){hit=false;return true;}
 travel=t;point=scaled(direction,t)+endpoints[0];hit=true;return vector(point) && finite(t);
}
static bool planeContact(const Math::Vector3d endpoints[2],const CollisionPlane &plane,SphereSweepContact &contact,bool &hit){
 const auto delta=endpoints[1]-endpoints[0];const float denominator=dot(plane.normal,delta);
 if(denominator>-.000009999999747378752f && denominator<.000009999999747378752f){hit=false;return true;}
 const float side=dot(plane.normal,endpoints[0])+plane.offset,f=-(side/denominator);
 if(f<0 || f>1){hit=false;return true;}
 SphereSweepContact next;next.point=scaled(delta,f)+endpoints[0];next.normal=side<0 ? plane.normal:plane.normal*-1;
 next.travel=mul(f,sqrtf(dot(delta,delta)));next.hit=true;contact=next;hit=true;return true;
}
static uint region(const Math::Vector3d &a,const Math::Vector3d &b,const Math::Vector3d &c,const Math::Vector3d &p){
 const auto ab=b-a,ac=c-a,ap=p-a;const float aa=dot(ab,ab),bc=dot(ac,ab),cc=dot(ac,ac),d=dot(ap,ab),e=dot(ap,ac);
 const float u=mul(d,cc)-mul(e,bc),v=mul(e,aa)-mul(d,bc);
 if(mul(cc,aa)-mul(bc,bc)<v+u)return u<0 ? 6:(v<0 ? 5:4);if(u<0)return v<0 ? 3:2;return v<0 ? 1:0;
}
bool prepareCollisionLineHeightCell(const CollisionLineHeightGrid &grid,const CollisionLineHeightCell &cell,CollisionPreparedLineHeightCell &prepared){
 if(grid.columns>65535 || grid.rows>65535 || !finite(grid.stepX) || !finite(grid.stepZ) || !finite(grid.originX) || !finite(grid.originZ) || !vector(cell.normal))return false;
 if(cell.x0<0 || cell.z0<0 || cell.x1<cell.x0 || cell.z1<cell.z0 || uint(cell.x1)>grid.columns || uint(cell.z1)>grid.rows)return false;
 CollisionPreparedLineHeightCell next;next.normal=cell.normal;next.flat=cell.flat;next.planeEnabled=cell.planeEnabled;next.diagonal=cell.diagonal;
 const uint xs[]={uint(cell.x0),uint(cell.x0),uint(cell.x1),uint(cell.x1)},zs[]={uint(cell.z0),uint(cell.z1),uint(cell.z0),uint(cell.z1)};
 for(uint i=0;i<4;++i){const uint index=(grid.columns+1)*zs[i]+xs[i];if(index>=grid.heights.size() || !finite(grid.heights[index]))return false;
  next.corners[i]=Math::Vector3d(mul(float(xs[i]),grid.stepX)+grid.originX,grid.heights[index],mul(float(zs[i]),grid.stepZ)+grid.originZ);if(!vector(next.corners[i]))return false;}
 prepared=next;return true;
}
bool accumulateCollisionLineHeightCell(const CollisionPreparedLineHeightCell &cell,const CollisionPreparedLine &query,CollisionLineCustomSelection &state,bool &accepted){
 if(!finite(state.selected.fraction) || !finite(query.query.length) || !(query.query.length>0) || !vector(query.query.direction))return false;
 for(auto &p:cell.corners)if(!vector(p))return false;
 if(!cell.flat && !cell.planeEnabled){accepted=false;return true;}
 CollisionPlane plane;plane.normal=cell.flat ? Math::Vector3d(0,1,0):cell.normal;
 if(!vector(plane.normal))return false;plane.offset=cell.flat ? -cell.corners[0].y():-dot(cell.corners[0],plane.normal);
 Math::Vector3d direction;float length;if(!unit(query.endpoints[1]-query.endpoints[0],direction,length))return false;
 if(dot(direction,plane.normal)>0){accepted=false;return true;}
 float travel=0;Math::Vector3d point;bool hit=false;if(!finitePlane(query.endpoints,plane,travel,point,hit))return false;if(!hit){accepted=false;return true;}
 if(cell.flat){if(point.x()<cell.corners[0].x() || point.x()>cell.corners[3].x() || point.z()<cell.corners[0].z() || point.z()>cell.corners[3].z()){accepted=false;return true;}}
 else{Math::Vector3d a,b;float la,lb;if(!unit(cell.corners[2]-cell.corners[0],a,la) || !unit(cell.corners[1]-cell.corners[0],b,lb))return false;
  const auto relative=point-cell.corners[0];const float alongA=dot(relative,a),alongB=dot(relative,b);
  if(alongA<0 || alongA>la || alongB<0 || alongB>lb){accepted=false;return true;}}
 const float fraction=travel/query.query.length;if(fraction>state.selected.fraction){accepted=false;return true;}
 auto next=state;const uint ids0[]={0,3,2},ids1[]={1,2,0};const uint *ids=cell.diagonal ? ids1:ids0;
 next.subtriangle=region(cell.corners[ids[0]],cell.corners[ids[1]],cell.corners[ids[2]],point)!=0;
 next.selected.point=point;next.selected.normal=query.query.direction*-1;next.selected.plane=plane;next.selected.fraction=fraction;next.selected.hit=true;next.customScope=false;
 state=next;accepted=true;return true;
}
static bool inside(const CollisionBox &b,const Math::Vector3d &p){for(uint a=0;a<3;++a)if(p.getData()[a]<b.minimum.getData()[a] || p.getData()[a]>b.maximum.getData()[a])return false;return true;}
static Math::Vector3d basis(uint a){Math::Vector3d v;v.getData()[a]=1;return v;}
static bool validBox(const CollisionBox &b){if(!vector(b.minimum) || !vector(b.maximum))return false;for(uint a=0;a<3;++a)if(b.minimum.getData()[a]>b.maximum.getData()[a])return false;return true;}
static float intervalSeparation(float a,float b,float low,float high){return MAX(a-high,low-b);}
static float boxPenetration(const CollisionBox &b,const Math::Vector3d endpoints[2],const Math::Vector3d &direction){
 const auto center=scaled(b.minimum+b.maximum,.5f),half=scaled(b.maximum-b.minimum,.5f);const auto p=endpoints[0]-center,q=endpoints[1]-center;
 float separation=-3.4028234663852886e+38f;
 for(uint a=0;a<3;++a){const auto axis=basis(a);Math::Vector3d n(Math::Vector3d::crossProduct(axis,direction));const float magnitude=sqrtf(dot(n,n));
  if(magnitude>=1.1920928955078125e-7f)n=scaled(n,1.f/magnitude);
  if(dot(n,n)<1.1920928955078125e-7f)continue;
  if(fabsf(dotXY(n,direction))<.0001f)n=n*-1;
  const float from=dotXY(p,n),to=dotXY(q,n);float extent=0;
  if(a==0)extent=mul(fabsf(n.z()),half.z())+mul(fabsf(n.y()),half.y());
  else if(a==1)extent=mul(fabsf(n.x()),half.x())+mul(fabsf(n.z()),half.z());
  else extent=mul(fabsf(n.x()),half.x())+mul(fabsf(n.y()),half.y());
  separation=MAX(separation,intervalSeparation(MIN(from,to),MAX(from,to),-extent,extent));}
 for(uint a=0;a<3;++a){const float lo=MIN(endpoints[0].getData()[a],endpoints[1].getData()[a]),hi=MAX(endpoints[0].getData()[a],endpoints[1].getData()[a]);const float middle=mul(lo+hi,.5f);const float near=-((hi-middle)-(b.minimum.getData()[a]-middle)),far=(lo-middle)-(b.maximum.getData()[a]-middle);separation=MAX(separation,MAX(near,far));}
 return separation;
}
static bool rayBox(const CollisionBox &b,const Math::Vector3d &origin,const Math::Vector3d &direction,SphereSweepContact &contact,bool &hit){
 const bool contained=inside(b,origin);const auto center=scaled(b.maximum+b.minimum,.5f),half=b.maximum-center,relative=origin-center;
 for(uint a=0;a<3;++a){auto n=direction.getData()[a]>=0 ? basis(a)*-1:basis(a);const float extent=contained ? half.getData()[a]:-half.getData()[a];
  const float side=((mul(n.z(),relative.z())+extent)+mul(n.y(),relative.y()))+mul(n.x(),relative.x());
  const float denominator=dot(n,direction);
  if(side<0 || (denominator>-.000009999999747378752f && denominator<.000009999999747378752f))continue;
  const float ratio=side/denominator,travel=-ratio;if(travel<0)continue;const auto local=relative-scaled(direction,ratio);bool fits=true;
  for(uint axis=0;axis<3;++axis)if(axis!=a && fabsf(local.getData()[axis])>half.getData()[axis])fits=false;
  if(!fits)continue;SphereSweepContact next;next.point=local+center;next.normal=contained ? n:n*-1;next.travel=travel;next.hit=true;contact=next;hit=true;return true;
 }
 hit=false;return true;
}
static bool boxContact(const Math::Vector3d endpoints[2],const CollisionBox &b,SphereSweepContact &contact,bool &hit){
 if(!validBox(b))return false;const bool contained=inside(b,endpoints[0]);const auto delta=endpoints[1]-endpoints[0];Math::Vector3d direction;float length;if(!unit(delta,direction,length))return false;
 if(contained && inside(b,endpoints[1])){SphereSweepContact next;next.point=endpoints[1];next.normal=direction;next.travel=length;next.separation=boxPenetration(b,endpoints,direction);next.hit=true;contact=next;hit=true;return true;}
 Math::Vector3d origin=endpoints[0];if(contained){origin=endpoints[1];if(!unit(endpoints[0]-endpoints[1],direction,length))return false;}
 SphereSweepContact next;bool intersects=false;if(!rayBox(b,origin,direction,next,intersects))return false;
 // The source bound uses its stored Z/Y/X square summation here.
 const auto d=endpoints[1]-endpoints[0];const float bound=sqrtf((mul(d.z(),d.z())+mul(d.y(),d.y()))+mul(d.x(),d.x()));
 if(!intersects || next.travel>bound){hit=false;return true;}if(contained)next.normal=next.normal*-1;contact=next;hit=true;return true;
}
static bool pointBox(const CollisionBox &b,const Math::Vector3d &point,SphereSweepContact &contact,bool &hit){
 Math::Vector3d nearest;for(uint a=0;a<3;++a)nearest.getData()[a]=MAX(b.minimum.getData()[a],MIN(point.getData()[a],b.maximum.getData()[a]));const auto outside=point-nearest;
 if(dot(outside,outside)>=1.1920928955078125e-7f){hit=false;return true;}const auto center=scaled(b.minimum+b.maximum,.5f);float distance=-3.4028234663852886e+38f;Math::Vector3d normal;
 for(uint a=0;a<3;++a){const bool high=point.getData()[a]-center.getData()[a]>=0;const auto n=high ? basis(a):basis(a)*-1;
  const float d=dotXY(point,n)+(high ? -b.maximum.getData()[a]:b.minimum.getData()[a]);if(d>=distance){distance=d;normal=n;}}
 SphereSweepContact next;next.point=point-scaled(normal,distance);next.normal=normal;next.separation=distance;next.hit=true;contact=next;hit=true;return true;
}
static Math::Vector3d transform(const CollisionTransform &m,const Math::Vector3d &v,bool point){Math::Vector3d result;for(uint a=0;a<3;++a){float value=(mul(v.x(),m.value[a])+mul(v.y(),m.value[a+4]))+mul(v.z(),m.value[a+8]);if(point)value+=m.value[a+12];result.getData()[a]=value;}return result;}
// Source739f00 embeds its own full inverse with a different shared-product
// order from the general frame setter. Scalar operators retain each SSE round.
struct SseNumber {float value;SseNumber(float v=0):value(v){}operator float()const{return value;}};
static SseNumber operator+(SseNumber a,SseNumber b){volatile float v=a.value+b.value;return v;}
static SseNumber operator-(SseNumber a,SseNumber b){volatile float v=a.value-b.value;return v;}
static SseNumber operator-(SseNumber a){return -a.value;}
static SseNumber operator*(SseNumber a,SseNumber b){return mul(a.value,b.value);}
static SseNumber operator/(SseNumber a,SseNumber b){volatile float v=a.value/b.value;return v;}
static bool orientedInverse(const CollisionTransform &matrix,CollisionTransform &inverse){
 SseNumber a[16];for(uint i=0;i<16;++i)a[i]=matrix.value[i];
 SseNumber fVar1,fVar10,fVar11,fVar12,fVar13,fVar14,fVar15,fVar16,fVar17,fVar18,fVar19,fVar20,fVar21,fVar22,fVar23,fVar24,fVar25,fVar8,fVar9,local_124,local_94,local_98,local_9c,local_d4,local_d8,local_dc,local_e0,local_e4,local_e8;
  fVar14 = a[9];
  local_98 = a[5];
  fVar13 = a[10];
  local_d4 = local_98 * fVar13;
  fVar19 = a[0xd];
  fVar15 = fVar13 * a[7];
  local_d8 = a[6] * a[0xb];
  fVar8 = a[7] * fVar14;
  fVar25 = a[0xf];
  local_94 = a[0xe];
  fVar16 = a[0xb] * local_94;
  local_dc = fVar13 * a[3];
  fVar20 = (((fVar19 * local_d8 + fVar25 * local_d4 + a[0xe] * fVar8) - fVar19 * fVar15) -
           local_98 * fVar16) - a[6] * fVar25 * fVar14;
  fVar9 = fVar13 * a[1];
  fVar18 = a[2];
  fVar10 = a[0xb] * fVar18;
  fVar11 = fVar25 * fVar18;
  fVar17 = a[6] * a[1];
  fVar18 = fVar18 * a[7];
  fVar12 = fVar11 * fVar14 -
           (((fVar19 * fVar10 + fVar25 * fVar9 + a[3] * fVar14 * a[0xe]) -
            fVar19 * local_dc) - a[1] * fVar16);
  fVar21 = a[5] * a[3];
  local_e0 = a[0xe] * a[7];
  local_e4 = a[6] * a[3];
  fVar23 = (((fVar19 * fVar18 + a[0xf] * fVar17 + fVar21 * a[0xe]) - fVar19 * local_e4)
           - local_e0 * a[1]) - a[5] * fVar11;
  local_e8 = a[0xc];
  fVar24 = a[5] * fVar10 -
           (((a[0xb] * fVar17 + fVar18 * fVar14 + fVar13 * fVar21) - local_e4 * fVar14) -
           a[1] * fVar15);
  fVar13 = a[8];
  fVar19 = (local_e8 * fVar24 + fVar13 * fVar23) + (a[0] * fVar20 + a[4] * fVar12);
  if (float(fVar19)==0){inverse=CollisionTransform();return true;}
  {
    fVar19 = SseNumber(1) / fVar19;
    fVar22 = a[4] * a[3];
    fVar1 = a[8];
    inverse.value[1] = fVar19 * fVar12;
    inverse.value[0] = fVar19 * fVar20;
    inverse.value[2] = fVar19 * fVar23;
    inverse.value[3] = fVar19 * fVar24;
    local_9c = fVar1 * a[7];
    fVar20 = ((((a[0xb] * a[6] * a[0] + fVar1 * fVar18 + a[10] * fVar22) -
               fVar1 * local_e4) - a[0] * fVar15) - a[4] * fVar10) * fVar19;
    fVar12 = -((((((a[0xf] * a[6] * a[0] + a[0xc] * fVar18 +
                               fVar22 * a[0xe]) - a[0xc] * local_e4) -
                             a[0] * local_e0) - a[4] * fVar11) * fVar19));
    fVar11 = ((((a[10] * a[0] * a[0xf] + a[0xc] * fVar10 +
                fVar1 * a[3] * a[0xe]) - a[0xc] * local_dc) - a[0] * fVar16) -
             a[8] * fVar11) * fVar19;
    fVar18 = a[9];
    fVar24 = a[5] * a[0];
    fVar10 = -((((((a[10] * a[4] * a[0xf] + local_d8 * a[0xc] +
                               local_9c * a[0xe]) - a[0xc] * fVar15) -
                             a[4] * fVar16) - a[8] * a[6] * fVar25) * fVar19));
    fVar25 = a[1];
    inverse.value[5] = fVar11;
    inverse.value[4] = fVar10;
    inverse.value[6] = fVar12;
    inverse.value[7] = fVar20;
    fVar15 = a[0xf] * fVar25;
    fVar23 = -((((((fVar25 * a[7] * a[8] + a[0xb] * fVar24 +
                               fVar22 * fVar18) - a[8] * fVar21) - a[0] * fVar8) -
                            a[0xb] * fVar25 * a[4]) * fVar19));
    fVar16 = ((((fVar25 * a[7] * a[0xc] + a[0xf] * fVar24 + a[0xd] * fVar22)
               - a[0xc] * fVar21) - a[0xd] * a[7] * a[0]) -
             fVar15 * a[4]) * fVar19;
    fVar15 = -((((((a[0xb] * fVar25 * a[0xc] +
                                a[0xf] * a[0] * fVar18 + a[0xd] * fVar1 * a[3]
                               ) - a[0xc] * a[3] * fVar14) -
                             a[0xd] * a[0xb] * a[0]) - fVar15 * a[8]) * fVar19
                           ));
    fVar21 = a[0xd] * a[10];
    fVar8 = ((((a[0xb] * a[5] * a[0xc] + a[0xf] * a[4] * fVar18 +
               a[0xd] * local_9c) - a[0xc] * fVar8) -
             a[0xd] * a[0xb] * a[4]) - a[0xf] * local_98 * fVar13) * fVar19;
    inverse.value[9] = fVar15;
    inverse.value[8] = fVar8;
    inverse.value[10] = fVar16;
    fVar25 = ((((a[10] * fVar24 + a[8] * fVar17 + a[4] * a[2] * a[9])
               - a[5] * a[2] * a[8]) - a[6] * a[9] * a[0]) -
             a[4] * fVar9) * fVar19;
    fVar14 = -((((((a[0xc] * fVar17 + fVar24 * a[0xe] +
                               a[0xd] * (a[4] * a[2])) -
                              a[5] * a[2] * a[0xc]) -
                             a[0xd] * a[6] * a[0]) -
                            a[1] * local_94 * a[4]) * fVar19));
    local_124 = ((((a[0] * fVar18 * a[0xe] + a[0xc] * fVar9 +
                   a[8] * a[2] * a[0xd]) - a[2] * a[9] * local_e8) -
                 fVar21 * a[0]) - a[1] * local_94 * fVar13) * fVar19;
    fVar13 = -((((((a[4] * fVar18 * a[0xe] + local_d4 * a[0xc] +
                               a[6] * fVar13 * a[0xd]) -
                              a[6] * a[9] * a[0xc]) - fVar21 * a[4]) -
                            a[5] * a[0xe] * fVar13) * fVar19));
  }

 inverse.value[11]=fVar23;inverse.value[12]=fVar13;inverse.value[13]=local_124;inverse.value[14]=fVar14;inverse.value[15]=fVar25;
 for(float value:inverse.value)if(!finite(value))return false;return true;
}
static bool orientedBoxContact(const Math::Vector3d endpoints[2],const Common::Array<float> &data,SphereSweepContact &contact,bool &hit){
 CollisionTransform matrix;for(uint i=0;i<16;++i)matrix.value[i]=data[i];CollisionTransform inverse;if(!orientedInverse(matrix,inverse))return false;
 const auto extent=dataPoint(data,16);if(extent.x()<0 || extent.y()<0 || extent.z()<0)return false;CollisionBox box;box.minimum=extent*-1;box.maximum=extent;
 const Math::Vector3d local[]={transform(inverse,endpoints[0],true),transform(inverse,endpoints[1],true)};
 SphereSweepContact next;bool found=false;const auto delta=endpoints[1]-endpoints[0];const bool tiny=dot(delta,delta)<=.0010000000474974513f;
 if(tiny){if(!pointBox(box,local[0],next,found))return false;}else if(!boxContact(local,box,next,found))return false;
 if(!found){hit=false;return true;}next.point=transform(matrix,next.point,true);next.normal=transform(matrix,next.normal,false);float norm=sqrtf(dotXY(next.normal,next.normal));if(norm>=1.1920928955078125e-7f)next.normal=scaled(next.normal,1.f/norm);
 if(tiny){next.normal=next.normal*-1;next.point=endpoints[0];next.travel=0;}contact=next;hit=true;return vector(next.point) && vector(next.normal);
}
static float axisDistance(const Math::Vector3d &a,const Math::Vector3d &u,const Math::Vector3d &b,const Math::Vector3d &v,float &alongA,float &alongB){
 const auto relative=a-b;const float cosine=dotXY(u,v),q=dot(relative,v),p=dot(b-a,u),det=1-mul(cosine,cosine);
 if(det>.0010000000474974513f){const float inverse=1.f/det;alongA=mul(mul(q,cosine)+p,inverse);alongB=mul(q+mul(p,cosine),inverse);}
 else{alongA=0;alongB=q;const auto residual=relative-scaled(v,q);const float squared=dot(residual,residual);if(squared>=0)return squared;}
 const auto difference=(scaled(u,alongA)+a)-(scaled(v,alongB)+b);return dot(difference,difference);
}
static bool triangleContact(const Math::Vector3d endpoints[2],const Common::Array<float> &data,SphereSweepContact &contact,bool &hit){
 const Math::Vector3d v[]={dataPoint(data,0),dataPoint(data,4),dataPoint(data,8)};const auto ab=v[1]-v[0],ac=v[2]-v[0];
 Math::Vector3d normal=Math::Vector3d::crossProduct(ab,ac);float magnitude=sqrtf(dot(normal,normal));if(magnitude>=1.1920928955078125e-7f)normal=scaled(normal,1.f/magnitude);
 const auto delta=endpoints[1]-endpoints[0];const float length=sqrtf(dot(delta,delta)),denominator=dot(normal,delta),side=dot(normal,endpoints[0])-dot(normal,v[0]);
 SphereSweepContact next;
 if(denominator<=-.000009999999747378752f || denominator>=.000009999999747378752f){
  const float fraction=mul(-1.f/denominator,side);if(fraction<0 || fraction>1){hit=false;return true;}
  next.point=scaled(delta,fraction)+endpoints[0];next.normal=side<0 ? normal:normal*-1;next.travel=mul(fraction,length);
  for(uint e=0;e<3;++e){const auto edge=v[(e+1)%3]-v[e],r=v[e]-next.point;
   const Math::Vector3d cross(mul(edge.z(),r.y())-mul(edge.y(),r.z()),mul(edge.x(),r.z())-mul(edge.z(),r.x()),mul(edge.y(),r.x())-mul(edge.x(),r.y()));
   if(dotXY(cross,normal)<-.009999999776482582f){hit=false;return true;}}
 }else{
  if(side>.0010000000474974513f){hit=false;return true;}Math::Vector3d direction;float norm;if(!unit(delta,direction,norm))return false;
  float best=3.4028234663852886e+38f;bool found=false;
  for(uint e=0;e<3;++e){Math::Vector3d edge;float edgeLength;if(!unit(v[(e+1)%3]-v[e],edge,edgeLength))return false;
   float alongA,alongB;const float squared=axisDistance(endpoints[0],direction,v[e],edge,alongA,alongB);
   if(squared<best && alongA>=0 && alongA<=length && alongB>=0 && alongB<=edgeLength){found=true;best=squared;next.point=scaled(edge,alongB)+v[e];next.normal=direction;next.travel=alongA;}}
  if(!found){hit=false;return true;}
 }
 next.hit=true;contact=next;hit=true;return true;
}
bool accumulateCollisionLineCustom(const CollisionLineCustomShape &shape,const CollisionPreparedLine &query,CollisionLineCustomSelection &state,bool &accepted){
 if(!vector(query.endpoints[0]) || !vector(query.endpoints[1]) || !finite(state.selected.fraction) || !finite(state.separation))return false;
 uint required=0;switch(shape.kind){case 4:case 5:required=4;break;case 6:case 19:required=9;break;case 7:required=7;break;case 8:required=19;break;case 11:required=11;break;case 20:required=1;break;default:return false;}
 if(shape.data.size()<required)return false;for(uint i=0;i<required;++i)if(!finite(shape.data[i]))return false;
 SphereSweepContact contact;contact.separation=3.4028234663852886e+38f;bool hit=false;
 if(shape.kind==5){if(!sweepSegmentSphere(query.endpoints[0],query.endpoints[1],dataPoint(shape.data,0),shape.data[3],contact,hit))return false;}
 else if(shape.kind==6 || shape.kind==19){CollisionCapsule capsule;capsule.start=dataPoint(shape.data,0);capsule.end=dataPoint(shape.data,4);capsule.radius=shape.data[8];if(!sweepSegmentCapsule(query.endpoints[0],query.endpoints[1],capsule,contact,hit))return false;}
 else if(shape.kind==7){CollisionBox box;box.minimum=dataPoint(shape.data,0);box.maximum=dataPoint(shape.data,4);if(!boxContact(query.endpoints,box,contact,hit))return false;}
 else if(shape.kind==8){if(!orientedBoxContact(query.endpoints,shape.data,contact,hit))return false;}
 else if(shape.kind==11){if(!triangleContact(query.endpoints,shape.data,contact,hit))return false;}
 else{CollisionPlane plane;plane.normal=shape.kind==20 ? Math::Vector3d(0,1,0):dataPoint(shape.data,0);plane.offset=shape.data[shape.kind==20 ? 0:3];
  if(shape.kind==20 && fabsf(query.endpoints[1].y()-query.endpoints[0].y())<.0010000000474974513f){accepted=false;return true;}
  if(!planeContact(query.endpoints,plane,contact,hit))return false;}
 if(!hit){accepted=false;return true;}const auto delta=query.endpoints[1]-query.endpoints[0];const float length=sqrtf(dot(delta,delta));const float fraction=length>0 ? contact.travel/length:0;
 bool selected=false;if(!acceptCollisionLineCustom(state.separation,state.selected.fraction,contact.separation,fraction,selected))return false;if(!selected){accepted=false;return true;}
 auto next=state;next.selected.point=contact.point;next.selected.normal=contact.normal*-1;next.selected.plane.normal=next.selected.normal;next.selected.plane.offset=-dotXY(next.selected.normal,contact.point);next.selected.fraction=fraction;next.selected.hit=true;
 next.separation=contact.separation;next.travel=contact.travel;next.initialContact=next.customScope=next.travelAssigned=true;state=next;accepted=true;return true;
}
} }
