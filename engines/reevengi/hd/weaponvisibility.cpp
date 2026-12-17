/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/weaponvisibility.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool finite(const Math::Vector3d &point){
 return std::isfinite(point.x()) && std::isfinite(point.y()) && std::isfinite(point.z());
}
bool prepareWeaponVisibilityOrigin(const Math::Vector3d &feet,byte animationId,
 const Common::Array<PlayerBone> &bones,const Common::Array<Math::Matrix4> &pose,Math::Vector3d &origin){
 if(!finite(feet) || bones.size()!=pose.size())return false;
 auto next=feet;bool found=false;
 for(uint b=0;b<bones.size();++b)if(bones[b].animationId==animationId){
  if(found)return false;found=true;
  next.y()=feet.y()+pose[b].getPosition().y();
 }
 if(!finite(next))return false;origin=next;return true;
}
bool WeaponSceneVisibility::targetClear(uint,const Math::Vector3d &origin,const Math::Vector3d &midpoint,bool &clear) const {
 if(!finite(origin) || !finite(midpoint))return false;
 const auto movement=midpoint-origin;
 volatile float yy=movement.y()*movement.y(),xx=movement.x()*movement.x(),zz=movement.z()*movement.z();
 if((yy+xx)+zz<1.1920928955078125e-7f){clear=true;return true;}
 CollisionPreparedLine line;if(!prepareCollisionLine(origin,midpoint,false,false,_config,line))return false;
 CollisionExtendedQuery query;query.shape=&line;query.filter.options=15;
 query.filter.groupMask=2;query.filter.bucketMask=1;query.filter.triangleMask=0x400;
 CollisionLineSceneResult selected;uint32 traversed=0;
 if(!queryCollisionLineScene(_scene,query,_config.padding,_traversal,selected,traversed))return false;
 // The source caller tests the FULL published classification, not traversal
 // bits or a guessed returned-owner exception. The constructor proves that
 // this temporary profile has no notification owner or handlers.
 class NoCallbacks:public CollisionLineScenePublicationHost {
 public:
  bool notifyPrimaryLineSceneSelection(CollisionLineSceneIdentity &,bool &,uint32)override{return false;}
  bool notifyFallbackLineSceneSelection(CollisionLineSceneResult &,bool &,uint32)override{return false;}
  bool finalLineSceneCategory(const CollisionLineSceneIdentity &,uint32 &)override{return false;}
 } absent;
 CollisionLineSceneNotification notification;notification.bound=true;uint32 classification=0;
 if(!publishCollisionLineSceneContact(_scene,_config.rules,notification,_publication ? *_publication:absent,selected,classification))return false;
 clear=classification==0;return true;
}
} }
