/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionlineframe.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool finite(float x){return std::isfinite(x);}
static bool vector(const Math::Vector3d &v){return finite(v.x()) && finite(v.y()) && finite(v.z());}
static bool matrix(const CollisionTransform &m){for(float x:m.value)if(!finite(x))return false;return true;}
static float product(float a,float b){volatile float value=a*b;return value;}
static Math::Vector3d transformed(const CollisionTransform &m,const Math::Vector3d &v,bool point,bool xFirst=false){
 Math::Vector3d out;
 for(uint a=0;a<3;++a){
  const float x=product(v.x(),m.value[a]),y=product(v.y(),m.value[a+4]);
  float value=(xFirst ? x+y:y+x)+product(v.z(),m.value[a+8]);
  if(point)value+=m.value[a+12];out.getData()[a]=value;
 }
 return out;
}
static bool paddedBounds(const Math::Vector3d endpoints[2],const Math::Vector3d &padding,CollisionBox &box){
 for(uint a=0;a<3;++a){const float x=endpoints[0].getData()[a],y=endpoints[1].getData()[a];
  box.minimum.getData()[a]=MIN(x,y)-padding.getData()[a];box.maximum.getData()[a]=MAX(x,y)+padding.getData()[a];}
 return vector(box.minimum) && vector(box.maximum);
}
static bool validPadding(const Math::Vector3d &p){return vector(p) && p.x()>=0 && p.y()>=0 && p.z()>=0;}
CollisionLineConfig sourceCollisionLineConfig(){
 CollisionLineConfig config;config.rules.upperY=.5f;config.rules.middleY=.1736481785774231f;config.rules.lowerY=-.1736481785774231f;
 config.rules.masks[1]=0x80000000;config.shortRaySquared=9000000;config.padding=Math::Vector3d(1,1,1);return config;
}
static bool prepareDirection(CollisionPreparedLine &out,bool doubleReciprocal){
 out.query.origin=out.endpoints[0];out.query.movement=out.endpoints[1]-out.endpoints[0];
 const auto &v=out.query.movement;
 out.lengthSquared=(product(v.x(),v.x())+product(v.y(),v.y()))+product(v.z(),v.z());
 out.query.length=sqrtf(out.lengthSquared);
 if(!(out.query.length>0 && finite(out.query.length)))return false;
 const float reciprocal=doubleReciprocal ? float(1.0/sqrt(double(out.lengthSquared))):1.f/out.query.length;
 out.query.direction=Math::Vector3d(product(v.x(),reciprocal),product(v.y(),reciprocal),product(v.z(),reciprocal));
 return vector(out.query.direction);
}
bool prepareCollisionLine(const Math::Vector3d &first,const Math::Vector3d &second,bool twoSided,bool edgeContact,
 const CollisionLineConfig &config,CollisionPreparedLine &prepared){
 if(!vector(first) || !vector(second) || !(config.shortRaySquared>=0 && finite(config.shortRaySquared)) || !validPadding(config.padding))return false;
 CollisionPreparedLine next;next.endpoints[0]=first;next.endpoints[1]=second;next.query.twoSided=twoSided;next.query.edgeContact=edgeContact;
 if(!prepareDirection(next,false))return false;
 next.cullingKind=next.lengthSquared<config.shortRaySquared ? 7:2;
 if(next.cullingKind==7 && !paddedBounds(next.endpoints,config.padding,next.bounds))return false;
 prepared=next;return true;
}
bool prepareCollisionLineFrame(const CollisionPreparedLine &world,const CollisionQueryFrame *frame,
 const Math::Vector3d &padding,CollisionPreparedLine &prepared){
 if((world.cullingKind!=2 && world.cullingKind!=7) || !vector(world.endpoints[0]) || !vector(world.endpoints[1]) || !validPadding(padding))return false;
 auto next=world;
 if(frame && frame->transformed){
  if(!matrix(frame->inverse[0]))return false;
  for(uint i=0;i<2;++i)next.endpoints[i]=transformed(frame->inverse[0],world.endpoints[i],true);
  if(!vector(next.endpoints[0]) || !vector(next.endpoints[1]) || !prepareDirection(next,true))return false;
 }
 if(next.cullingKind==7 && !paddedBounds(next.endpoints,padding,next.bounds))return false;
 prepared=next;return true;
}
bool publishCollisionLineContact(const CollisionSurfaceRules &rules,CollisionLinePublicationHost &host,
 CollisionLineSelectionContext &context,uint32 &classification){
 if(!context.selected.hit){classification=0;return true;}
 auto next=context;
 if(!host.notifyLineSelection(next))return false;
 auto &selected=next.selected;
 if(!vector(selected.point) || !vector(selected.normal) || !vector(selected.plane.normal) || !finite(selected.plane.offset) || !finite(selected.fraction))return false;
 if(next.frame.transformed){
  const auto &m=next.frame.matrix[0];if(!matrix(m))return false;
  selected.point=transformed(m,selected.point,true,true);
  selected.normal=transformed(m,selected.normal,false);
  selected.plane.normal=transformed(m,selected.plane.normal,false);
  const auto &n=selected.plane.normal;const auto &p=selected.point;
  selected.plane.offset=-((product(n.y(),p.y())+product(n.x(),p.x()))+product(n.z(),p.z()));
  if(!vector(selected.point) || !vector(selected.normal) || !vector(selected.plane.normal) || !finite(selected.plane.offset))return false;
 }
 uint32 category=0;if(!host.lineSelectionCategory(next,category))return false;
 uint32 kind=0;if(!classifyCollisionSurface(rules,0,category,selected.plane.normal,kind))return false;
 selected.category=category;if(next.variant)kind|=0x20;context=next;classification=kind;return true;
}
} }
