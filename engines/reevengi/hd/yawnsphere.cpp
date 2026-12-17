/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/yawnsphere.h"
namespace Reevengi { namespace HD {
static float originalFloat(uint32 word){float value;memcpy(&value,&word,4);return value;}
YawnSphereManager sourceYawnSphereManager(){
 YawnSphereManager m;m.bound=true;
 // Source CRT sinf at rounded radians(30deg,10deg,-10deg).
 m.rules.upperY=originalFloat(0x3f000000);m.rules.middleY=originalFloat(0x3e31d0d4);m.rules.lowerY=originalFloat(0xbe31d0d4);
 m.rules.masks[1]=0x80000000U;
 m.staticStop=originalFloat(0x3d800000);m.dynamicStop=originalFloat(0x3a83126f);
 m.speedBoundary=15;m.smallMotionSquared=5;
 m.slowDot=originalFloat(0x3a83126f);m.fastDot=originalFloat(0x3727c5ac);return m;
}
YawnSphereProfile sourceYawnSegmentSphereProfile(){
 YawnSphereProfile p;p.bound=true;p.filter.options=0xf;p.filter.groupMask=p.filter.bucketMask=1;p.filter.triangleMask=0x6100;
 p.motion.iterations=10;p.motion.overlapRetries=3;p.motion.overlapAllowance=.1f;
 p.motion.finalDot=.1f;p.motion.finalMotionSquared=.25f;
 //791a10C4..CB=00,00,00,01,01,01,00,01; C3=1.
 p.motion.optionCB=true;return p;
}
YawnSphereProfile sourceYawnConstructedRootSphereProfile(){
 auto p=sourceYawnSegmentSphereProfile();p.filter.triangleMask=0;
 // StaticCE81b0 differs from dynamic791a10 at+50;799090 later replaces it.
 p.motion.overlapAllowance=0;return p;
}
bool YawnSceneSphere::sweep(const Math::Vector3d &from,const Math::Vector3d &to,float radius,
 Math::Vector3d &resolved,bool &hit) const {
 const auto &families=_scene.lineRegistries;
 if(!_manager.bound || !_profile.bound || !families.bound || families.roots!=&_scene.registry ||
  !families.secondary.empty() || !families.shapes.empty() || !families.models.empty() || !families.finalEntries.empty())return false;
 // Nonempty trees without entries are malformed/unbound ownership, not
 // evidence that these mandatory stages can be skipped.
 for(uint family=0;family<2;++family)for(uint bucket=0;bucket<32;++bucket)
  if(families.secondaryTrees[family][bucket].root!=~0U || families.shapeTrees[family][bucket].root!=~0U)return false;
 if(families.modelTree.root!=~0U)return false;
 auto motion=_profile.motion;motion.shape.type=5;motion.shape.first=Math::Vector3d();motion.shape.second=Math::Vector3d();motion.shape.radius=radius;
 motion.slide.rules=_manager.rules;motion.slide.staticStop=_manager.staticStop;motion.slide.dynamicStop=_manager.dynamicStop;
 motion.speedBoundary=_manager.speedBoundary;motion.smallMotionSquared=_manager.smallMotionSquared;
 motion.slowDot=_manager.slowDot;motion.fastDot=_manager.fastDot;
 auto filter=_profile.filter;filter.triangleMask|=0x6000;
 CollisionSplitSphereState state;state.position=to;state.slotA=_frames.slotA;state.slotB=_frames.slotB;state.adjustContact=_profile.adjustContact;
 if(!resolveCollisionSlidingSphereMotion(_scene.registry,filter,_profile.frontOnly,_profile.callbacks,motion,from,state))return false;
 const bool changed=state.position.x()!=to.x() || state.position.z()!=to.z();
 resolved=state.position;hit=changed;_frames.slotA=state.slotA;_frames.slotB=state.slotB;return true;
}
bool YawnSceneSphere::clearArea(const Math::Vector3d &point,float radius,bool &clear) const {
 const Math::Vector3d center(point.x(),point.y()+100.f,point.z());
 Math::Vector3d resolved;bool corrected=false;
 if(!sweep(center,center,radius,resolved,corrected))return false;
 clear=!corrected;return true;
}
} }
