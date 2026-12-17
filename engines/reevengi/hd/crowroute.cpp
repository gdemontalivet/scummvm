/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/crowroute.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool validPoint(const Math::Vector3d &p){return fabsf(p.x())<=100000 && fabsf(p.y())<=100000 && fabsf(p.z())<=100000;}
static float product(float a,float b){volatile float value=a*b;return value;}
static float distanceSquared(const Math::Vector3d &a,const Math::Vector3d &b,bool planar=false){
 const float x=a.x()-b.x(),y=a.y()-b.y(),z=a.z()-b.z();
 return planar ? product(x,x)+product(z,z) : (product(x,x)+product(y,y))+product(z,z);
}
static bool validNode(const RouteGraph &g,int n){return n>=0 && uint(n)<g.points.size();}
static bool nearest(const RouteGraph &g,uint room,const Math::Vector3d &p,CrowRouteQueries &q,int &index){
 uint order[32];float distance[32];const uint count=g.points.size();
 if(!count){index=-1;return true;}
 for(uint i=0;i<count;++i){
  const float d=distanceSquared(p,g.points[i].position);uint at=i;
  // Strict comparison preserves the source bubble sort's order on equal ties.
  while(at && d<distance[at-1]){order[at]=order[at-1];distance[at]=distance[at-1];--at;}
  order[at]=i;distance[at]=d;
 }
 index=order[0];
 if(room==0x114 || room==0x117 || room==0x300 || room==0x301 || room==0x302 || room==0x315)return true;
 for(uint i=0;i<count;++i){bool blocked;if(!q.required(p,g.points[order[i]].position,blocked))return false;if(!blocked){index=order[i];break;}}
 return true;
}
static bool begin(const RouteGraph &g,uint room,const Math::Vector3d &p,const Math::Vector3d &target,CrowRouteQueries &q,CrowRouteState &s,Math::Vector3d &out){
 if(!nearest(g,room,p,q,s.current) || !nearest(g,room,target,q,s.destination))return false;
 s.start=s.current;const int next=g.next[s.current*g.points.size()+s.destination];
 const auto &point=validNode(g,next) ? g.points[next].position:target;
 if(next!=s.current){bool blocked;if(!q.required(p,point,blocked))return false;if(!blocked)s.current=next;}
 out=validNode(g,s.current) ? g.points[s.current].position:target;return true;
}
static bool segmentBlocked(const Math::Vector3d &from,const Math::Vector3d &to,const CrowRouteFilter &filter,CrowRouteQueries &q,bool &blocked){
 Math::Vector3d hitPoint;bool hit;if(!q.segment(from,to,hit,hitPoint))return false;
 if(hit && filter.limited && !validPoint(hitPoint))return false;
 blocked=hit && (!filter.limited || sqrtf(distanceSquared(hitPoint,from))<=filter.range);return true;
}
bool CrowRouteObstructionQueries::required(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked){
 if(_room>0xffff || !validPoint(from) || !validPoint(to) || !(_filter.range>=0 && _filter.range<=100000))return false;
 bool result=false;
 if(_room!=0x107){
  if(!actors(from,to,result))return false;
  if(!result && !actors(to,from,result))return false;
 }
 if(!result){
  auto start=from,end=to;start.y()+=25;end.y()+=25;
  if(!segmentBlocked(start,end,_filter,*this,result))return false;
  if(!result && !segmentBlocked(end,start,_filter,*this,result))return false;
 }
 blocked=result;return true;
}
bool intersectCrowRouteTriangle(const Math::Vector3d &a,const Math::Vector3d &b,const Math::Vector3d &c,const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &out){
 if(!validPoint(a) || !validPoint(b) || !validPoint(c) || !validPoint(from) || !validPoint(to))return false;
 const float ux=b.x()-a.x(),uy=b.y()-a.y(),uz=b.z()-a.z(),vx=c.x()-b.x(),vy=c.y()-b.y(),vz=c.z()-b.z();
 const float nx=product(vz,uy)-product(vy,uz),ny=product(vx,uz)-product(vz,ux),nz=product(vy,ux)-product(vx,uy);
 const float sx=from.x()-a.x(),sy=from.y()-a.y(),sz=from.z()-a.z();
 const float startPlane=(product(ny,sy)+product(nx,sx))+product(nz,sz);
 const float endPlane=(product(to.y()-a.y(),ny)+product(to.x()-a.x(),nx))+product(to.z()-a.z(),nz);
 bool result=false;Math::Vector3d point=out;
 if(product(endPlane,startPlane)<=0){
  const float dx=to.x()-from.x(),dy=to.y()-from.y(),dz=to.z()-from.z();
  const float edge0=(product(product(dz,uy)-product(dy,uz),sx)+product(product(dx,uz)-product(dz,ux),sy))+product(product(dy,ux)-product(dx,uy),sz);
  const float edge1=(product(product(dx,vz)-product(dz,vx),from.y()-b.y())+product(product(dz,vy)-product(dy,vz),from.x()-b.x()))+product(product(dy,vx)-product(dx,vy),from.z()-b.z());
  const float wx=a.x()-c.x(),wy=a.y()-c.y(),wz=a.z()-c.z();
  const float edge2=(product(product(dx,wz)-product(dz,wx),from.y()-c.y())+product(product(dz,wy)-product(dy,wz),from.x()-c.x()))+product(product(dy,wx)-product(dx,wy),from.z()-c.z());
  if(edge0<0 || edge1<0 || edge2<0)point=to;
  else{
   const float denominator=(product(dy,ny)+product(dx,nx))+product(dz,nz);
   const float fraction=product(-1.f/denominator,startPlane);
   // Source COMISS/JA rejects only ordered out-of-range values. Its
   // coplanar0/0 result therefore reaches the endpoint-hit branch.
   if(!(fraction>1 || fraction<0)){
    const float base=(product(ny,a.y())+product(nx,a.x()))+product(nz,a.z());
    const float first=((product(ny,from.y())+product(nx,from.x()))+product(nz,from.z()))-base;
    const float last=((product(ny,to.y())+product(nx,to.x()))+product(nz,to.z()))-base;
    if(product(last,first)<0){
     const float startWeight=fabsf(last)/(fabsf(first)+fabsf(last)),endWeight=1-startWeight;
     point.x()=product(endWeight,to.x())+product(startWeight,from.x());point.y()=product(endWeight,to.y())+product(startWeight,from.y());point.z()=product(startWeight,from.z())+product(endWeight,to.z());
    }else point=to;
    result=true;
   }
  }
 }
 hit=result;out=point;return true;
}
static bool resume(const RouteGraph &g,uint room,const Math::Vector3d &p,const Math::Vector3d &target,const CrowRouteFilter &filter,CrowRouteQueries &q,CrowRouteState &s,Math::Vector3d &out){
 if(!validNode(g,s.current) || !validNode(g,s.destination))return false;
 s.flags|=2;const auto &current=g.points[s.current].position;const float distance=distanceSquared(p,current,true);
 auto from=p,to=current;from.y()+=25;to.y()+=25;bool blocked;
 if(!segmentBlocked(from,to,filter,q,blocked))return false;
 if(!blocked && !segmentBlocked(to,from,filter,q,blocked))return false;
 if(blocked)return begin(g,room,p,target,q,s,out);
 const int next=g.next[s.current*g.points.size()+s.destination];const auto &point=validNode(g,next) ? g.points[next].position:current;
 bool advance=distance<2500;
 if(!advance && distance<10000){if(!q.required(p,point,blocked))return false;advance=!blocked;}
 if(advance){
  if(s.current==s.destination)return begin(g,room,p,target,q,s,out);
  s.current=next;out=point;
 }else out=current;
 return true;
}
bool selectCrowRoute(const RouteGraph &g,uint room,const Math::Vector3d &p,const Math::Vector3d &target,const CrowRouteFilter &filter,CrowRouteQueries &q,CrowRouteState &state,Math::Vector3d &waypoint){
 const uint n=g.points.size();
 if(room>0xffff || n>32 || g.next.size()!=n*n || !validPoint(p) || !validPoint(target) || !(filter.range>=0 && filter.range<=100000))return false;
 for(const auto &point:g.points)if(!validPoint(point.position))return false;
 for(const int8 next:g.next)if(next< -1 || next>=int(n))return false;
 auto s=state;Math::Vector3d out=target;bool blocked=false;
 if(s.enabled && n && !q.required(p,target,blocked))return false;
 if(s.enabled && n && blocked){
  s.flags|=1;
  if(!s.cached){s.flags|=3;if(!begin(g,room,p,target,q,s,out))return false;s.cached=true;}
  else if(!resume(g,room,p,target,filter,q,s,out))return false;
 }else{s.flags|=4;s.cached=false;}
 state=s;waypoint=out;return true;
}
bool selectCachedActorRoute(const RouteGraph *graph,uint room,const Math::Vector3d &p,const Math::Vector3d &target,CrowRouteQueries &q,CrowRouteState &s,Math::Vector3d &waypoint){
 // Hidden actors can retain a root at1e6. Avoid the ordinary crow world's
 // smaller bound, while still refusing nonfinite/overflowing query inputs.
 for(const auto &point:{p,target})for(float v:{point.x(),point.y(),point.z()})if(!(fabsf(v)<1e9f))return false;
 if(room>0xffff || s.current< -128 || s.current>127 || s.destination< -128 || s.destination>127 || s.start< -128 || s.start>127)return false;
 if(graph){
  const uint n=graph->points.size();if(n>32 || graph->next.size()!=n*n)return false;
  for(const auto &point:graph->points)if(!validPoint(point.position))return false;
  for(int next:graph->next)if(next< -1 || next>=int(n))return false;
 }
 const auto saved=s;auto refuse=[&](){s=saved;return false;};
 bool blocked=false;if(graph && !q.required(p,target,blocked))return refuse();
 if(graph && blocked){
  s.flags|=3;
  int start=s.start;
  if(!(s.flags&0x10)){s.flags|=0x10;if(!nearest(*graph,room,p,q,start))return refuse();}
  s.current=s.start=start;
  int destination;if(!nearest(*graph,room,target,q,destination))return refuse();s.destination=destination;
  if(s.current!=-1 && s.destination!=-1){
   const int index=s.current*int(graph->points.size())+s.destination;
   if(index>=0 && uint(index)<graph->next.size()){
    const int next=graph->next[index];
    const auto &current=validNode(*graph,s.current) ? graph->points[s.current].position:target;
    bool advance=distanceSquared(p,current,true)<625;
    if(!advance && next!=s.current){
     const auto &point=validNode(*graph,next) ? graph->points[next].position:target;
     if(!q.required(p,point,blocked))return refuse();advance=!blocked;
    }
    if(advance)s.current=next;
   }
   waypoint=validNode(*graph,s.current) ? graph->points[s.current].position:target;return true;
  }
 }
 s.flags|=4;s.cached=false;waypoint=target;return true;
}
} }
