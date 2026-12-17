/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawnscenequery.h"
namespace Reevengi { namespace HD {
CollisionExtendedQuery sourceYawnPathLineProfile(){
 CollisionExtendedQuery profile;profile.filter.options=15;profile.filter.groupMask=profile.filter.bucketMask=1;
 return profile;
}
bool YawnSceneLineQueries::pathResult(const Math::Vector3d &from,const Math::Vector3d &to,CollisionSceneSegmentResult &result)const {
 return queryCollisionSceneSegment(_scene,_path,_notification,_config,from,to,_traversal,_publication,result);
}
bool YawnSceneLineQueries::path(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &normal)const {
 CollisionSceneSegmentResult result;result.normal=normal;
 if(!pathResult(from,to,result))return false;
 hit=result.classification!=0;normal=result.normal;return true;
}
bool YawnSceneLineQueries::route(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &point)const {
 CollisionSceneSegmentResult result;
 if(!pathResult(from,to,result))return false;
 hit=result.classification!=0;point=result.point;return true;
}
bool YawnSceneLineQueries::visibility(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit)const {
 auto profile=sourceYawnPathLineProfile();profile.filter.triangleMask=0x200;
 CollisionLineSceneNotification notification;notification.bound=true;CollisionSceneSegmentResult result;
 if(!queryCollisionSceneSegment(_scene,profile,notification,_config,from,to,_traversal,_publication,result))return false;
 hit=result.classification!=0;return true;
}
} }
