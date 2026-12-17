/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/roofedpassageassets.h"
#include "engines/reevengi/hd/render.h"
#include "common/file.h"
#include "common/fs.h"
#include "math/quat.h"
#include <cmath>
namespace Reevengi { namespace HD {
bool roofedPassageDisplayOffset(uint cut,const RoomProjection &projection,uint width,uint height,const Math::Vector3d &sourceOrigin,Math::Vector3d &offset){
 // Socket centres in the installed800x600 baked views. The authored normal
 // actor pose does not register with all these paintings through one native
 // perspective transform. Keep its orientation/size/depth and register the
 // centre, rather than changing logical source coordinates or camera data.
 float x=0,y=0;
 switch(cut){case 2:x=350.5f;y=232.f;break;case 3:x=304.f;y=229.5f;break;case 4:x=170.5f;y=294.f;break;default:offset=Math::Vector3d();return true;}
 if(!width || !height)return false;
 return projection.alignScreenPoint(sourceOrigin,x*width/800.f,y*height/600.f,offset);
}
bool loadRoofedPassageDisplay(const Common::Path &game,RoofedPassageDisplayAssets &assets,Common::String &error){
 RoofedPassageDisplayAssets next;Common::File file;ArcIndex archive;
 if(!file.open(Common::FSNode(game.join("nativePC/arc/model/item/i053p.arc")))){error="Original Stone & Metal Object display archive is missing";return false;}
 if(!archive.load(file,error) || !loadSceneActorModel(file,archive,"model\\item\\i053\\i053p",next.model,error))return false;
 next.loaded=true;assets=next;error.clear();return true;
}
bool poseRoofedPassageDisplay(const RoofedPassageDisplayAssets &assets,const Math::Vector3d &position,
 const Math::Vector3d &euler,Common::Array<Math::Vector3d> &pose,Common::Array<Math::Vector3d> &normals,Common::String &error){
 if(!assets.loaded){error="Roofed passage display has no original model owner";return false;}
 for(uint i=0;i<3;++i)if(!std::isfinite(position.getData()[i]) || !std::isfinite(euler.getData()[i])){error="Nonfinite roofed passage display transform";return false;}
 // 78d510 uses the same Ry*Rx*Rz actor orientation as the library props.
 const float sx=sinf(euler.x()),cx=cosf(euler.x()),sy=sinf(euler.y()),cy=cosf(euler.y()),sz=sinf(euler.z()),cz=cosf(euler.z());
 Math::Matrix4 rotation;rotation.setToIdentity();
 rotation(0,0)=cy*cz+sy*sx*sz;rotation(0,1)=-cy*sz+sy*sx*cz;rotation(0,2)=sy*cx;
 rotation(1,0)=cx*sz;rotation(1,1)=cx*cz;rotation(1,2)=-sx;
 rotation(2,0)=-sy*cz+cy*sx*sz;rotation(2,1)=sy*sz+cy*sx*cz;rotation(2,2)=cy*cx;
 const Math::Quaternion q(rotation);SceneActorTransform actor;actor.position=position;actor.rotation=Math::Vector4d(q.x(),q.y(),q.z(),q.w());
 SceneActorRoot root;MotionClip absent;Common::Array<Math::Vector3d> nextPose,nextNormals;
 if(!poseSceneActor(assets.model,absent,0,root,actor,nextPose,error,nullptr,&nextNormals))return false;
 pose=nextPose;normals=nextNormals;error.clear();return true;
}
} }
