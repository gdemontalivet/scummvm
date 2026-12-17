/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cabinledge.h"
#include "engines/reevengi/hd/room.h"
#include <cmath>
namespace Reevengi { namespace HD {
Math::Vector3d cabinLedgeRoot(const Math::Vector3d&root,float yaw){
 const float s=sinf(yaw),c=cosf(yaw);return Math::Vector3d(root.x()*c+root.z()*s,root.y(),root.z()*c-root.x()*s);
}
bool findCabinLedge(const SceneMesh&mesh,const Common::Array<MotionClip>&motions,const Math::Vector3d&position,float yaw,CabinLedge&out){
 if(motions.size()<=7||!std::isfinite(yaw)||position.z()<125||position.z()>220)return false;
 // Recover the physical seam from the actual SBC, including its lower/upper
 // endpoints. Never create traversal over a missing/changed wall or floor.
 bool seam=false;float x=0;
 for(const auto&t:mesh.triangles){const auto&a=mesh.vertices[t.vertex[0]],b=mesh.vertices[t.vertex[1]],c=mesh.vertices[t.vertex[2]];
  if(fabsf(a.x()+301.9187f)>.01f||fabsf(a.x()-b.x())>.001f||fabsf(a.x()-c.x())>.001f)continue;
  const float low=MIN(a.y(),MIN(b.y(),c.y())),high=MAX(a.y(),MAX(b.y(),c.y()));
  if(fabsf(low)<.001f&&fabsf(high-100)<.001f&&MIN(a.z(),MIN(b.z(),c.z()))>=99.99f&&MAX(a.z(),MAX(b.z(),c.z()))>245){seam=true;x=a.x();break;}
 }
 if(!seam)return false;
 const bool down=fabsf(position.y()-100)<1,up=fabsf(position.y())<1;
 if(!down&&!up)return false;
 const float side=down?1.f:-1.f;
 if(fabsf(position.x()-(x+side*30))>16||sinf(yaw)*-side<.7071067f)return false;
 CabinLedge next;next.motion=down?7:6;next.yaw=down?-1.5707963705062866f:1.5707963705062866f;
 next.anchor=Math::Vector3d(x+side*30,down?100.f:0.f,position.z());
 const auto&clip=motions[next.motion];Math::Vector3d root;
 if(clip.frames<2||!rootTranslationDelta(clip,0,clip.frames-1,root)||fabsf(root.y()-(down?-100:100))>.01f)return false;
 next.landing=next.anchor+cabinLedgeRoot(root,next.yaw);
 float ground;
 if(!floorHeight(mesh,next.anchor.x(),next.anchor.z(),next.anchor.y(),1,1,ground)||fabsf(ground-next.anchor.y())>.01f||
    !floorHeight(mesh,next.landing.x(),next.landing.z(),next.landing.y(),1,1,ground)||fabsf(ground-next.landing.y())>.01f)return false;
 next.phase=1;out=next;return true;
}
} }
