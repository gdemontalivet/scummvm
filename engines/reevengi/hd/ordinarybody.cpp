/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ordinarybody.h"
#include "lisabody.h"
namespace Reevengi { namespace HD {
void OrdinaryZombieBody::initialize(){
 bound=true;queryFF4=0x802f;phase=kStanding;bone111C=1;
 dimensions.radius=dimensions.targetRadius=30;
 dimensions.offset=dimensions.targetOffset=20;dimensions.updates=10;
 shape=RouteActorBox();shape.offset=Math::Vector3d(0,-100,0);
 shape.extentX=30;shape.extentZ=20;shape.extentY=180;
 shape.shapeFlags=0x41;shape.trig=kSourceModernPacked;
}
bool OrdinaryZombieBody::enter(Phase next){
 if(!bound||phase==next)return false;
 if(next==kFalling){if(!refreshLisaBodyDimensions(dimensions,30,20,-10))return false;queryFF4|=0x40;}
 else if(next==kDown){shape.extentY=30;shape.offset.y()=15;queryFF4=(queryFF4&~8U)|0x40;}
 else if(next==kRecovering){
  if(!refreshLisaBodyDimensions(dimensions,30,20,-10))return false;
  shape.extentY=80;shape.offset.y()=-100;queryFF4|=8;
 }else if(next==kStanding){shape.extentY=180;shape.offset.y()=-100;queryFF4&=~0x40U;}
 else if(next==kDead)queryFF4&=~8U;
 shape.extentX=dimensions.radius;shape.extentZ=dimensions.offset;phase=next;return true;
}
bool OrdinaryZombieBody::advance(){
 if(!bound||!advanceYawnBodyDimensions(dimensions))return false;
 shape.extentX=dimensions.radius;shape.extentZ=dimensions.offset;return true;
}
} }
