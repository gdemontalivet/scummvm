/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "lisabodyqueries.h"
#include "lisamslaudio.h"
#include <cmath>
namespace Reevengi { namespace HD { namespace {
float product(float a,float b){volatile float v=a*b;return v;}
class Absent:public CollisionLineScenePublicationHost {
 bool notifyPrimaryLineSceneSelection(CollisionLineSceneIdentity &,bool &,uint32)override{return false;}
 bool notifyFallbackLineSceneSelection(CollisionLineSceneResult &,bool &,uint32)override{return false;}
 bool finalLineSceneCategory(const CollisionLineSceneIdentity &,uint32 &)override{return false;}
};
} //namespace
bool sourceLisaHeightBand(const Math::Vector3d&p,int32 &out){if(!std::isfinite(p.y()))return false;volatile float productY=p.y()*.019999999552965164f;const float v=productY+.125f;if(!(v>=-2147483648.f&&v<2147483648.f))return false;out=int32(v);return true;}
bool sourceLisaArea(uint32 profile,const Math::Vector3d&p,bool &inside){
 if(profile!=0xccf5e0||!std::isfinite(p.x())||!std::isfinite(p.z()))return false;
 static const float q[4][2]={{-1900,-1650},{-1900,-760},{-1300,-760},{-1300,-1650}};
 const float x=p.x()-q[0][0],z=p.z()-q[0][1],dx=p.x()-q[2][0],dz=p.z()-q[2][1];
 inside=product(q[1][0]-q[0][0],z)<=product(q[1][1]-q[0][1],x)&&product(q[3][1]-q[0][1],x)<=product(q[3][0]-q[0][0],z)&&product(q[1][1]-q[2][1],dx)<=product(q[1][0]-q[2][0],dz)&&product(q[3][0]-q[2][0],dz)<=product(q[3][1]-q[2][1],dx);return true;
}
bool LisaBodySceneQueries::line(const CollisionExtendedQuery&p,const Math::Vector3d&a,const Math::Vector3d&b,bool tiny,LisaGroundHit&out)const{
 LisaGroundHit next=out;
 if(tiny){CollisionSceneSegmentResult s;s.normal=out.normal;if(!queryCollisionSceneSegment(_room.lineScene,p,_notification,_config,a,b,_traversal,_publication,s))return false;next.classification=s.classification;next.point=s.point;next.normal=s.normal;if(s.classification)next.category=s.selected.contact.selected.category;out=next;return true;}
 CollisionPreparedLine line;if(!prepareCollisionLine(a,b,false,false,_config,line))return false;auto profile=p;profile.shape=&line;CollisionLineSceneResult selected;uint32 returned=0;
 if(!queryCollisionLineScene(_room.lineScene,profile,_config.padding,_traversal,selected,returned))return false;Absent absent;uint32 classified=0;
 if(!publishCollisionLineSceneContact(_room.lineScene,_config.rules,_notification,_publication?*_publication:absent,selected,classified))return false;
 next.classification=classified;if(classified){next.point=selected.contact.selected.point;next.normal=selected.contact.selected.normal;next.category=selected.contact.selected.category;}out=next;return true;
}
bool LisaBodySceneQueries::sphere(const CollisionExtendedQuery&p,const Math::Vector3d&a,const Math::Vector3d&b,float radius,Math::Vector3d&out)const{
 if(p.overrideShape||p.registryOverride||p.geometryOverride||p.primitiveFilter||p.filter.owner)return false;
 auto profile=sourceYawnConstructedRootSphereProfile();profile.filter=p.filter;profile.c8=p.c8;profile.c9=p.c9;YawnSceneSphere query(_room,_manager,profile,_frames);bool changed=false;return query.sweep(a,b,radius,out,changed);
}
bool LisaBodySceneQueries::floorHeight(const CollisionExtendedQuery&p,float reach,const Math::Vector3d&point,float&height,Math::Vector3d&normal)const{
 if(!std::isfinite(reach))return false;auto a=point,b=point;a.y()+=50;b.y()-=reach;auto profile=p;profile.filter.triangleMask|=0x8000;profile.filter.bucketMask=1;profile.c8=true;LisaGroundHit hit;hit.normal=normal;
 if(!line(profile,a,b,false,hit))return false;const float value=hit.classification?hit.point.y():-10000.f;if(hit.classification)normal=hit.normal;height=value;return true;
}
bool LisaBodySceneQueries::soundRoomScale(const Math::Vector3d&camera,const Math::Vector3d&sound,float&out)const{
 CollisionExtendedQuery profile;profile.filter.options=15;profile.filter.groupMask=2;profile.filter.triangleMask=0x400;profile.filter.bucketMask=1;
 LisaGroundHit first,reverse;
 if(!line(profile,camera,sound,true,first))return false;
 if(first.classification&&!line(profile,sound,camera,true,reverse))return false;
 LisaMslAudioRoomHit a,b;a.hit=first.classification!=0;a.position=first.point;b.hit=reverse.classification!=0;b.position=reverse.point;
 float scale;if(!evaluateLisaMslRoomScale(camera,a,b,scale))return false;out=scale;return true;
}
} }
