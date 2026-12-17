/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawnactor.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool finiteBody(float value){return std::isfinite(value);}
bool advanceYawnBodyDimensions(YawnBodyDimensions &body) {
 if(!body.updates)return true;
 if(body.updates==(-2147483647-1) || !finiteBody(body.radius) || !finiteBody(body.offset) ||
    !finiteBody(body.targetRadius) || !finiteBody(body.targetOffset))return false;
 const float weight=1.f/float(body.updates);
 // Keep the original scalar SSE subtraction/product/addition boundaries.
 volatile float radiusDelta=(body.targetRadius-body.radius)*weight;
 volatile float offsetDelta=(body.targetOffset-body.offset)*weight;
 const float radius=radiusDelta+body.radius,offset=offsetDelta+body.offset;
 if(!finiteBody(radius) || !finiteBody(offset))return false;
 body.radius=radius;body.offset=offset;--body.updates;return true;
}
bool advanceYawnActorBase(YawnActorBaseState &state,YawnActorBaseHost &host) {
 auto next=state;
 for(uint i=0;i<2;++i) {
  if(next.boneIds[i]==0xffffffffU)continue;
  Math::Vector3d point;bool present=false;
  if(!host.actorBaseBone(byte(next.boneIds[i]),point,present))return false;
  if(!present)continue;
  for(uint axis=0;axis<3;++axis)if(!std::isfinite(point.getData()[axis]))return false;
  next.points[i]=Math::Vector4d(point.x(),point.y(),point.z(),0);
 }
 state=next;return true;
}
} }
