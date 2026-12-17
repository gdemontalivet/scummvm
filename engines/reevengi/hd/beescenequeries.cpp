/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/beescenequeries.h"
#include <cmath>
namespace Reevengi { namespace HD {
CollisionExtendedQuery sourceBeePathLineProfile(){
 CollisionExtendedQuery profile;profile.filter.options=15;
 profile.filter.groupMask=profile.filter.bucketMask=1;return profile;
}
void prepareBeePathLineProfile(CollisionExtendedQuery &profile){
 profile.filter.groupMask=profile.filter.bucketMask=1;profile.filter.triangleMask=0x100;profile.c8=true;
}
static float product(float a,float b){volatile float result=a*b;return result;}
bool sourceBeeArea(uint32 profile,const Math::Vector3d &point,bool &inside){
 static const float quads[5][4][2]={
  {{-835,-1068},{-835,-676},{180,-676},{180,-1068}},
  {{77,-784},{77,-220},{370,-220},{370,-784}},
  {{253,-268},{253,394},{1260,394},{1260,-268}},
  {{355,470},{355,630},{1130,630},{1130,470}},
  {{-145,40},{-145,350},{145,350},{145,40}}
 };
 if(profile<0xcce3d0 || profile>0xcce4d0 || ((profile-0xcce3d0)%64)!=0 ||
  !std::isfinite(point.x()) || !std::isfinite(point.y()) || !std::isfinite(point.z()))return false;
 const auto &p=quads[(profile-0xcce3d0)/64];
 const float z=point.z()-p[0][1],x=point.x()-p[0][0];bool result=false;
 if(product(p[1][0]-p[0][0],z)<=product(p[1][1]-p[0][1],x) &&
  product(p[3][1]-p[0][1],x)<=product(p[3][0]-p[0][0],z)){
  const float dx=point.x()-p[2][0],dz=point.z()-p[2][1];
  result=product(p[1][1]-p[2][1],dx)<=product(p[1][0]-p[2][0],dz) &&
   product(p[3][0]-p[2][0],dz)<=product(p[3][1]-p[2][1],dx);
 }
 inside=result;return true;
}
bool BeeSceneQueries::actors(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked){
 RouteActorQueryResult result;if(!queryRouteActors(_actors,from,to,result))return false;
 blocked=result.hit;return true;
}
bool BeeSceneQueries::probe(const Math::Vector3d &from,const Math::Vector3d &to,CollisionSceneSegmentResult &result)const{
 return queryCollisionSceneSegment(_scene,_profile,_notification,_config,from,to,_traversal,_publication,result);
}
bool BeeSceneQueries::bodyHeight(float referenceY,const Math::Vector3d &requested,BeeHeightContact &result)const{
 if(!std::isfinite(referenceY))return false;
 Math::Vector3d from=requested;from.y()=referenceY+5.f;
 CollisionPreparedLine line;if(!prepareCollisionLine(from,requested,false,false,_config,line))return false;
 auto profile=_profile;profile.filter.triangleMask|=0x8000;profile.filter.bucketMask=1;profile.c8=true;profile.shape=&line;
 CollisionLineSceneResult selected;uint32 returned=0;
 if(!queryCollisionLineScene(_scene,profile,_config.padding,_traversal,selected,returned))return false;
 class AbsentOwner:public CollisionLineScenePublicationHost {
 public:
  bool notifyPrimaryLineSceneSelection(CollisionLineSceneIdentity &,bool &,uint32)override{return false;}
  bool notifyFallbackLineSceneSelection(CollisionLineSceneResult &,bool &,uint32)override{return false;}
  bool finalLineSceneCategory(const CollisionLineSceneIdentity &,uint32 &)override{return false;}
 } absent;
 uint32 classification=0;
 if(!publishCollisionLineSceneContact(_scene,_config.rules,_notification,_publication ? *_publication:absent,selected,classification))return false;
 auto next=result;next.classification=classification;next.height=-10000;
 if(classification){next.height=selected.contact.selected.point.y();next.normal=selected.contact.selected.normal;}
 result=next;return true;
}
bool BeeSceneQueries::segment(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &point){
 CollisionSceneSegmentResult result;if(!probe(from,to,result))return false;
 hit=result.classification!=0;point=result.point;return true;
}
bool BeeSceneQueries::cached(const RouteGraph *graph,const Math::Vector3d &position,const Math::Vector3d &target,
 CrowRouteState &state,Math::Vector3d &waypoint){
 return selectCachedActorRoute(graph,_room,position,target,*this,state,waypoint);
}
bool BeeSceneQueries::prediction(const RouteGraph &graph,const Math::Vector3d &position,const Math::Vector3d &feet,
 CrowRouteState &state,Math::Vector3d &waypoint){
 return selectCrowRoute(graph,_room,position,feet,_filter,*this,state,waypoint);
}
} }
