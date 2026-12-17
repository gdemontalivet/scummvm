/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionlinescenepublish.h"
#include <cmath>
namespace Reevengi { namespace HD {
static const CollisionStaticProxy *proxy(const CollisionStaticRegistry *registry,uint32 identity) {
 if(!registry || !identity)return nullptr;const CollisionStaticProxy *found=nullptr;
 for(const auto &p:registry->proxies)if(p.identity==identity){if(found)return nullptr;found=&p;}
 return found;
}
static bool pairCategory(const SbcCollision *resource,uint pair,uint32 &category) {
 if(!resource || pair>=resource->pairs.size())return false;
 category=resource->pairs[pair].category;return true;
}
bool resolveCollisionLineSceneCategory(const CollisionLineScene &scene,const CollisionLineSceneIdentity &scope,
 bool sourceFallbackScope,CollisionLineScenePublicationHost &host,uint32 &category) {
 if(!scene.registries || !scene.registries->bound)return false;
 const auto &registry=*scene.registries;uint32 value=0;
 if(sourceFallbackScope){if(scope.kind!=kCollisionLineNone)return false;category=0x3fffffff;return true;}
 if(!scope.identity)return false;
 switch(scope.kind){
 case kCollisionLineRoot:{
  const auto *p=proxy(registry.roots,scope.proxy);
  if(!p || scope.identity!=scope.proxy || scope.subobject!=p->objectIdentity || scope.object!=0 ||
   !pairCategory(p->resource,scope.pair,value))return false;
  break;
 }
 case kCollisionLineSecondary:{
  const CollisionSecondaryObject *owner=nullptr;
  for(const auto &o:registry.secondary)if(o.identity==scope.identity){if(owner)return false;owner=&o;}
  if(!owner || scope.subobject!=scope.identity || owner->object!=scope.object || !registry.roots ||
   owner->proxy>=registry.roots->proxies.size())return false;
  const auto *p=proxy(registry.roots,scope.proxy);
  if(!p || p!=&registry.roots->proxies[owner->proxy])return false;
  const CollisionLineSecondaryResource *resource=nullptr;
  for(const auto &r:scene.secondary)if(r.identity==scope.identity){
   if(resource || r.proxy!=scope.proxy || r.object!=scope.object)return false;resource=&r;
  }
  if(!resource || !pairCategory(resource->resource,scope.pair,value))return false;
  break;
 }
 case kCollisionLineC8:{
  const CollisionExtendedShape *owner=nullptr;
  for(const auto &o:registry.shapes)if(o.identity==scope.identity){if(owner)return false;owner=&o;}
  if(!owner)return false;const CollisionLineShapeResource *resource=nullptr;
  for(const auto &r:scene.shapes)if(r.identity==scope.identity){if(resource)return false;resource=&r;}
  if(!resource || scope.primitive>=resource->primitives.size())return false;
  value=resource->primitives[scope.primitive].category;break;
 }
 case kCollisionLineC9:{
  const CollisionExtendedModel *owner=nullptr;
  for(const auto &o:registry.models)if(o.identity==scope.identity){if(owner)return false;owner=&o;}
  if(!owner || !owner->modelPresent || (owner->flags&7)>2)return false;const CollisionLineModelResource *resource=nullptr;
  for(const auto &r:scene.models)if(r.identity==scope.identity){if(resource || !r.resource)return false;resource=r.resource;}
  if(!resource || scope.primitive>=resource->primitives.size())return false;
  // 791760 stores the LEAF at scope+14. Unlike a42970 filtering,
  // 790eb0 deliberately does not add the mesh/subtree primitiveBase.
  const uint material=resource->primitives[scope.primitive].material;
  if(material>=resource->materialCategories.size())return false;
  value=resource->materialCategories[material];break;
 }
 case kCollisionLineFinal:{
  if(scope.globalIndex>=registry.finalEntries.size() || registry.finalEntries[scope.globalIndex].identity!=scope.identity)return false;
  uint count=0;for(const auto &e:registry.finalEntries)if(e.identity==scope.identity)++count;
  if(count!=1 || !host.finalLineSceneCategory(scope,value))return false;break;
 }
 default:return false;
 }
 category=value;return true;
}
class ScenePublication:public CollisionLinePublicationHost {
 const CollisionLineScene &_scene;const CollisionLineSceneNotification &_notification;
 CollisionLineScenePublicationHost &_host;CollisionLineSceneResult &_selected;bool _sourceFallback;
 void fromContext(const CollisionLineSelectionContext &context){
  _selected.contact.selected=context.selected;_selected.owner.frame=context.frame;_selected.owner.variant=context.variant;
 }
 void toContext(CollisionLineSelectionContext &context){
  context.selected=_selected.contact.selected;context.frame=_selected.owner.frame;context.variant=_selected.owner.variant;
 }
public:
 ScenePublication(const CollisionLineScene &scene,const CollisionLineSceneNotification &notification,
  CollisionLineScenePublicationHost &host,CollisionLineSceneResult &selected):
  _scene(scene),_notification(notification),_host(host),_selected(selected),_sourceFallback(notification.sourceFallbackScope){}
 bool notifyLineSelection(CollisionLineSelectionContext &context)override{
  if(!_notification.bound)return false;fromContext(context);
  if(_notification.ownerPresent){
   if(_notification.primaryPresent){if(!_host.notifyPrimaryLineSceneSelection(_selected.owner,_sourceFallback,_notification.argument))return false;}
   else if(_notification.fallbackPresent && !_host.notifyFallbackLineSceneSelection(_selected,_sourceFallback,_notification.argument))return false;
  }
  toContext(context);return true;
 }
 bool lineSelectionCategory(CollisionLineSelectionContext &context,uint32 &category)override{
  fromContext(context);return resolveCollisionLineSceneCategory(_scene,_selected.owner,_sourceFallback,_host,category);
 }
};
bool publishCollisionLineSceneContact(const CollisionLineScene &scene,const CollisionSurfaceRules &rules,
 const CollisionLineSceneNotification &notification,CollisionLineScenePublicationHost &host,
 CollisionLineSceneResult &selected,uint32 &classification) {
 if(!selected.contact.selected.hit){classification=0;return true;}
 auto next=selected;CollisionLineSelectionContext context;context.selected=next.contact.selected;
 context.frame=next.owner.frame;context.variant=next.owner.variant;ScenePublication bridge(scene,notification,host,next);
 uint32 result=0;if(!publishCollisionLineContact(rules,bridge,context,result))return false;
 next.contact.selected=context.selected;next.owner.frame=context.frame;next.owner.variant=context.variant;
 selected=next;classification=result;return true;
}
bool queryCollisionSceneSegment(const CollisionLineScene &scene,const CollisionExtendedQuery &profile,
 const CollisionLineSceneNotification &notification,const CollisionLineConfig &config,
 const Math::Vector3d &first,const Math::Vector3d &second,CollisionLineSceneHost *traversal,
 CollisionLineScenePublicationHost *publication,CollisionSceneSegmentResult &result) {
 for(uint axis=0;axis<3;++axis)if(!std::isfinite(first.getData()[axis]) || !std::isfinite(second.getData()[axis]))return false;
 auto next=result;next.point=second;next.classification=0;next.selected=CollisionLineSceneResult();
 const auto difference=second-first;
 volatile float yy=difference.y()*difference.y(),xx=difference.x()*difference.x(),zz=difference.z()*difference.z();
 if((yy+xx)+zz<1.1920928955078125e-7f){result=next;return true;}
 CollisionPreparedLine line;
 if(!prepareCollisionLine(first,second,false,false,config,line))return false;
 auto query=profile;query.shape=&line;uint32 returned=0;
 if(!queryCollisionLineScene(scene,query,config.padding,traversal,next.selected,returned))return false;
 class AbsentOwner:public CollisionLineScenePublicationHost {
 public:
  bool notifyPrimaryLineSceneSelection(CollisionLineSceneIdentity &,bool &,uint32)override{return false;}
  bool notifyFallbackLineSceneSelection(CollisionLineSceneResult &,bool &,uint32)override{return false;}
  bool finalLineSceneCategory(const CollisionLineSceneIdentity &,uint32 &)override{return false;}
 } absent;
 if(!publishCollisionLineSceneContact(scene,config.rules,notification,publication ? *publication:absent,next.selected,next.classification))return false;
 if(next.classification){next.point=next.selected.contact.selected.point;next.normal=next.selected.contact.selected.normal;}
 result=next;return true;
}
} }
