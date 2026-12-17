/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/yawncontrol.h"
#include "engines/reevengi/hd/yawnseparation.h"
#include "engines/reevengi/hd/yawnactor.h"
#include "engines/reevengi/hd/yawnscenequery.h"
#include "engines/reevengi/hd/yawnsphere.h"
#include "engines/reevengi/hd/routeactorquery.h"
#include "engines/reevengi/hd/atticrouteactors.h"
#include "engines/reevengi/hd/yawnclearance.h"
#include "engines/reevengi/hd/playerdirectdamage.h"
#include "engines/reevengi/hd/yawnmotionverify.h"
#include "engines/reevengi/hd/yawnweaponframe.h"
#include "engines/reevengi/hd/yawn.h"
#include "engines/reevengi/hd/collisiontree.h"
#include "engines/reevengi/hd/collisionslide.h"
#include "engines/reevengi/hd/collisionmotion.h"
#include "engines/reevengi/hd/collisionrecovery.h"
#include "engines/reevengi/hd/collisionregistry.h"
#include "engines/reevengi/hd/collisionframe.h"
#include "engines/reevengi/hd/collisionqueryframe.h"
#include "engines/reevengi/hd/collisionquery.h"
#include "engines/reevengi/hd/collisionresponse.h"
#include "engines/reevengi/hd/collisionrootmotion.h"
#include "engines/reevengi/hd/weaponvisibility.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "common/system.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
// Use the recovered main-room registration even in the numerical fixtures.
// Their surface rules and movement profiles remain explicitly controlled.
static bool atticRegistry(const SbcCollision &scene,CollisionStaticRegistry &registry) {
 return registerRoomCollisionResources(&scene,nullptr,0xffffffffU,registry);
}
static CollisionRegistryFilter atticFilter(uint32 mask) {
 CollisionRegistryFilter filter;filter.options=2;filter.groupMask=filter.bucketMask=1;filter.triangleMask=mask;return filter;
}
// Check the actual room loader separately from the older controlled profiles.
// Main and extra occupy distinct source groups, and the SBCs remain owned by
// this shared scene while query callbacks retain their addresses.
static bool roomRegistryChecks(const RoomCollisionScene &scene,uint &resources,uint &contacts,uint &framedQueries,uint &framedContacts) {
 const auto &r=scene.registry;if(scene.objectMask!=0xffffffffU)return false;uint index=0;
 for(uint slot=0;slot<2;++slot){if(!scene.present[slot])continue;
  if(index>=r.proxies.size())return false;const auto &p=r.proxies[index];const auto &s=scene.resources[slot];++resources;
  if(p.resource!=&s || p.groupMask!=(1U<<slot) || p.bucketMask!=1 || p.owner || !p.enabled || !p.objectEnabled || p.objectExcluded || p.identity!=index+1 || p.objectIdentity!=index+1 || p.frame.transformed || p.family!=-1 || p.bucket || p.leaf>=r.buckets[0].nodes.size() || r.buckets[0].nodes[p.leaf].left!=index)return false;
  CollisionRegistryFilter filter=atticFilter(0x6100);filter.groupMask=1U<<slot;Common::Array<uint> ids;
  if(!selectCollisionStaticProxies(r,filter,CollisionBox{s.mesh.minimum,s.mesh.maximum},ids) || ids.size()!=1 || ids[0]!=index)return false;
  CollisionSurfaceRules rules;rules.upperY=.7f;rules.middleY=.3f;rules.lowerY=-.3f;
  // Exercise the connected transformed narrow phase with actual authored
  // SBCs. This copy/translation is a diagnostic, not room gameplay state.
  auto framed=r;CollisionTransform transform;transform.value[12]=32;transform.value[13]=16;transform.value[14]=-24;
  if(!updateCollisionProxyFrame(framed,index,&transform,1))return false;
  for(uint q=0;q<MIN<uint>(s.pairs.size(),8);++q){const auto &pair=s.pairs[q];const auto &face=s.mesh.triangles[pair.face[0]];Math::Vector3d center;
   for(uint v=0;v<3;++v)center+=s.mesh.vertices[face.vertex[v]]/3;
   const auto point=center+face.surfaceNormal;CollisionBox bounds{point-Math::Vector3d(5,5,5),point+Math::Vector3d(5,5,5)};
   filter.triangleMask=pair.category&0x3fffffffU;SbcSphereResult direct;CollisionRegistrySphereResult through;
   if(!querySbcSphereRecovery(s,bounds,point,5,Math::Vector3d(),filter.triangleMask,rules,0,.01f,false,direct) ||
      !queryCollisionStaticSphere(r,filter,bounds,point,5,Math::Vector3d(),rules,0,.01f,false,true,through))return false;
   if(direct.selected.hit!=through.object.selected.hit)return false;
   if(direct.selected.hit){++contacts;if(through.proxy!=p.identity || through.subobject!=p.objectIdentity || direct.face!=through.object.face || direct.pair!=through.object.pair || direct.selected.contact.point!=through.object.selected.contact.point || direct.selected.contact.separation!=through.object.selected.contact.separation)return false;}
   filter.options=7;CollisionSphereQuery query;query.position=point+Math::Vector3d(32,16,-24);query.radius=5;CollisionRootSphereResult selected;CollisionQueryFrame scope;CollisionPreparedSphere prepared;SbcSphereResult local;
   if(!bindCollisionQueryFrame(framed.proxies[index].frame,0,2,scope) || !prepareCollisionSphereQuery(query,&scope,prepared) ||
      !querySbcSphereRecovery(s,prepared.bounds,prepared.position+prepared.offset,5,Math::Vector3d(),filter.triangleMask,rules,0,.01f,false,local,nullptr,nullptr,&scope) ||
      !queryCollisionRootSphere(framed,filter,query,0,2,rules,0,.01f,false,true,selected))return false;
   ++framedQueries;
   struct Notice {
    uint calls=0;uint32 proxy=0,argument=0;
    static void selected(void *owner,CollisionSelectionScope &scope,uint32 value) {
     auto &notice=*static_cast<Notice *>(owner);++notice.calls;notice.proxy=scope.proxy;notice.argument=value;
    }
   } notice;
   CollisionSelectionCallbacks callbacks;callbacks.owner=&notice;callbacks.primary=Notice::selected;callbacks.argument=7;
   CollisionSelectionContext context;context.query=query;CollisionRecoveryState response;response.position=query.position;
   if(!recoverCollisionRootSphere(framed,filter,0,2,rules,0,.01f,false,callbacks,true,context,response))return false;
   if(selected.selected.object.selected.hit!=local.selected.hit)return false;
   if(local.selected.hit) {
    ++framedContacts;if(selected.selected.proxy!=p.identity || selected.selected.subobject!=p.objectIdentity || selected.selected.object.pair!=local.pair ||
     selected.selected.object.face!=local.face || selected.selected.object.selected.contact.point!=local.selected.contact.point ||
     selected.selected.object.selected.contact.separation!=local.selected.contact.separation || !selected.frame.transformed || selected.position!=prepared.position)return false;
    if(!context.result.selected.object.selected.hit || context.result.selected.proxy!=selected.selected.proxy ||
       !response.reported || !response.flags || (response.flags&0x20) || response.point!=local.selected.contact.point+Math::Vector3d(32,16,-24) ||
       response.normal!=local.selected.sweep.outwardNormal || response.plane.normal!=local.selected.plane.normal || notice.calls!=1 || notice.proxy!=p.identity || notice.argument!=7)return false;
   } else if(response.flags || response.reported || notice.calls || response.position!=query.position)return false;
   filter.options=2;
  }++index;
 }
 return r.proxies.size()==index && r.buckets[0].leafCount==index;
}
// Numerical report/correction check after the real single-SBC recovery fold.
// Original scene proxy/notification ownership is still a separate executor.
static bool atticRecoveryArithmetic(const CollisionStaticRegistry &registry,CollisionRegistryFilter filter,const CollisionSurfaceRules &rules,const Math::Vector3d &point,
 const Math::Vector3d &movement,float radius,const SbcSphereResult &selected) {
 CollisionSelectionContext context;context.query.position=point;context.query.movement=movement;context.query.radius=radius;filter.options|=4;
 CollisionSelectionCallbacks callbacks;
 CollisionRecoveryState report;report.position=point+movement;
 return recoverCollisionRootSphere(registry,filter,0,2,rules,0,.01f,false,callbacks,true,context,report) && report.flags && report.reported &&
  (report.position-point).length()<=movement.length()+radius*2+1 && report.plane.normal==selected.selected.plane.normal && report.point==selected.selected.contact.point;
}
bool ProbeEngine::verifyYawn() {
	const ProgressState original=_progress;const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d feet=_playerPosition;const float yaw=_playerYaw;
	const auto fail=[&](const char *message)->bool{warning("HD Yawn detail: %s",_status.c_str());_status=message;return false;};
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth, kSceneHeight,&format);
	uint footTables=0,footRegions=0,unsupportedFeet=0,collisionMeshes=0,collisionPairs=0,collisionNodes=0,roomContacts=0,slideCases=0,slideChanges=0,motionCases=0,motionQueries=0,framedMotionCases=0,facadeMotionCases=0,facadeMotionQueries=0,verticalMotionCases=0,verticalMotionQueries=0,recoveryContacts=0,recoveryMoving=0,recoveryQueries=0,recoveryPairs=0,registeredRooms=0,registeredResources=0,registeredContacts=0,framedQueries=0,framedContacts=0;Common::FSList stages;
	if(!Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/room")).getChildren(stages,Common::FSNode::kListDirectoriesOnly))return false;
	for(const auto &directory:stages){Common::FSList files;if(!directory.getChildren(files,Common::FSNode::kListFilesOnly))return false;
		for(const auto &node:files){if(!node.getName().hasSuffix(".arc"))continue;Common::File f;ArcIndex a;if(!f.open(node) || !a.load(f,_status))return false;
			const auto stem=node.getName();if(stem.size()!=8 || stem[0]!='r')return fail("Unexpected room archive name");
			const auto digit=[](char c)->uint{return c<='9' ? uint(c-'0'):uint(c-'a'+10);};Common::SharedPtr<RoomCollisionScene> registered;
			if(!loadRoomCollision(f,a,digit(stem[1]),digit(stem[2])*16+digit(stem[3]),registered,_status) || !roomRegistryChecks(*registered,registeredResources,registeredContacts,framedQueries,framedContacts))return fail("Authored room collision registration/query differs");
			registeredRooms+=registered->present[0] || registered->present[1];
			for(uint i=0;i<a.entries().size();++i){
				if(a.entries()[i].type==0x51fc779f){
					Common::Array<byte> bytes;SbcCollision scene;if(!a.readEntry(f,i,bytes,_status) || !decodeSbcCollision(bytes,scene,_status))return false;
					++collisionMeshes;collisionPairs+=scene.pairs.size();collisionNodes+=scene.trees[0].nodes.size()+scene.trees[1].nodes.size();
					CollisionBox all;all.minimum=scene.mesh.minimum;all.maximum=scene.mesh.maximum;Common::Array<uint> ids;
					if(!queryCollisionTree(scene.trees[0],all,scene.pairs.size(),ids) || ids.size()!=scene.pairs.size())return fail("Installed SBC tree does not enumerate its complete pair table");
					Common::Array<bool> seen;seen.resize(scene.pairs.size());for(auto &v:seen)v=false;for(uint id:ids){if(seen[id])return fail("Installed SBC tree repeats a pair");seen[id]=true;}
					if(!queryCollisionTree(scene.trees[1],all,1,ids) || ids.size()!=1 || ids[0])return fail("Installed SBC object hierarchy differs");
					if(a.entries()[i].path=="room\\sbc\\st02\\r210\\r210"){
						// Actual attic geometry, with explicit controlled surface
						// rules. These are not inferred live scene-manager defaults.
						CollisionSurfaceRules rules;rules.upperY=.7f;rules.middleY=.3f;rules.lowerY=-.3f;
      CollisionStaticRegistry registry;if(!atticRegistry(scene,registry))return fail("Attic registry source insertion failed");const auto registryFilter=atticFilter(0x6100);bool registryExclusionChecked=false;
      // Correct recovery callback layout: paired faces use a56b50/a43a80;
      // singletons retain a563a0. Explicit one-SBC/profile geometry fixture,
      // not an implementation of the live scene registry or notifications.
      for(uint q=0;q<512 && (recoveryContacts-recoveryMoving<16 || recoveryMoving<16);++q){
       const auto &pair=scene.pairs[(q/4)%scene.pairs.size()];const uint faceId=pair.face[q%2];if(faceId==65535)continue;
       const auto &face=scene.mesh.triangles[faceId];Math::Vector3d center;for(uint v=0;v<3;++v)center+=scene.mesh.vertices[face.vertex[v]]/3;
       const bool moving=(q/2)%2;const float radius=q%3==0 ? 5:q%3==1 ? 20:50;
       if((moving && recoveryMoving>=16) || (!moving && recoveryContacts-recoveryMoving>=16))continue;
       const auto point=center+face.surfaceNormal*(moving ? radius+5:radius*.3f),movement=moving ? face.surfaceNormal*-10:Math::Vector3d();
       CollisionMotionShape shape;shape.radius=radius;CollisionBox bounds;
       if(!collisionRecoveryBounds(shape,point,movement,bounds))return fail("Attic recovery bounds failed");CollisionRegistrySphereResult result;++recoveryQueries;
       if(!queryCollisionStaticSphere(registry,registryFilter,bounds,point,radius,movement,rules,0,.01f,false,true,result))return fail("Attic registry/recovery callback fold failed");
       const auto &selected=result.object;if(selected.selected.hit && (result.proxy!=1 || result.subobject!=1))return fail("Attic registry lost selected ownership");
       if(!selected.selected.hit || (moving && selected.selected.contact.travel==0))continue;
       if(!atticRecoveryArithmetic(registry,registryFilter,rules,point,movement,radius,selected))return fail("Attic recovery contact correction/report failed");
       if(!registryExclusionChecked){auto ignored=registryFilter;ignored.ignoreKind=1;ignored.ignoredProxy=1;CollisionRegistrySphereResult none;
        if(!queryCollisionStaticSphere(registry,ignored,bounds,point,radius,movement,rules,0,.01f,false,true,none) || none.object.selected.hit || none.proxy)return fail("Attic ignored proxy still collided");
        ignored.ignoredProxy=0;ignored.ignoredObject=1;
        if(!queryCollisionStaticSphere(registry,ignored,bounds,point,radius,movement,rules,0,.01f,false,true,none) || none.object.selected.hit || none.proxy)return fail("Attic ignored object still collided");
        auto edited=registry;auto &tree=edited.buckets[0];const uint leaf=tree.root;
        if(!removeCollisionRegistryLeaf(tree,leaf) || tree.leafCount)return fail("Attic registry source removal failed");none=CollisionRegistrySphereResult();
        if(!queryCollisionStaticSphere(edited,registryFilter,bounds,point,radius,movement,rules,0,.01f,false,true,none) || none.object.selected.hit)return fail("Removed attic proxy still collided");
        uint replacement;if(!insertCollisionRegistryLeaf(tree,scene.objectBounds,0,replacement))return fail("Attic registry source reinsertion failed");
        auto grown=scene.objectBounds;grown.minimum-=Math::Vector3d(1,1,1);grown.maximum+=Math::Vector3d(1,1,1);
        if(!updateCollisionRegistryLeaf(tree,replacement,grown,2) || tree.leafCount!=1)return fail("Attic registry source bounds update failed");none=CollisionRegistrySphereResult();
        if(!queryCollisionStaticSphere(edited,registryFilter,bounds,point,radius,movement,rules,0,.01f,false,true,none) || none.proxy!=result.proxy || none.subobject!=result.subobject || none.object.selected.contact.point!=result.object.selected.contact.point)return fail("Attic registry lifecycle changed recovered contact");
        registryExclusionChecked=true;
       }
       ++recoveryContacts;recoveryMoving+=moving;recoveryPairs+=scene.pairs[selected.pair].face[1]!=65535;
      }
      for(uint q=0;q<128 && motionCases<16;++q){
       const auto &face=scene.mesh.triangles[q%scene.mesh.triangles.size()];Math::Vector3d center;for(uint v=0;v<3;++v)center+=scene.mesh.vertices[face.vertex[v]]/3;
       const float radius=q%3==0 ? 5:q%3==1 ? 20:50;Math::Vector3d tangent(face.surfaceNormal.z(),0,-face.surfaceNormal.x());if(tangent.length()<.01f)tangent=Math::Vector3d(1,0,0);tangent*=3/tangent.length();const auto point=center+face.surfaceNormal*(radius+5),movement=face.surfaceNormal*-10+tangent;
       CollisionBox bounds;for(uint axis=0;axis<3;++axis){bounds.minimum.getData()[axis]=MIN(point.getData()[axis],point.getData()[axis]+movement.getData()[axis])-radius;bounds.maximum.getData()[axis]=MAX(point.getData()[axis],point.getData()[axis]+movement.getData()[axis])+radius;}
       SbcSphereResult selected;if(!querySbcSphere(scene,bounds,point,radius,movement,0x6100,rules,0,.01f,false,selected))return fail("Attic incoming sphere query failed");
       if(!selected.selected.hit || selected.selected.contact.travel<=0 || selected.selected.sweep.separation!=3.4028234663852886e+38f)continue;
       CollisionMotionConfig config;config.slide.rules=rules;config.slide.staticStop=config.slide.dynamicStop=.1f;config.shape.radius=radius;config.iterations=10;config.overlapRetries=3;config.margin=.01f;config.overlapAllowance=.1f;
       config.optionC6=true;auto motionFilter=registryFilter;motionFilter.options|=4;CollisionSelectionCallbacks callbacks;
       CollisionMotionState state;state.slide.position=point;state.slide.movement=movement;
       if(!resolveCollisionRootSphereMotion(registry,motionFilter,0,2,false,callbacks,config,state))return fail("Attic connected sphere owner loop failed");
       if(!state.flags || (state.resolved-point).length()>15)return fail("Attic sphere owner did not retain its source contact");
       ++motionCases;motionQueries+=state.passes;
       auto transformed=registry;CollisionTransform matrix;const Math::Vector3d translation(32,16,-24);matrix.value[12]=32;matrix.value[13]=16;matrix.value[14]=-24;
       if(!updateCollisionProxyFrame(transformed,0,&matrix,1))return false;
       CollisionMotionState moved;moved.slide.position=point+translation;moved.slide.movement=movement;
       if(!resolveCollisionRootSphereMotion(transformed,motionFilter,0,2,false,callbacks,config,moved) || moved.flags!=state.flags ||
          (moved.resolved-(state.resolved+translation)).length()>.002f)return fail("Attic transformed owner motion differs");
       ++framedMotionCases;motionQueries+=moved.passes;
       for(uint facade=0;facade<2;++facade) {
        CollisionSplitSphereState split;split.slotA=1;split.slotB=2;split.adjustContact=true;
        const auto origin=point+(facade ? translation:Math::Vector3d());split.position=origin+movement;
        const bool valid=facade ? resolveCollisionSlidingSphereMotion(transformed,motionFilter,false,callbacks,config,origin,split):
         resolveCollisionSplitSphereMotion(registry,motionFilter,false,callbacks,config,origin,3,.5f,split);
        if(!valid || !split.flags || split.slotA || split.slotB!=2 || split.queries<2 ||
           (split.position-origin).length()>radius*2+20)return fail("Attic two-pass sphere facade failed");
        ++facadeMotionCases;facadeMotionQueries+=split.queries;
       }
       auto verticalConfig=config;verticalConfig.slide.flags=0x10000000U;verticalConfig.slide.optionC2=true;
       CollisionMotionState beforeVertical;beforeVertical.slide.position=point;beforeVertical.slide.movement=movement;
       if(!resolveCollisionRootSphereMotion(registry,motionFilter,0,2,false,callbacks,verticalConfig,beforeVertical))return fail("Attic vertical baseline failed");
       if((beforeVertical.flags&4) || (movement.y()<0 && point.y()+movement.y()<beforeVertical.resolved.y())) {
        verticalConfig.optionCB=true;CollisionMotionState withVertical;withVertical.slide.position=point;withVertical.slide.movement=movement;
        if(!resolveCollisionRootSphereMotion(registry,motionFilter,0,2,false,callbacks,verticalConfig,withVertical) || !withVertical.flags)return fail("Attic final vertical sphere owner failed");
        ++verticalMotionCases;verticalMotionQueries+=withVertical.passes;
       }

      }
						for(uint q=0;q<24;++q){const auto &face=scene.mesh.triangles[q%scene.mesh.triangles.size()];Math::Vector3d center;
							for(uint c=0;c<3;++c)center+=scene.mesh.vertices[face.vertex[c]]/3;const float radius=q%3==0 ? 5 : q%3==1 ? 20 : 50;
							const auto point=center+face.surfaceNormal*(radius*.3f),movement=face.surfaceNormal*-(q%3==0 ? 0.f : q%3==1 ? 10.f : 100.f);
							CollisionBox bounds;for(uint axis=0;axis<3;++axis){bounds.minimum.getData()[axis]=MIN(point.getData()[axis],point.getData()[axis]+movement.getData()[axis])-radius;bounds.maximum.getData()[axis]=MAX(point.getData()[axis],point.getData()[axis]+movement.getData()[axis])+radius;}
							const uint masks[]={0x6100,0x6200,0x100,0x40000000};SbcSphereResult selected;
							if(!querySbcSphere(scene,bounds,point,radius,movement,masks[q%4],rules,0,.01f,false,selected))return fail("Attic SBC candidate/contact query failed");
							if(selected.selected.hit){if(selected.face>=scene.mesh.triangles.size() || selected.pair>=scene.pairs.size() || !collisionAttributeMatches(masks[q%4],selected.selected.sweep.category))return fail("Attic SBC selected an invalid face or category");++roomContacts;

        // Contact-to-remainder integration fixture. The owner supplies
        // these controlled modes and state; no live outer resolver or
        // proxy registration is implied by this use of real attic faces.
        for(uint mode=0;mode<6;++mode){CollisionSlideInput input;input.rules=rules;input.flags=mode|0x80000000U;input.category=selected.selected.sweep.category;
         input.classificationY=selected.selected.sweep.outwardNormal.y();input.staticStop=.1f;input.dynamicStop=.1f;input.turnThreshold=.5f;
         input.start=point;input.target=point+movement;input.beforeMovement=input.referenceMovement=movement;
         input.contactReference=input.contactPoint=selected.selected.contact.point;input.normal=selected.selected.sweep.outwardNormal;input.adjustmentNormal=Math::Vector3d(1,0,0);
         CollisionSlideState state;state.position=point+movement*selected.selected.sweep.fraction;state.movement=movement*(1-selected.selected.sweep.fraction);state.fraction=selected.selected.sweep.fraction;
         state.normalChanged=selected.selected.sweep.normalChanged;const auto before=state.movement;byte code=99;
         if(!resolveCollisionSlide(input,state,code) || (code!=0 && code!=1 && code!=2 && code!=4))return fail("Actual attic contact remainder failed");
         ++slideCases;slideChanges+=(state.movement-before).length()>.0001f;
        }
       }
						}
					}
				}
				if(a.entries()[i].type==0x629082fa){
				Common::Array<byte> bytes;Common::Array<FootRegion> regions;if(!a.readEntry(f,i,bytes,_status))return false;++footTables;
				if(!decodeFootRegions(bytes,regions,_status)){
					// These three source tables include type1 hit regions; their
					// geometric semantics remain a separate unsupported profile.
					if(node.getName()!="r305.arc" && node.getName()!="r412.arc" && node.getName()!="r503.arc")return fail("Unexpected room footstep parse failure");++unsupportedFeet;
				}else footRegions+=regions.size();
				}
			}
		}
	}
	if(footTables!=118 || unsupportedFeet!=3)return fail("Installed room footstep corpus differs");
	if(collisionMeshes!=364 || collisionPairs!=63958 || !roomContacts || slideCases!=roomContacts*6 || !slideChanges || motionCases!=16 || framedMotionCases!=16 || facadeMotionCases!=32 || !verticalMotionCases || recoveryContacts!=32 || recoveryMoving!=16 || !recoveryPairs || registeredRooms!=118 || registeredResources!=236 || registeredContacts<100)return fail("Installed SBC tree/pair corpus or attic contacts differ");
	debug("HD room collision registration: PASS %u rooms/%u main-extra resources/%u selected contacts; original groups/bucket/order/enabled bits and owned resource pointers",registeredRooms,registeredResources,registeredContacts);
	if(!framedQueries || framedContacts<100)return fail("Authored transformed root queries did not select enough contacts");
	debug("HD root collision query: PASS %u authored-resource queries/%u transformed selected contacts with retained frames; static owner motion uses connected root query; translated resources are diagnostic fixtures",framedQueries,framedContacts);
	debug("HD collision world response: PASS %u transformed reports/selected-scope notifications; misses do not notify, raw normals/planes retain separate transforms, ordinary moving status does not imply variant20; callback owners are explicit diagnostic fixtures",framedContacts);
	debug("HD recovery query: PASS %u authored-resource queries through original initial bounds/reset/root traversal/pair selection/notification/world response; 32 attic contacts include16 moving sweeps; actor ownership and non-root collider stages remain separate",framedQueries);
	debug("HD SBC hierarchy: PASS: %u installed meshes, %u original triangle pairs/%u nodes, complete unique leaf coverage and %u accepted attic sphere selections; explicit surface rules, no scene sliding/proxy backend claimed",collisionMeshes,collisionPairs,collisionNodes,roomContacts);
	debug("HD collision remainder: PASS %u source-mode/contact fixtures with actual attic selections, %u changed remainders; outer scene/proxy owner still pending",slideCases,slideChanges);
	debug("HD collision recovery: PASS %u original-layout attic recovery contacts (%u moving, %u paired) from %u queries; source room registration/insertion/removal/update/filter/ownership/seam selection/bounds/correction/report, actor registration/notifications still pending",recoveryContacts,recoveryMoving,recoveryPairs,recoveryQueries);
	debug("HD collision owner: PASS %u static/%u transformed attic sphere motions through %u connected root queries; selected world normals/face normals/points/stationary margins and original recovery dispatch, controlled movement profiles; live actor profiles and extended collider executors remain unfinished",motionCases,framedMotionCases,motionQueries);
	debug("HD split sphere query: PASS %u attic facade motions/%u outer queries;16 static split and16 transformed sliding-profile motions, preserved requested displacement, second iteration budget and frame reset; actual Yawn profiles/encounter remain unfinished",facadeMotionCases,facadeMotionQueries);
	debug("HD vertical sphere query: PASS %u actual attic motions selected for final validation, %u outer queries; fresh saved-profile owner/CB disabled/nested margin and source slide-counter replacement; actor binding and capsule/extended paths remain unfinished",verticalMotionCases,verticalMotionQueries);
	_status.clear();debug("HD footstep corpus: %u tables; %u supported polygon regions, %u type1 profiles still unsupported",footTables,footRegions,unsupportedFeet);
	for(const auto &profile:{Math::Vector2d(2,16),Math::Vector2d(2,22),Math::Vector2d(3,2),Math::Vector2d(3,9),Math::Vector2d(4,5)}){
		const uint s=uint(profile.getX()),r=uint(profile.getY());
		if(!_sound->enterRoom(s,r,_status) || _sound->footstepBank()!=Common::String::format("nativePC/arcPC/sound/se/eng/r%u/r%u%02x.arc",s,s,r))return fail("An off-room footstep polygon still prevents room sound setup");
	}
	debug("HD off-room footstep audio: original r210/r216/r302/r309/r405 banks and all authored polygon surface variants initialize");
	_progress.startChris();const Math::Vector3d corridor(207.4303741455078f,99.56336975097656f,202.69358825683594f);
	if(!loadRoom(2,14,&corridor,2,-float(M_PI/2)))return false;
	const auto corridorCollision=_roomCollision;
	const auto retainedStatus=_status;
	if(loadRoom(2,14,&_playerPosition,~0U) || _roomCollision.get()!=corridorCollision.get())return fail("Refused room transition replaced retained collision scene");
	_status=retainedStatus;
	if(_doors.size()!=4 || _doors[1].stage!=2 || _doors[1].room!=16 || _doors[1].key!=133 || _doors[1].page!=9)return fail("Original Shield lock binding differs");
	const auto finish=[&](bool accept){for(uint i=0;i<64 && !_dialogPages.empty();++i)closeDialog(accept);};
	bool reached=false;const RoomDoor door=_doors[1];
	for(const auto &point:door.polygon){if(reached)break;for(float dx=-30;dx<=30 && !reached;dx+=10)for(float dz=-30;dz<=30 && !reached;dz+=10){
		float ground;if(!floorHeight(_collisionMesh,point.getX()+dx,point.getY()+dz,100,50,50,ground))continue;
		Math::Vector3d p(point.getX()+dx,ground,point.getY()+dz);moveInRoom(_collisionMesh,p,Math::Vector3d());
		for(uint h=0;h<8;++h)if(facingDoor(_doors,p,h*float(M_PI/4))==1){_playerPosition=p;_playerYaw=h*float(M_PI/4);reached=true;break;}
	}}
	if(!reached)return fail("Shield door has no supported interaction stance");
	useDoor();finish(false);if(_room!=14 || _progress.campaign.get(4,9))return fail("Shield lock opened without its earned key");
	// Explicit owned-key checkpoint. Acquisition is separately replayed by
	// verifyDiningClock; this does not claim a complete campaign route.
	if(!_progress.inventory.addKey(47,1))return false;
	useDoor();finish(false);if(!_progress.campaign.get(4,9))return fail("Shield Key did not unlock original page9");
	useDoor();finish(true);if(_stage!=2 || _room!=16 || _progress.campaign.get(1,9) || _progress.campaign.get(2,30))return fail("Attic entry failed or granted an unplayed boss event");
	uint retainedResources=0,retainedContacts=0;
	uint retainedFramedQueries=0,retainedFramedContacts=0;
	if(!_roomCollision || _roomCollision.get()==corridorCollision.get() || !roomRegistryChecks(*corridorCollision,retainedResources,retainedContacts,retainedFramedQueries,retainedFramedContacts) || !roomRegistryChecks(*_roomCollision,retainedResources,retainedContacts,retainedFramedQueries,retainedFramedContacts))return fail("Room transition lost SBC ownership or original registry binding");
	debug("HD room collision lifetime: PASS refused entry retains scene; corridor/attic resources remain independently queryable across room transition");
	if(!_audioStatus.empty() || _sound->footstepBank()!="nativePC/arcPC/sound/se/eng/r2/r210.arc")return fail("Original attic room audio did not initialize");
	const uint steps=_sound->stepsPlayed();_sound->footsteps(0x201,-1,_motions[0x201].frames-1,_motions[0x201].frames,false,_playerPosition);
	if(_sound->stepsPlayed()<=steps)return fail("Original attic footstep markers did not play");
	Common::File file;ArcIndex archive;EnemyModel model;
	if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/em/em30.arc"))) || !archive.load(file,_status) || !loadYawnModel(file,archive,_enemySpawns,model,_status))return false;
	if(!verifyYawnMotionResources(model,_status))return false;
	if(model.bones.size()!=49 || model.mesh.triangles.size()!=9960 || model.signals.size()!=256)return fail("Original Yawn asset counts differ");
 if(!verifyYawnPlayerContact(model))return false;
 uint layerUpdates=0,layerBodyChanges=0,layerHeadChanges=0;
 const uint locomotionPairs[][2]={{4,12},{5,13}};
 for(const auto &pair:locomotionPairs)for(uint head:{21U,22U,23U})for(uint weight:{64U,128U,255U}){
  EnemyActor layered;layered.scale=1;layered.position=Math::Vector3d(0,1.2f,0);layered.motion=pair[0];layered.secondaryMotion=pair[1];layered.secondaryWeight=weight;layered.tertiaryMotion=head;layered.tertiaryWeight=255;
  YawnBodyState tail;YawnDamageState hit;hit.headBone=26;hit.flags|=0x1000;YawnFrontState front;CampaignRandom rng;uint32 flags=8;
  YawnMovementInput input;input.player=input.path=Math::Vector3d(200,1.2f,100);input.velocity=Math::Vector3d(0,0,1);
  for(uint tick=0;tick<12;++tick){
   layered.frame=playbackFrame(model.motions[pair[0]],tick);layered.secondaryFrame=playbackFrame(model.motions[pair[1]],tick*1.3f);layered.tertiaryFrame=playbackFrame(model.motions[head],tick*.7f);
   if(!poseEnemy(model,layered,_status))return false;
   auto noBodyBlend=layered,noHead=layered;noBodyBlend.secondaryWeight=0;noHead.tertiaryWeight=0;
   if(!poseEnemy(model,noBodyBlend,_status) || !poseEnemy(model,noHead,_status))return false;
   for(uint v=0;v<layered.pose.size();++v){layerBodyChanges+=(layered.pose[v]-noBodyBlend.pose[v]).length()>.01f;layerHeadChanges+=(layered.pose[v]-noHead.pose[v]).length()>.01f;}
   if(!poseYawnMovement(model,layered,tail,hit,front,flags,1,input,rng,_status))return false;
   for(const auto &p:layered.pose)if(!(fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000))return fail("Three-channel Yawn body produced nonfinite geometry");
   if(layered.normalPose.size()!=model.mesh.vertices.size())return fail("Three-channel Yawn pose lost its normals");++layerUpdates;
  }
 }
 if(layerUpdates!=216 || !layerBodyChanges || !layerHeadChanges)return fail("Original Yawn body blend or independent third head channel is absent");
 debug("HD Yawn three-channel pose: PASS %u original-model updates, %u body-blend/%u head-layer changed vertices across both locomotion pairs, three head clips and three byte weights; movement targets/query responses are controlled",layerUpdates,layerBodyChanges,layerHeadChanges);
 if(!_sound->verifyYawnAudio(_status))return false;
 // Scalar setup and shared clocks feed the existing original-model pose
 // adapter. These targets/velocities and no-wall queries are controlled;
 // this fixture does not activate the missing action dispatcher in gameplay.
 uint sharedUpdates=0,sharedChanges=0;
 for(uint difficulty=0;difficulty<4;++difficulty){
  CampaignRandom rng;YawnControlState control;YawnBodyState tail;uint32 flags=8;
  if(!initializeYawnControl(0x210,0,difficulty,Math::Vector3d(0,1.2f,0),0,rng,control) || control.damage.health!=(difficulty==3 ? 2250:3000) || control.damage.flags!=0x20 || control.damage.headBone!=18)return fail("Original Yawn setup health/profile differs");
  EnemyActor posed;posed.scale=1;posed.motion=0;posed.position=control.position;posed.yaw=control.front.heading;
  YawnHit hit;hit.flags=1;hit.weapon=2;hit.bone=20;hit.actorY=1.2f;hit.attackerY=1.2f;YawnDamageResult damage;
  const int health=control.damage.health;if(!applyYawnHit(control.damage,hit,rng,damage) || !damage.consumed || control.damage.health!=health-91 || !control.damage.bodyPulse[4])return fail("Original body hit did not feed Yawn shared clocks");
  control.damage.voiceClock=3;YawnMovementInput input;input.player=Math::Vector3d(200,0,100);input.path=Math::Vector3d(100,0,300);input.velocity=Math::Vector3d(0,0,1);
  Common::Array<Math::Vector3d> previous;
  for(uint tick=0;tick<60;++tick){
   posed.frame=playbackFrame(model.motions[0],tick);control.bodyMarker=true;control.joints[0].positionOverride=true;
   if(!advanceYawnSharedTimers(control,1) || control.bodyMarker || control.joints[0].positionOverride || !control.joints[0].enabled)return fail("Yawn shared frame did not reset only transient joint controls");
   if(!poseYawnMovement(model,posed,tail,control.damage,control.front,flags,1,input,rng,_status))return false;
   for(uint v=0;v<posed.pose.size();++v){const auto &point=posed.pose[v];if(!(fabsf(point.x())<100000 && fabsf(point.y())<100000 && fabsf(point.z())<100000))return fail("Shared Yawn control produced nonfinite model geometry");if(!previous.empty())sharedChanges+=(point-previous[v]).length()>.01f;}
   previous=posed.pose;++sharedUpdates;
  }
  if(control.damage.voiceClock || control.damage.shake>0 || control.damage.health!=health-91 || control.damage.stamina!=0)return fail("Yawn shared damage/voice/attack clocks did not advance independently");
 }
 if(sharedUpdates!=240 || sharedChanges<100)return fail("Yawn shared-control fixture has no animated output");
 debug("HD Yawn shared control: PASS all4 scalar setup profiles, actual model body hits and %u timer/pose updates/%u changed vertices; target/velocity/no-wall inputs are controlled, attack dispatch and campaign activation remain pending",sharedUpdates,sharedChanges);
 // The real reaction dispatcher selects/closes clips here. Head-angle capture,
 // motion blending, movement target, visual effects and scene responses
 // are explicitly controlled; this is not the normal actor owner.
 class ReactionModelFixture : public YawnFrameHost,public YawnPathQueries,public YawnDamageEvents,public YawnSeparationHost,public YawnActorBaseHost,public PlayerDirectDamageEvents {public:
  const EnemyModel &model;SoundSystem &sound;EnemyActor actor;YawnBodyState body;YawnActorBaseState baseActor;Common::String error;
  bool failed=false,following=true,clear=false;float heading=0;uint updates=0,changes=0,headClips=0,voices=0,headChanges=0;
  uint contacts=0,latches=0,captureHits=0,effectRequests=0,markerFlags=0;
  PlayerDirectDamageState damageVictim;PlayerDirectDamageOwner directOwner;Common::Array<PlayerDirectDamagePacket> directQueue;
  uint directRequests=0,directApplied=0;
  bool queueDirectDamage(const PlayerDirectDamagePacket &packet,CampaignRandom &)override{directQueue.push_back(packet);++directRequests;return true;}
  bool dispatchDirectDamage(CampaignRandom &random){
   for(const auto &packet:directQueue){bool accepted=false;if(!receivePlayerDirectDamage(damageVictim,packet,random,accepted) || !accepted)return false;++directApplied;}
   directQueue.clear();playerHP=damageVictim.health;return true;
  }
  uint blendRequests=0,offsetEffects=0,samples=0,queryFlags=0xffffffff,actorAreaQueries=0,routeRequests=0,pathRequests=0;
  const RouteGraph *graph=nullptr;uint rayQueries=0,rayHits=0,nodeReads=0,physicalReads=0;
  uint routeQueries=0,routeBlocked=0,routeWaypoints=0;
  const YawnSceneLineQueries *roomLines=nullptr;
  const YawnBodyCollision *bodyCollision=nullptr;const YawnMotionCollision *rootCollision=nullptr;
  const YawnSceneSphere *areaSphere=nullptr;const RouteActorRegistry *routeActors=nullptr;
  uint routeActorQueries=0,routeActorOwners=0,roomAreas=0,roomAreasBlocked=0,reactionClearance=0,reactionObstructed=0,roomSegments=0,roomSight=0,roomSightHits=0;Math::Vector3d suppliedPlayerJoint;
  // Separate point/normal interfaces: their identical C++ signatures do not
  // imply that a route hit point is the path correction's reported normal.
  class RouteFixture:public CrowRouteObstructionQueries {
   ReactionModelFixture &_owner;
  public:
   RouteFixture(ReactionModelFixture &owner):CrowRouteObstructionQueries(0x210,CrowRouteFilter()),_owner(owner){}
   bool actors(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked)override{
    ++_owner.routeActorQueries;if(!_owner.routeActors)return false;
    RouteActorQueryResult result;if(!queryRouteActors(*_owner.routeActors,from,to,result))return false;
    _owner.routeActorOwners+=_owner.routeActors->entries.size();blocked=result.hit;return true;
   }
   bool required(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked)override{
    if(!_owner.roomLines)return _owner.required(from,to,blocked);
    ++_owner.routeQueries;
    if(!CrowRouteObstructionQueries::required(from,to,blocked))return false;
    if(blocked)++_owner.routeBlocked;return true;
   }
   bool segment(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &point)override{
    if(_owner.roomLines){++_owner.roomSegments;return _owner.roomLines->route(from,to,hit,point);}
    Math::Vector3d normal;if(!_owner.segment(from,to,hit,normal))return false;
    point=to;if(hit){const float a=from.x()*_owner.wallNormal.x()+from.z()*_owner.wallNormal.z()-_owner.wallDistance;
     const float b=to.x()*_owner.wallNormal.x()+to.z()*_owner.wallNormal.z()-_owner.wallDistance;
     point=from+(to-from)*(a/(a-b));}return true;
   }
  } routeOwner;
  bool required(const Math::Vector3d &from,const Math::Vector3d &to,bool &blocked){
   // Controlled source4f1230 boundary, with the same synthetic plane as the
   // path probe. Actor enumeration and raised room rays remain separate work.
   ++routeQueries;const float a=from.x()*wallNormal.x()+from.z()*wallNormal.z()-wallDistance,b=to.x()*wallNormal.x()+to.z()*wallNormal.z()-wallDistance;
   blocked=wall && ((a>0 && b<=0) || (a<0 && b>=0));if(blocked)++routeBlocked;return true;
  }
  bool wall=false;Math::Vector3d wallNormal=Math::Vector3d(-.7071067690849304f,0,-.7071067690849304f);float wallDistance=0;
  int waypointCount() override{++pathRequests;return graph ? int(graph->points.size()):-1;}
  bool waypoint(uint index,Math::Vector3d &point) override{if(!graph || index>=graph->points.size())return false;++nodeReads;point=graph->points[index].position;return true;}
  bool segment(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit,Math::Vector3d &normal) override{
   if(roomLines){++rayQueries;++roomSegments;if(!roomLines->path(from,to,hit,normal))return false;if(hit)++rayHits;return true;}
   ++rayQueries;const float a=from.x()*wallNormal.x()+from.z()*wallNormal.z()-wallDistance,b=to.x()*wallNormal.x()+to.z()*wallNormal.z()-wallDistance;
   hit=wall && ((a>0 && b<=0) || (a<0 && b>=0));normal=a<0 ? wallNormal*-1:wallNormal;if(hit)++rayHits;return true;
  }
  float physicalHeading() override{++physicalReads;return actor.yaw;}
  Math::Vector3d separationRoot=Math::Vector3d(200,1.2f,100),playerPush;
  uint separationCalls=0,separationCircles=0,playerShifts=0;float peakPlayerShift=0;
  uint playerAction() override{return 0;}
  Math::Vector3d playerPendingDisplacement() override{return playerPush;}
  float playerRadius() override{return 20;} // Controlled player profile, not an authored-profile binding.
  float playerFootOffset() override{return 0;}
  bool shiftPlayer(const Math::Vector3d &v) override{++playerShifts;peakPlayerShift=MAX(peakPlayerShift,v.length());playerPush.x()+=v.x();playerPush.y()=v.y()+playerPush.y();playerPush.z()=v.z()+playerPush.z();return true;}
  bool bodyOwnedByPlayer() override{return false;} // Explicit Yawn-owned diagnostic body.
  bool shiftPlayerImmediately(const Math::Vector3d &) override{failed=true;return false;}
  bool separate(const Common::Array<YawnContactCircle> &circles) override{++separationCalls;separationCircles+=circles.size();return resolveYawnPlayerCircles(circles,*this);}
  bool bodyPair(uint id,Math::Vector3d &point,Math::Vector3d &parent,bool &present) override{
   present=false;for(uint i=0;i<model.bones.size();++i)if(model.bones[i].animationId==id){const uint p=model.bones[i].parent;if(p==255)return true;if(i>=actor.bonePose.size() || p>=model.bones.size() || p>=actor.bonePose.size())return false;point=bonePoint(id);parent=bonePoint(model.bones[p].animationId);present=true;return !failed;}return true;
  }
  bool actorBaseBone(byte id,Math::Vector3d &point,bool &present) override {
   present=false;for(uint i=0;i<model.bones.size();++i)if(model.bones[i].animationId==id) {
    if(i>=actor.bonePose.size())return false;point=bonePoint(id);present=true;return !failed;
   }return true;
  }
  uint frameCalls[8]={},frameDispatches=0,visibilityQueries=0,postVoices=0,damageHits=0,bloodRequests=0,damageVoices=0,reactionFrames=0;int32 healthLost=0;
  bool frame(YawnFrameOperation op,YawnControlState &s,CampaignRandom &random) override{
   ++frameCalls[op];
   if(op==kYawnFrameBaseActor)return advanceYawnActorBase(baseActor,*this);
   if(op==kYawnFrameBodyFinalize)return advanceYawnBodyDimensions(baseActor.body);
   if(op==kYawnFrameBodyPost)return advanceYawnPlayerSeparation(s,1,*this); // Replay uses source unit step1.
   if(op==kYawnFrameDamage){YawnDamageResult result;const int32 hp=s.damage.health;
    if(!consumeYawnHit(s,random,*this,*this,result))return false;
    if(result.consumed){++damageHits;healthLost+=hp-s.damage.health;}return true;
   }
   // Explicit actor-registration/post-effect owners for this model
   // replay. No player capture is silently accepted by the fixture.
   if(op==kYawnFramePoisonCapture){failed=true;return false;}return true;
  }
  bool blood(YawnDamageState &,const YawnHit &,CampaignRandom &random) override{++bloodRequests;random.next();return true;} // Controlled5d3e80 geometry owner, retains its direct draw.
  bool defeated(YawnDamageState &,CampaignRandom &) override{failed=true;return false;} // This fixture grants no defeat/story state.
  bool counter(YawnDamageState &,CampaignRandom &) override{failed=true;return false;}
  bool voice(YawnDamageState &,const YawnSoundRequest &request,CampaignRandom &) override{if(!sound.yawnCue(request.cue,100)){failed=true;return false;}++damageVoices;return true;}
  bool playerFemale() override{return false;}
  float actorHeading() override{return actor.yaw;}
  uint room() override{return 0x210;}
  uint playerPrimary() override{return 0;}
  Math::Vector3d playerBonePoint(uint bone) override{if(bone)failed=true;return roomLines ? suppliedPlayerJoint:playerPoint();}
  bool visibility(const Math::Vector3d &from,const Math::Vector3d &to,bool &hit) override{
   if(roomLines){++visibilityQueries;++roomSight;if(!roomLines->visibility(from,to,hit))return false;if(hit)++roomSightHits;return true;}
   ++visibilityQueries;const float a=from.x()*wallNormal.x()+from.z()*wallNormal.z()-wallDistance,b=to.x()*wallNormal.x()+to.z()*wallNormal.z()-wallDistance;
   hit=wall && ((a>0 && b<=0) || (a<0 && b>=0));return true; // Supplied mode10/mask200 query answer.
  }
  bool dispatch(uint primary,YawnControlState &s,float units,CampaignRandom &random) override{
   ++frameDispatches;locomotion=primary==1 && (s.damage.substate==0 || s.damage.substate==1);
   if(primary==1)return advanceYawnPrimary1Action(s,units,random,*this);
   if(primary==2){++reactionFrames;return advanceYawnReaction(s,units,random,*this);}
   failed=true;return false;
  }
  bool locomotion=false,staging=false,repeatMotion=false;int32 playerHP=1400;
  ReactionModelFixture(const EnemyModel &m,SoundSystem &audio):model(m),sound(audio),routeOwner(*this){
   actor.scale=1;actor.position=Math::Vector3d(0,1.2f,0);
   // Explicit owned queue identities for this diagnostic. The live FC0/FC4
   // registry lookup and paired capture manager are separate owners.
   damageVictim.bound=damageVictim.present=true;damageVictim.health=playerHP;damageVictim.identityLow=0x60;damageVictim.identityHigh=0x10001;
   directOwner.bound=true;directOwner.attackerLow=0x80;directOwner.attackerHigh=0x20002;
  }
  bool playerPresent() override{return true;}
  bool effectsSuppressed() override{return true;}
  float playerHeading(const YawnControlState &) override{return heading;}
  Math::Vector3d bonePoint(uint id) override{
   for(uint b=0;b<model.bones.size();++b){
    if(model.bones[b].animationId==id && b<actor.bonePose.size()){
     const auto point=actor.bonePose[b].getPosition();const float sine=sinf(actor.yaw),cosine=cosf(actor.yaw);
     return actor.position+Math::Vector3d(point.x()*cosine+point.z()*sine,point.y(),point.z()*cosine-point.x()*sine);
    }
   }
   failed=true;return actor.position;
  }
  Math::Vector3d playerPoint() override{return separationRoot;}
  int32 playerHealth() override{return playerHP;}
  uint invoke(YawnReactionOperation op,YawnControlState &s,CampaignRandom &random,uint a,uint b,uint32 c,uint) override{
   if(op==kYawnSetPhysicalHeading)memcpy(&actor.yaw,&a,4);
   if(op==kYawnPlayerAction || op==kYawnPlayerActionFrame)return 0; // Supplied uncaptured player fixture.
   if(op==kYawnHiddenPosition)s.position=actor.position=Math::Vector3d(1000000,1000000,1000000);
   if(op==kYawnResetEuler)actor.yaw=0;
   if(op==kYawnQueryFlags)queryFlags=a ? queryFlags|b:queryFlags&b; // Notification owner supplied.
   if(op==kYawnTargetActorArea || op==kYawnAttackPlayerArea){
    if(op==kYawnTargetActorArea)++actorAreaQueries;
    if(areaSphere){
     bool areaClear=false;
     if(!areaSphere->clearArea(op==kYawnTargetActorArea ? s.position:playerPoint(),float(a),areaClear)){failed=true;return 0;}
     ++roomAreas;if(!areaClear)++roomAreasBlocked;return areaClear;
    }
    return 0; // Older reaction/attack branch fixtures supply an obstructed area.
   }
   if(op==kYawnRouteTarget){float x,y,z;memcpy(&x,&a,4);memcpy(&y,&b,4);memcpy(&z,&c,4);const Math::Vector3d target(x,y,z);++routeRequests;if(!selectCachedActorRoute(graph,0x210,s.position,target,routeOwner,s.routing,s.path))failed=true;else if(s.path!=target)++routeWaypoints;}
   if(op==kYawnMovementHeading)s.front.heading=actor.yaw;
   if(op==kYawnMovementOffsetEffect)++offsetEffects;
   if(op==kYawnMovementBlend){
    if(a>=model.motions.size() || s.bodyMotionB>=model.motions.size() || !model.motions[a].frames || !model.motions[s.bodyMotionB].frames){failed=true;return 0;}
    // Controlled transition sampling, as in the reaction fixture. Original
    // controller arguments/call order are compared separately; this adapter
    // tests actual three-slot sampling, not original transition-time ownership.
    const float start=float(uint32(int32(s.bodyStartFrame)));
    if(actor.motion!=a){actor.motion=a;actor.frame=start;}
    if(actor.secondaryMotion!=s.bodyMotionB){actor.secondaryMotion=s.bodyMotionB;actor.secondaryFrame=start;}
    actor.secondaryWeight=s.bodyControllerWeight;++blendRequests;
   }
   if(op==kYawnReactionMotion){if(a>=model.motions.size() || !model.motions[a].frames){failed=true;return 0;}if(!repeatMotion || actor.motion!=a){actor.motion=a;actor.frame=MIN(float(b),float(model.motions[a].frames-1));markerFlags=0;}}
   if(op==kYawnReactionBindHead)s.damage.headBone=a;
   if(op==kYawnReactionHeadAssign){
    if(a>=model.motions.size() || !model.motions[a].frames){failed=true;return 0;}
    if(actor.tertiaryMotion!=a){actor.tertiaryMotion=a;actor.tertiaryFrame=0;}actor.tertiaryWeight=255;++headClips;
   }
   if(op==kYawnReactionHeadFinished)return actor.tertiaryMotion<model.motions.size() && actor.tertiaryFrame>=model.motions[actor.tertiaryMotion].frames-1;
   if(op==kYawnReactionVoiceCue){if(!sound.yawnCue(a,100))failed=true;else{++voices;if(a==49)++postVoices;}}
   if(op==kYawnOwnedEffect)++effectRequests;
   if(op==kYawnAttackLatch)++latches;
   if(op==kYawnAttackContact){++contacts;playerHP-=200;return 1;}
   if(op==kYawnAttackCaptureDamage){
    ++captureHits;damageVictim.health=playerHP;bool lethal=false;
    if(!requestPlayerDirectDamage(damageVictim,0,0,2,directOwner,random,*this,lethal) || !lethal)failed=true;
   }
   if(op==kYawnReactionMarker || op==kYawnAttackMotionWindow)return markerFlags&a;
   if(op==kYawnReactionFollow)following=true;
   if(op==kYawnReactionSample){following=false;if(staging){actor.position=s.position;if(!poseEnemy(model,actor,error))failed=true;else ++samples;}}
   if(op==kYawnReactionSolve){
    const auto before=actor.pose;YawnMovementInput input;input.player=input.path=Math::Vector3d(200,1.2f,100);input.velocity=s.localVelocity;
    if(roomLines){input.player=playerPoint();input.path=s.path;}
    auto primaryOnly=actor;auto primaryTail=body;auto primaryDamage=s.damage;auto primaryFront=s.front;auto primaryFlags=s.commonFlags;auto primaryRandom=random;
    const bool ok=following ? poseYawnMovement(model,actor,body,s.damage,s.front,s.commonFlags,1,input,random,error,bodyCollision,rootCollision):poseYawnBody(model,actor,body,s.damage,s.commonFlags,1,random,error,bodyCollision);
    if(!ok){failed=true;return 0;}
    // Compare the same update from identical pre-pose state with the head
    // layer disabled. A clip request alone does not prove visible geometry.
    if(actor.tertiaryWeight && actor.tertiaryFrame>0 && updates%10==0){
     primaryOnly.tertiaryWeight=0;
     const bool primaryOK=following ? poseYawnMovement(model,primaryOnly,primaryTail,primaryDamage,primaryFront,primaryFlags,1,input,primaryRandom,error,bodyCollision,rootCollision):poseYawnBody(model,primaryOnly,primaryTail,primaryDamage,primaryFlags,1,primaryRandom,error,bodyCollision);
     if(!primaryOK){failed=true;return 0;}
     for(uint v=0;v<actor.pose.size();++v)headChanges+=(actor.pose[v]-primaryOnly.pose[v]).length()>.01f;
    }
    s.position=actor.position;
    for(uint v=0;v<actor.pose.size();++v){const auto &p=actor.pose[v];if(!(fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000)){failed=true;return 0;}if(!before.empty())changes+=(p-before[v]).length()>.01f;}
    ++updates;
   }
   if(op==kYawnReactionAdvanceMotion){
    if(actor.tertiaryMotion<model.motions.size())actor.tertiaryFrame=MIN(float(model.motions[actor.tertiaryMotion].frames-1),actor.tertiaryFrame+1);
    if(locomotion){
     actor.frame=playbackFrame(model.motions[actor.motion],actor.frame+1);
     if(actor.secondaryMotion<model.motions.size())actor.secondaryFrame=playbackFrame(model.motions[actor.secondaryMotion],actor.secondaryFrame+1);
     return 0;
    }
    const float end=model.motions[actor.motion].frames-1;markerFlags=0;if(actor.frame>=end)return 1;actor.frame=MIN(end,actor.frame+1);
    if(actor.motion<model.signals.size())for(const auto &signal:model.signals[actor.motion])if(signal.frame==uint(actor.frame))markerFlags|=signal.flags;
   }
   if(op==kYawnReactionCanAdvance){
    if(areaSphere && roomLines){
     const auto head=bonePoint(s.damage.headBone);if(failed)return 0;bool allowed=false;
     if(!queryYawnReactionClearance(s.front.heading,s.front.turn,head,*areaSphere,*roomLines,allowed)){failed=true;return 0;}
     ++reactionClearance;if(!allowed)++reactionObstructed;return allowed;
    }
    return clear;
   }
   return 0;
  }
 };
 if(_roomRoutes.points.size()!=24 || _roomRoutes.lines.size()!=92 || _roomRoutes.next.size()!=576)return fail("Original attic route graph changed");
 uint targetProfiles=0,targetUpdates=0,targetChanges=0,targetRoutes=0,targetCorrections=0,targetAreas=0,targetRays=0,targetHits=0,targetNodes=0,cachedQueries=0,cachedBlocked=0,cachedWaypoints=0,frameDispatches=0,frameVisibility=0,frameDamage=0,framePostVoices=0,damageHits=0,bloodRequests=0,damageVoices=0,reactionFrames=0;int32 healthLost=0;uint contactCalls=0,contactCircles=0,contactShifts=0,nearChecks=0,farChecks=0;float contactPeak=0;
 float targetPeak=0;
 uint modelWeaponHits=0,modelWeaponQueries=0;
 // Explicit owned room-SBC fixture. This exercises the source weapon profile
 // and publication over installed geometry; actual C8 gameplay registration
 // remains a separate binding, not an inferred empty family in this test.
 if(!_roomCollision)return fail("Yawn weapon fixture lost its owned room collision resources");
 CollisionExtendedScene weaponRegistrations;weaponRegistrations.bound=weaponRegistrations.c8Enabled=weaponRegistrations.c9Enabled=true;weaponRegistrations.roots=&_roomCollision->registry;
 CollisionLineScene weaponScene;weaponScene.registries=&weaponRegistrations;
 class WeaponPublication:public CollisionLineScenePublicationHost {
 public:
  bool notifyPrimaryLineSceneSelection(CollisionLineSceneIdentity &,bool &,uint32)override{return false;}
  bool notifyFallbackLineSceneSelection(CollisionLineSceneResult &,bool &,uint32)override{return false;}
  bool finalLineSceneCategory(const CollisionLineSceneIdentity &,uint32 &)override{return false;}
 } weaponPublication;
 WeaponSceneVisibility weaponVisibility(weaponScene,sourceCollisionLineConfig(),weaponPublication);
 const auto weaponQuery=[&](ReactionModelFixture &host,YawnControlState &control,uint weapon)->bool {
  const uint item=weapon==1 ? 2:weapon==3 ? 6:3;
  if(!selectWeaponBank(item))return false;
  YawnModelWeaponPose pose(model,host.actor);Math::Matrix4 victimRoot;KnifeTarget target;target.actor=30;
  if(!pose.root(victimRoot) || !buildYawnWeaponTarget(host.actor.position,victimRoot,pose,target) || target.capsules.size()!=28)return false;
  Common::Array<KnifeTarget> targets;targets.push_back(target);
  for(uint height=0;height<3;++height){
   Common::Array<Math::Matrix4> playerBones;Common::Array<Math::Vector3d> vertices;
   if(!posePlayer(_playerMesh,_bones,&_motions[0x221+height],0,vertices,_status,false,&playerBones))return false;
   int rootId=-1,bone2=-1;for(uint i=0;i<_bones.size();++i){if(_bones[i].animationId==0)rootId=i;if(_bones[i].animationId==2)bone2=i;}
   if(rootId<0 || bone2<0)return false;
   for(uint part:{0U,7U,14U,27U})for(uint heading=0;heading<32;++heading){
    const float yaw=heading*float(M_PI/16),distance=weapon==1 ? 80.f:250.f;
    const auto point=target.capsules[part].bottom+Math::Vector3d(0,target.capsules[part].height*.5f,0);
    Math::Vector3d feet=point-Math::Vector3d(sinf(yaw)*distance,0,cosf(yaw)*distance);float floor;
    if(!floorHeight(_collisionMesh,feet.x(),feet.z(),0,50,50,floor))continue;feet.y()=floor;
    const auto worldPoint=[&](const Math::Vector3d &local){return feet+Math::Vector3d(local.x()*cosf(yaw)+local.z()*sinf(yaw),local.y(),local.z()*cosf(yaw)-local.x()*sinf(yaw));};
    Math::Vector3d root;if(!prepareWeaponVisibilityOrigin(feet,2,_bones,playerBones,root))return false;
    Common::Array<uint> accepted;++modelWeaponQueries;
    const bool ok=weapon==1 ? selectKnifeTargets(height,feet,yaw,root,weaponVisibility,targets,accepted):weapon==3 ? selectShotgunTargets(height,feet,yaw,root,weaponVisibility,targets,accepted):selectHandgunTargets(height,feet,yaw,root,weaponVisibility,targets,accepted);
    if(!ok)return false;if(accepted.empty())continue;
    Math::Matrix4 attacker;attacker.setToIdentity();attacker(0,0)=cosf(yaw);attacker(0,2)=sinf(yaw);attacker(2,0)=-sinf(yaw);attacker(2,2)=cosf(yaw);attacker.setPosition(feet);
    Math::Matrix4 inverse;Common::Array<YawnWeaponMidpoint> midpoints;uint bone;
    if(!prepareYawnWeaponFrame(height,yaw,worldPoint(playerBones[bone2].getPosition()),inverse) || !sampleYawnWeaponMidpoints(attacker,pose,midpoints) || !rankYawnWeaponBones(midpoints,inverse,yawnWeaponBoneRange(weapon),bone))return false;
    YawnWeaponHitPacket packet;packet.flags=1;packet.bone=bone;packet.weapon=weapon;packet.hitClock=10;
    if(!latchYawnWeaponHit(control,packet))return false;
    host.separationRoot=feet;++modelWeaponHits;return true;
   }
  }
  return false;
 };
 for(uint difficulty=0;difficulty<4;++difficulty)for(uint setting=0;setting<2;++setting){
  CampaignRandom rng;YawnControlState control;
  if(!initializeYawnControl(0x210,setting,difficulty,Math::Vector3d(0,1.2f,0),0,rng,control))return false;
  ReactionModelFixture host(model,*_sound);host.repeatMotion=true;host.graph=&_roomRoutes;host.wall=setting==0;host.wallDistance=-70;host.actor.position=control.position;host.actor.yaw=control.front.heading;
  if(!poseEnemy(model,host.actor,_status))return false;
  control.headMotionPhase=0;control.postVoiceClock=3; // Explicit source-clock expiry fixture.
  for(uint tick=0;tick<180;++tick){
   host.playerPush=Math::Vector3d(); // Explicit per-frame fixed-player input; actual player movement owner remains separate.
   if(tick==30 || tick==75 || tick==120 || tick==150){
    const uint weapon=tick==30 ? 3:tick==150 ? 1:2;
    if(!setting){if(!weaponQuery(host,control,weapon))return fail("Actual attic Yawn weapon profile did not produce a floor-supported unobstructed hit");}
    else{control.pendingHit.flags=1;control.pendingHit.weapon=weapon;control.pendingHit.bone=tick==75 ? 20:0;} // Explicit other-setting hit fixture remains separate.
   }
   if(!advanceYawnFrame(control,1,rng,host,host) || host.failed)return fail("Yawn original frame/target/pursuit/model replay failed");
   targetPeak=MAX(targetPeak,control.localVelocity.z());
   if(host.actor.normalPose.size()!=model.mesh.vertices.size())return fail("Yawn pursuit model lost matching normals");
  }
  if(host.frameCalls[kYawnFrameBaseActor]!=180 || host.frameCalls[kYawnFrameBodyFinalize]!=180 || host.baseActor.body.updates || host.baseActor.body.radius!=50 || host.baseActor.body.offset)return fail("Yawn base actor/body dimensions did not run their source owners");
  YawnActorBaseState anchors=host.baseActor;anchors.boneIds[0]=0;anchors.boneIds[1]=17;
  if(!advanceYawnActorBase(anchors,host))return fail("Original Yawn posed anchor sampling failed");
  for(uint i=0;i<2;++i){const auto expected=host.bonePoint(anchors.boneIds[i]);if(anchors.points[i]!=Math::Vector4d(expected.x(),expected.y(),expected.z(),0))return fail("Yawn cached anchor does not match its current model bone");}
  if(!host.updates || !host.changes || !host.headClips || (!setting && (!host.routeRequests || !host.pathRequests)))return fail("Yawn target replay did not exercise original decisions, body or head");
  contactCalls+=host.separationCalls;contactCircles+=host.separationCircles;contactShifts+=host.playerShifts;contactPeak=MAX(contactPeak,host.peakPlayerShift);
  // Contact-only copies use the actual posed tail near and far from the
  // controlled player; they do not alter this replay's campaign or AI state.
  auto contactControl=control;contactControl.damage.setting=0;contactControl.damage.flags=0;
  const auto tailPoint=host.bonePoint(24);host.separationRoot=Math::Vector3d(tailPoint.x(),host.actor.position.y(),tailPoint.z());host.playerPush=Math::Vector3d();
  const uint beforeNear=host.playerShifts;
  if(!advanceYawnPlayerSeparation(contactControl,1,host) || host.failed || host.playerShifts==beforeNear || !(host.playerPush.length()>0))return fail("Original posed Yawn body did not separate an overlapping player");++nearChecks;
  host.separationRoot=Math::Vector3d(10000,host.actor.position.y(),10000);host.playerPush=Math::Vector3d();const uint beforeFar=host.playerShifts;
  if(!advanceYawnPlayerSeparation(contactControl,1,host) || host.playerShifts!=beforeFar || host.playerPush.length())return fail("Original posed Yawn body displaced a distant player");++farChecks;
  ++targetProfiles;targetUpdates+=host.updates;targetChanges+=host.changes;targetRoutes+=host.routeRequests;targetCorrections+=host.pathRequests;targetAreas+=host.actorAreaQueries;targetRays+=host.rayQueries;targetHits+=host.rayHits;targetNodes+=host.nodeReads;cachedQueries+=host.routeQueries;cachedBlocked+=host.routeBlocked;cachedWaypoints+=host.routeWaypoints;frameDispatches+=host.frameDispatches;frameVisibility+=host.visibilityQueries;frameDamage+=host.frameCalls[kYawnFrameDamage];framePostVoices+=host.postVoices;damageHits+=host.damageHits;bloodRequests+=host.bloodRequests;damageVoices+=host.damageVoices;reactionFrames+=host.reactionFrames;healthLost+=host.healthLost;
 }
 _sound->stopYawnAudio();
 if(targetProfiles!=8 || targetPeak<=1 || !targetAreas || !targetRays || !targetNodes || !targetHits || !cachedQueries || !cachedBlocked || !cachedWaypoints || frameDispatches!=1440 || frameVisibility!=1440 || frameDamage!=1440 || framePostVoices!=8 || damageHits!=32 || bloodRequests!=32 || !damageVoices || !reactionFrames || healthLost<=0 || !contactCalls || !contactCircles || nearChecks!=8 || farChecks!=8)return fail("Original Yawn pursuit did not accelerate or issue actor-area queries");
 debug("HD Yawn target/pursuit: PASS %u original-model profiles/%u updates, %u changed vertices/%u route requests/%u waypoint scans/%u actor-area queries, peak speed %.3f; %u segment queries/%u wall hits/%u authored waypoint reads across original24-point attic graph; path correction, cached routing and acceleration run; segment/area answers and entry owners supplied",targetProfiles,targetUpdates,targetChanges,targetRoutes,targetCorrections,targetAreas,targetPeak,targetRays,targetHits,targetNodes);
 debug("HD Yawn actor/body owners: PASS 1440 original base ticks/1440 body interpolation ticks; source-disabled anchor defaults retained, 16 actual posed-bone anchor checks; original B0/CC empty functions verified; collision/weapon registry remains separate");
 debug("HD Yawn frame orchestration: PASS %u actual primary1/2 dispatches/%u joint0 visibility queries/%u damage-owner requests; %u original cue49 voices; player distance/angle, height/visibility flags, shared timers and captured-primary postprocessing run; actor/post-effect owners and player joint are supplied",frameDispatches,frameVisibility,frameDamage,framePostVoices);
 if(modelWeaponHits!=16 || modelWeaponQueries<16)return fail("Attic model weapon queries did not reach every controller profile");
 debug("HD Yawn model weapons: PASS %u actual28-shape model hits/%u weapon queries, original player ready poses/bone2 visibility height, source group2/mask400/optionsF over installed room-SBC and full contact publication, floor-supported stances, limb ranking and typed10-unit ingress in source frame order; C8 registration is not represented by this owned root-only fixture; alternate setting uses explicit hit fixtures",modelWeaponHits,modelWeaponQueries);
 debug("HD Yawn queued damage: PASS %u consumed hits/%u blood-owner requests/%u original damage voices/%u actual reaction frames/%d health lost; source latch consumption, damage and reaction/audio order run; first-attic hits come from actual model/weapon queries, other-setting hits and blood geometry supplied",damageHits,bloodRequests,damageVoices,reactionFrames,healthLost);
 debug("HD Yawn player separation: PASS %u frame circle submissions/%u circles/%u deferred player shifts, peak %.3f; %u actual-model overlap checks/%u distant-player checks; scripted barriers and circle resolver run, player profile/position and post-movement owner remain supplied",contactCalls,contactCircles,contactShifts,contactPeak,nearChecks,farChecks);
 debug("HD Yawn cached routing: PASS %u source4f1230 requests/%u controlled obstructions/%u authored waypoint selections; retained start and recomputed destinations feed path correction on the real attic graph",cachedQueries,cachedBlocked,cachedWaypoints);
 // Replace the earlier controlled wall answers in a separate composed replay
 // with the actual loaded scene, source profiles and original sphere owner.
 // Bind source registry/body shapes from actual present pickups, and source
 // stationary area queries. Contact/capture/effect receivers and motion
 // transition timing remain explicit fixture boundaries; no boss activation.
 if(!_roomCollision || !_roomCollision->lineRegistries.bound || _enemySpawns.spawns.size()<2)return fail("Attic scene-query owner is not bound");
 auto pathProfile=sourceYawnPathLineProfile();CollisionLineSceneNotification pathNotification;pathNotification.bound=true;
 YawnSceneLineQueries roomLines(_roomCollision->lineScene,pathProfile,pathNotification,sourceCollisionLineConfig());
 const auto sphereManager=sourceYawnSphereManager();auto bodyProfile=sourceYawnSegmentSphereProfile(),rootProfile=sourceYawnConstructedRootSphereProfile();YawnSphereFrames sphereFrames;
 YawnSceneSphere bodySphere(*_roomCollision,sphereManager,bodyProfile,sphereFrames),rootSphere(*_roomCollision,sphereManager,rootProfile,sphereFrames);
 class CountedSphere:public YawnBodyCollision,public YawnMotionCollision {
  const YawnSceneSphere &_query;
 public:
  mutable uint calls=0,hits=0;
  CountedSphere(const YawnSceneSphere &query):_query(query){}
  bool sweep(const Math::Vector3d &from,const Math::Vector3d &to,float radius,Math::Vector3d &out,bool &hit)const override{
   ++calls;if(!_query.sweep(from,to,radius,out,hit))return false;if(hit)++hits;return true;
  }
 } bodyQueries(bodySphere),rootQueries(rootSphere);
 Math::Vector3d playerJoint;bool playerJointFound=false;
 if(_playerBonePose.size()!=_bones.size())return fail("Attic player joint0 pose is unavailable");
 for(uint i=0;i<_bones.size();++i)if(_bones[i].animationId==0){
  const auto p=_playerBonePose[i].getPosition();playerJoint=_playerPosition+Math::Vector3d(p.x()*cosf(_playerYaw)+p.z()*sinf(_playerYaw),p.y(),p.z()*cosf(_playerYaw)-p.x()*sinf(_playerYaw));playerJointFound=true;
 }
 if(!playerJointFound)return fail("Attic player joint0 mapping is unavailable");
 uint sceneFrames=0,sceneLines=0,sceneSight=0,sceneSightHits=0,sceneActorQueries=0,sceneActorOwners=0,sceneChanges=0,sceneAreas=0,sceneAreasBlocked=0,actorLifetimes=0,clearanceChecks=0,clearanceBlocked=0;
 for(uint difficulty=0;difficulty<4;++difficulty){
  // ProgressState's location is a save snapshot. Bind the live room owner
  // from current engine location, not a stale last-save room.
  ProgressState pickupProgress=_progress;pickupProgress.stage=_stage;pickupProgress.room=_room;pickupProgress.supplyDifficulty=difficulty;
  Common::Array<RoomPickup> pickups;
  if(!bindRoomPickups(2,0x10,_events,pickups,_status,difficulty,0))return false;
  // Owned collected-page replay, separate from live user progress. This
  // exercises native pickup lifetime; source shapes remain non-box, not
  // guessed mesh bounds. Even nonblocking pickups must be registered.
  AtticRouteActors collectedActors;
  if(!collectedActors.synchronize(pickups,pickupProgress) || collectedActors.registry().entries.empty())return fail("Actual attic pickup route owners are absent");
  const uint expected=originalPickupAllowed(0x33,difficulty,0) ? 2:1;
  if(collectedActors.registry().entries.size()!=expected)return fail("Attic route-owner difficulty selector differs");
  for(const auto &pickup:pickups){
   RouteActorQueryResult result;
   if(!queryRouteActors(collectedActors.registry(),pickup.position-Math::Vector3d(30,0,0),pickup.position+Math::Vector3d(30,0,0),result) || result.hit)return fail("Native pickup gained an invented route box");
   pickupProgress.campaign.set(3,pickup.collectedBit);
   if(!collectedActors.synchronize(pickups,pickupProgress))return fail("Collected attic route owner failed removal");++actorLifetimes;
  }
  if(!collectedActors.registry().entries.empty())return fail("Collected attic items remain route actors");
  pickupProgress=_progress;pickupProgress.stage=_stage;pickupProgress.room=_room;pickupProgress.supplyDifficulty=difficulty;AtticRouteActors actorScene;
  if(!actorScene.synchronize(pickups,pickupProgress))return false;
  CampaignRandom rng;YawnControlState control;
  if(!initializeYawnControl(0x210,0,difficulty,_enemySpawns.spawns[1].position,_enemySpawns.spawns[1].angles.y(),rng,control))return false;
  ReactionModelFixture host(model,*_sound);host.graph=&_roomRoutes;host.roomLines=&roomLines;host.bodyCollision=&bodyQueries;host.rootCollision=&rootQueries;host.routeActors=&actorScene.registry();host.areaSphere=&rootSphere;
  host.actor.position=control.position;host.actor.yaw=control.front.heading;host.repeatMotion=true;host.separationRoot=_playerPosition;host.suppliedPlayerJoint=playerJoint;
  if(!poseEnemy(model,host.actor,_status))return false;
  for(uint tick=0;tick<30;++tick){
   host.playerPush=Math::Vector3d();
   if(!actorScene.synchronize(pickups,pickupProgress))return false;
   if(!advanceYawnFrame(control,1,rng,host,host) || host.failed){_status=host.error;return fail("Actual attic scene Yawn frame failed");}
   ++sceneFrames;
  }
  sceneLines+=host.roomSegments;sceneSight+=host.roomSight;sceneSightHits+=host.roomSightHits;sceneActorQueries+=host.routeActorQueries;sceneActorOwners+=host.routeActorOwners;sceneChanges+=host.changes;sceneAreas+=host.roomAreas;sceneAreasBlocked+=host.roomAreasBlocked;
  // Probe source5d5370 with this actual current posed head. The headings
  // below are an owned boundary corpus, not invented encounter choreography.
  for(uint heading=0;heading<8;++heading){
   bool allowed=false;const auto head=host.bonePoint(control.damage.headBone);
   if(host.failed || !queryYawnReactionClearance(heading*float(M_PI/4),(int(heading%3)-1)*.3f,head,rootSphere,roomLines,allowed))return fail("Actual attic reaction clearance failed");
   ++clearanceChecks;if(!allowed)++clearanceBlocked;
  }
  if(!difficulty)for(uint view:{1U,2U,5U}){
   if(!loadBackground(view))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;
   drawPlayer(image,model.mesh,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),host.actor.position,host.actor.yaw,depth,&model.materials,&model.textures,&host.actor.pose,nullptr,&host.actor.normalPose);
   if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("yawn-bound-scene-cut%u.png",view))).createWriteStream());
    if(!out || !Image::writePNG(*out,image)){image.free();return false;}}
   image.free();
  }
 }
 if(sceneFrames!=120 || sceneSight!=120 || !sceneLines || !sceneChanges || !bodyQueries.calls || !rootQueries.calls || !sceneActorQueries || !sceneActorOwners || !sceneAreas || actorLifetimes!=7 || clearanceChecks!=32)return fail("Actual attic scene replay did not reach each collision owner");
 debug("HD Yawn bound scene: PASS %u actual-model frames/%u changed vertices, %u full path/route segment queries, %u joint0 sight queries/%u blocked, %u body sphere calls/%u XZ corrections, %u root sphere calls/%u XZ corrections; %u category5/6 queries/%u actual pickup-owner visits/%u collected lifetimes, %u stationary area queries/%u obstructed; real owned main/extra SBC, source profiles/publication/sliding/ordered actor shapes; encounter/capture/effect/animation transition ownership pending",sceneFrames,sceneChanges,sceneLines,sceneSight,sceneSightHits,bodyQueries.calls,bodyQueries.hits,rootQueries.calls,rootQueries.hits,sceneActorQueries,sceneActorOwners,actorLifetimes,sceneAreas,sceneAreasBlocked);
 debug("HD Yawn reaction clearance: PASS %u actual posed-head stationary sphere/line chains/%u obstructed in source100/200/300/400 order; direction corpus controlled, scene/profile/query answers real",clearanceChecks,clearanceBlocked);
 uint idleSequences=0,idleUpdates=0,idleChanges=0,stagingSamples=0;
 for(uint difficulty=0;difficulty<4;++difficulty){
  CampaignRandom rng;YawnControlState control;
  if(!initializeYawnControl(0x210,0,difficulty,Math::Vector3d(0,1.2f,0),0,rng,control))return false;
  ReactionModelFixture host(model,*_sound);host.repeatMotion=true;host.staging=true;
  control.damage.substate=8;
  if(!advanceYawnPrimary1Action(control,1,rng,host) || host.failed || control.position.x()!=1000000 || (host.queryFlags&0x12))return fail("Yawn hidden action did not move/sample/disable original query bits");
  // Explicit encounter transition fixture, not a played entry cinematic.
  control.damage.substate=9;control.damage.phase=0;control.damage.parameter=1;
  uint ticks=0;
  while(control.damage.substate==9 && ticks++<1000){
   if(!advanceYawnPrimary1Action(control,1,rng,host) || host.failed)return fail("Yawn emergence action/model fixture failed");
  }
  if(ticks>=1000 || control.damage.substate || control.damage.phase || control.damage.parameter || control.position.x()!=352.70001220703125f || control.position.z()!=211.3000030517578f || !(host.queryFlags&0x10) || host.actor.normalPose.size()!=model.mesh.vertices.size())return fail("Yawn emergence did not complete its original clip and recover to idle");
  stagingSamples+=host.samples;host.staging=false;control.headMotionPhase=0;control.localVelocity.z()=1;control.path=Math::Vector3d(200,1.2f,100);control.targetDistanceSquared=200000;control.targetAngle=1;
  for(uint tick=0;tick<180;++tick){
   host.locomotion=control.damage.substate==0 || control.damage.substate==1;
   if(!advanceYawnSharedTimers(control,1) || !advanceYawnPrimary1Action(control,1,rng,host) || host.failed)return fail("Yawn idle/primary1 dispatcher/model fixture failed");
  }
  if(!host.changes || !host.headClips || !host.updates)return fail("Yawn idle dispatcher did not animate original body/head");
  ++idleSequences;idleUpdates+=host.updates;idleChanges+=host.changes;
 }
 _sound->stopYawnAudio();
 debug("HD Yawn idle/staging: PASS %u original-model sequences/%u body updates, %u changed vertices/%u hidden-emergence samples; all primary1 actions dispatch, original clips complete to idle; scene, repeated-motion transition, query notification and entry owners supplied",idleSequences,idleUpdates,idleChanges,stagingSamples);
 uint movementSequences=0,movementUpdates=0,movementChanges=0,movementBlends=0,movementEffects=0;
 for(uint difficulty=0;difficulty<4;++difficulty)for(uint pair=0;pair<2;++pair){
  CampaignRandom rng;YawnControlState control;
  if(!initializeYawnControl(0x210,0,difficulty,Math::Vector3d(0,1.2f,0),0,rng,control))return false;
  control.damage.substate=1;control.headMotionPhase=0;control.localVelocity.z()=1;control.path=Math::Vector3d(200,1.2f,100);control.targetDistanceSquared=pair ? 200000:10000;
  ReactionModelFixture host(model,*_sound);host.locomotion=true;
  for(uint tick=0;tick<180;++tick){
   // Explicitly supplied distance/target/scene boundaries exercise both
   // timed blend directions without granting a normal encounter or contact.
   if(tick==30){control.blendSwitchClock=1;control.targetDistanceSquared=10000;control.actionEffectClock=0;}
   if(tick==100){control.blendSwitchClock=1;control.targetDistanceSquared=200000;}
   if(!advanceYawnSharedTimers(control,1) || !advanceYawnMovement(control,1,rng,host) || host.failed)return fail("Yawn main movement/model fixture failed");
   if(control.damage.substate!=1 || host.actor.motion!=(pair ? 5U:4U) || host.actor.secondaryMotion!=(pair ? 13U:12U) || host.actor.secondaryWeight!=control.bodyControllerWeight || host.actor.normalPose.size()!=model.mesh.vertices.size())return fail("Yawn locomotion pair, weight, recovery or normals diverged");
  }
  if(!host.changes || !host.headClips || !host.blendRequests || !host.offsetEffects)return fail("Yawn movement did not animate body/head or request original dust");
  ++movementSequences;movementUpdates+=host.updates;movementChanges+=host.changes;movementBlends+=host.blendRequests;movementEffects+=host.offsetEffects;
 }
 _sound->stopYawnAudio();
 debug("HD Yawn main movement: PASS %u actual-model sequences/%u updates, %u changed vertices/%u body-blend requests/%u offset-effect requests; original action1 with supplied targets, contacts, transitions and effect owners; no normal encounter",movementSequences,movementUpdates,movementChanges,movementBlends,movementEffects);
 uint reactionUpdates=0,reactionChanges=0,headClips=0,reactionVoices=0,headChanges=0;
 for(uint difficulty=0;difficulty<4;++difficulty)for(uint scenario=0;scenario<6;++scenario){
  CampaignRandom rng;YawnControlState control;
  if(!initializeYawnControl(0x210,0,difficulty,Math::Vector3d(0,1.2f,0),0,rng,control))return false;
  control.damage.primary=2;control.damage.substate=scenario<4 ? scenario:scenario==4 ? 1:2;
  control.headMotionPhase=0;control.localVelocity.z()=1;control.path=Math::Vector3d(200,1.2f,100);
  if(scenario==5)control.damage.health=0;
  ReactionModelFixture host(model,*_sound);host.heading=scenario==4 ? -1.f:0;host.clear=scenario==5;
  const uint expected=scenario==0 ? 17:scenario==1 ? 14:scenario==2 ? 18:scenario==3 ? 20:scenario==4 ? 16:37;
  uint ticks=0;
  while(control.damage.primary==2 && ticks++<1000){if(!advanceYawnSharedTimers(control,1) || !advanceYawnReaction(control,1,rng,host) || host.failed)return fail("Original Yawn reaction/model fixture failed");}
  if(control.damage.primary!=1 || control.damage.phase || control.damage.parameter || host.actor.motion!=expected || host.updates!=model.motions[expected].frames || !host.changes)return fail("Yawn reaction did not complete its actual selected model clip and recover");
  reactionUpdates+=host.updates;reactionChanges+=host.changes;headClips+=host.headClips;reactionVoices+=host.voices;headChanges+=host.headChanges;
 }
 if(headClips<24 || reactionVoices<24 || !headChanges)return fail("Yawn reaction replay did not animate and sound its independent head controller");
 _sound->stopYawnAudio();
 debug("HD Yawn reactions: PASS 24 original-model reaction/recovery sequences, %u updates/%u changed vertices, %u independent head clips/%u head-layer changed vertices/%u original PCM requests; head and movement controllers connected; scene/blending/visual-effect boundaries controlled, live encounter pending",reactionUpdates,reactionChanges,headClips,headChanges,reactionVoices);
 uint attackSequences=0,attackUpdates=0,attackContacts=0,attackCaptures=0,attackEffects=0,directRequests=0,directApplications=0;
 for(uint difficulty=0;difficulty<4;++difficulty)for(uint action:{2U,3U,4U,5U,6U,7U,10U,11U}){
  CampaignRandom rng;YawnControlState control;
  if(!initializeYawnControl(0x210,0,difficulty,Math::Vector3d(0,1.2f,0),0,rng,control))return false;
  control.damage.substate=action;control.damage.flags|=0x1000;control.headMotionPhase=0;control.localVelocity.z()=1;control.path=Math::Vector3d(200,1.2f,100);control.targetDistanceSquared=10000;
  ReactionModelFixture host(model,*_sound);if(!poseEnemy(model,host.actor,_status))return false;
  uint ticks=0;
  do {
   if(!advanceYawnSharedTimers(control,1) || !advanceYawnAttack(control,1,rng,host) || host.failed)return fail("Original Yawn attack/model fixture failed");
   // Controlled queue-dispatch phase after this actor callback: request and
   // application retain their separate RNG draws and health publications.
   if(!host.directQueue.empty() && !host.dispatchDirectDamage(rng))return fail("Yawn family3 direct-damage receiver failed");
   ++ticks;
   // Capture release belongs to the separate player/owner controller. This
   // fixture ends its one clip without inventing a normal recovery for it.
   if(action==7 && host.actor.frame>=model.motions[host.actor.motion].frames-1 && host.updates>=model.motions[host.actor.motion].frames)break;
  }while(control.damage.phase && ticks<1000);
  if(ticks>=1000 || !host.changes || !host.headClips || (action==7 ? (control.damage.substate!=7 || !host.latches || !host.captureHits):control.damage.phase!=0))return fail("Yawn attack clip did not animate, contact or retain its original recovery ownership");
  if(action==7 && (host.playerHP!=0 || host.directRequests!=host.captureHits || host.directApplied!=host.captureHits))return fail("Yawn fatal capture amount0/flag2 did not kill through the queued receiver");
  ++attackSequences;attackUpdates+=host.updates;attackContacts+=host.contacts;attackCaptures+=host.captureHits;attackEffects+=host.effectRequests;directRequests+=host.directRequests;directApplications+=host.directApplied;
 }
 _sound->stopYawnAudio();
 if(attackSequences!=32 || !attackContacts || !attackCaptures || !attackEffects)return fail("Original Yawn attack signals did not reach the explicit owner boundaries");
 debug("HD Yawn attack states: PASS %u actual-model sequences/%u updates, %u authored-MSL contact requests/%u capture-damage requests/%u owned visual-effect requests; original state/clip/recovery selection with controlled contact, motion-window, capture and scene owners; no normal boss spawn",attackSequences,attackUpdates,attackContacts,attackCaptures,attackEffects);
 debug("HD Yawn family3 capture damage: PASS %u queued zero-amount/flag2 requests/%u receiver applications, distinct request/application RNG and fatal HP0; queue phase/identities owned fixtures, paired-capture/profile19 and live-player control still pending",directRequests,directApplications);
	uint poses=0,animated=0,visible=0;EnemyActor actor;actor.scale=1;actor.motion=24;
	for(uint clip=0;clip<model.motions.size();++clip)if(model.motions[clip].frames){
		actor.motion=clip;actor.frame=(model.motions[clip].frames-1)*.5f;
		if(!poseEnemy(model,actor,_status) || actor.normalPose.size()!=model.mesh.vertices.size())return false;
		for(const auto &v:actor.pose)if(!(fabsf(v.x())<100000 && fabsf(v.y())<100000 && fabsf(v.z())<100000))return fail("Yawn motion produced nonfinite geometry");++poses;
	}
	for(uint view:{0U,1U,2U,5U}){
		if(!loadBackground(view))return false;Graphics::Surface previous;uint previousVisible=0;
		for(uint sample=0;sample<2;++sample){actor.motion=24;actor.frame=sample ? (model.motions[24].frames-1)*.5f : 0;
			if(!poseEnemy(model,actor,_status)){previous.free();return false;}
			Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;
			drawPlayer(image,model.mesh,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),Math::Vector3d(),0,depth,&model.materials,&model.textures,&actor.pose,nullptr,&actor.normalPose);
			uint pixels=0;for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x){pixels+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(_background.getBasePtr(x,y));if(sample) animated+=READ_UINT32(image.getBasePtr(x,y))!=READ_UINT32(previous.getBasePtr(x,y));}
			visible+=pixels;if(!sample){previous.copyFrom(image);previousVisible=pixels;}
			if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("yawn-original-cut%u-pose%u.png",view,sample))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();previous.free();return false;}}
			image.free();if(sample)debug("HD Yawn render: cut%u original intro poses visible%u/%u",view,previousVisible,pixels);
		}previous.free();
	}
	if(!visible || !animated)return fail("Original Yawn mesh is invisible or its intro pose is static");
	// Explicit no-wall body fixture. This supplies head movement to the
	// recovered tail pass; it is not a substitute for the pending AI controller.
	YawnBodyState body;YawnDamageState damage;CampaignRandom bodyRandom;uint32 bodyFlags=8;
	actor=EnemyActor();actor.scale=1;actor.motion=0;actor.position=Math::Vector3d(0,1.2f,0);
	if(!poseYawnBody(model,actor,body,damage,bodyFlags,1,bodyRandom,_status))return false;
	if(bodyFlags&8)return fail("Yawn body entry flag was not cleared after propagation");
	const Math::Vector3d initialTip=body.previous[32];const auto initialPose=actor.pose;
	uint bodyChanges=0;
	for(uint tick=1;tick<=90;++tick){actor.position.x()=tick*.5f;actor.position.z()=tick*.2f;actor.frame=playbackFrame(model.motions[0],tick);
		if(tick==30)damage.bodyPulse[10]=true;
		if(!poseYawnBody(model,actor,body,damage,bodyFlags,1,bodyRandom,_status))return false;
		for(const auto &p:actor.pose)if(!(fabsf(p.x())<100000 && fabsf(p.y())<100000 && fabsf(p.z())<100000))return fail("Solved Yawn body produced nonfinite skinned vertices");
		for(uint i=0;i<actor.pose.size();++i)bodyChanges+=(actor.pose[i]-initialPose[i]).length()>.01f;
	}
	if(bodyChanges<100 || (body.previous[32]-initialTip).length()<.01f || damage.bodyPulse[10])return fail("Yawn tail is static or retained a consumed hit pulse");
	const EnemyActor retained=actor;const YawnBodyState retainedBody=body;const CampaignRandom retainedRandom=bodyRandom;
	if(poseYawnBody(model,actor,body,damage,bodyFlags,0,bodyRandom,_status) || actor.pose!=retained.pose || body.previous[32]!=retainedBody.previous[32] || memcmp(bodyRandom.words,retainedRandom.words,sizeof(bodyRandom.words)))return fail("Zero-step Yawn body update changed published state");
	_status.clear();
	for(uint view:{1U,2U,5U}){if(!loadBackground(view))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;
		drawPlayer(image,model.mesh,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),actor.position,actor.yaw,depth,&model.materials,&model.textures,&actor.pose,nullptr,&actor.normalPose);
		if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("yawn-solved-tail-cut%u.png",view))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return false;}}image.free();
	}
	debug("HD Yawn body: original MOD lengths retained; 91 no-wall body updates, %u changing vertices, hit pulse consumed, zero-step conservation, animated smooth normals and original materials; AI and wall-contact execution remain separate",bodyChanges);
	// A controlled wall response exercises the recovered CONTACT branch with
	// the installed model. This is not the original scene-manager traversal or
	// proof that the attic's complete collision profile is implemented.
	class WallFixture : public YawnBodyCollision {public:
		mutable uint calls=0,hits=0;
		bool sweep(const Math::Vector3d &from,const Math::Vector3d &to,float radius,Math::Vector3d &resolved,bool &contact) const override {
			if(from.y()!=to.y() || radius!=50)return false;++calls;contact=to.x()>10;
			if(contact){resolved=Math::Vector3d(10,to.y()+123,to.z());++hits;}return true;
		}
	} wall;
	body=YawnBodyState();damage=YawnDamageState();bodyFlags=8;actor=EnemyActor();actor.scale=1;actor.motion=0;actor.position=Math::Vector3d(0,1.2f,0);
	uint wallChanges=0;
	for(uint tick=0;tick<=90;++tick){actor.position.x()=tick;actor.position.z()=tick*.2f;actor.frame=playbackFrame(model.motions[0],tick);
		if(tick==30)damage.bodyPulse[10]=true;
		if(!poseYawnBody(model,actor,body,damage,bodyFlags,1,bodyRandom,_status,&wall))return false;
		for(uint v=0;v<actor.pose.size();++v)wallChanges+=(actor.pose[v]-initialPose[v]).length()>.01f;
	}
	if(!wall.hits || wall.calls<91*30 || wallChanges<100 || damage.bodyPulse[10])return fail("Installed Yawn contact fixture did not query, correct, skin or consume its pulse");
	for(uint view:{1U,2U,5U}){if(!loadBackground(view))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;
		drawPlayer(image,model.mesh,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),actor.position,actor.yaw,depth,&model.materials,&model.textures,&actor.pose,nullptr,&actor.normalPose);
		if(ConfMan.hasKey("hd_transition_capture")){Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("yawn-contact-fixture-cut%u.png",view))).createWriteStream());if(!out || !Image::writePNG(*out,image)){image.free();return false;}}image.free();
	}
	debug("HD Yawn contact: controlled wall fixture PASS: %u queries/%u hits, %u changed vertices, original segment/parent correction and skinned normals; original scene traversal, movement AI and attacks remain unfinished",wall.calls,wall.hits,wallChanges);
	class RootFixture : public YawnMotionCollision {public:
		mutable uint calls=0,hits=0;
		bool sweep(const Math::Vector3d &from,const Math::Vector3d &to,float radius,Math::Vector3d &resolved,bool &contact) const override {
			if(from.y()!=to.y() || radius!=50)return false;++calls;contact=calls%7==0;
			if(contact){resolved=to-Math::Vector3d(3,999,2);++hits;}return true;
		}
	} rootFixture;
	uint frontChanges=0,proxyFrames=0,movingProxyFrames=0,preparedQueries=0;
	for(uint binding:{18U,22U,26U}){
		actor=EnemyActor();actor.scale=1;actor.motion=0;actor.position=Math::Vector3d(0,1.2f,0);damage=YawnDamageState();damage.headBone=binding;damage.flags|=0x1000;
		body=YawnBodyState();bodyFlags=8;YawnFrontState front;YawnMovementInput movement;movement.player=Math::Vector3d(-300,1.2f,600);movement.path=movement.player;movement.velocity=Math::Vector3d(0,3,2);
		const CollisionBox modelBounds{model.mesh.minimum,model.mesh.maximum};
		SbcCollision proxyResource;proxyResource.mesh.minimum=modelBounds.minimum;proxyResource.mesh.maximum=modelBounds.maximum;
		CollisionStaticRegistry proxyRegistry;CollisionStaticProxy descriptor;descriptor.resource=&proxyResource;descriptor.identity=descriptor.objectIdentity=1;descriptor.enabled=descriptor.objectEnabled=true;descriptor.groupMask=1;uint proxyHandle;
		if(!addCollisionProxy(proxyRegistry,descriptor,0,proxyHandle))return false;
		for(uint tick=0;tick<60;++tick){actor.frame=playbackFrame(model.motions[0],tick);const auto before=actor.pose;
			if(!poseYawnMovement(model,actor,body,damage,front,bodyFlags,1,movement,bodyRandom,_status,nullptr,&rootFixture))return false;
			// Installed-model motion supplies root transforms for this fixture's
			// public proxy set/clear path. Actual actor SBC/profile binding remains.
			CollisionTransform transform;transform.value[0]=transform.value[10]=cosf(actor.yaw);transform.value[2]=-sinf(actor.yaw);transform.value[8]=sinf(actor.yaw);
			for(uint axis=0;axis<3;++axis)transform.value[12+axis]=actor.position.getData()[axis];
			const auto priorFrame=proxyRegistry.proxies[proxyHandle].frame;CollisionBox bounds;
			if(!queueCollisionProxyFrame(proxyRegistry,proxyHandle,transform,0,0) || !flushCollisionProxyFrames(proxyRegistry))return fail("Installed Yawn queued root proxy update refused");
			const auto &proxy=proxyRegistry.proxies[proxyHandle];const auto &proxyFrame=proxy.frame;
			if(!collisionFrameBounds(modelBounds,proxyFrame,bounds) || proxy.family!=(proxyFrame.stationary==1 ? 0:1))return fail("Installed Yawn root registry family differs");
			++proxyFrames;movingProxyFrames+=!proxyFrame.stationary;
			if(tick && !proxyFrame.stationary)for(uint i=0;i<16;++i)if(proxyFrame.matrix[2].value[i]!=priorFrame.matrix[0].value[i])return fail("Moving Yawn root lost previous transform");
			const auto &proxyTree=proxy.family==0 ? proxyRegistry.stationary[0]:proxyRegistry.moving[0];
			Common::Array<uint> candidates;if(!queryCollisionRegistryTree(proxyTree,bounds,1,candidates) || candidates.size()!=1 || candidates[0] || proxyTree.leafCount!=1)return fail("Moving frame bounds lost their registry leaf");
			if(proxyRegistry.buckets[0].leafCount || proxyRegistry.stationary[0].leafCount+proxyRegistry.moving[0].leafCount!=1)return fail("Yawn root remained in multiple registry families");
			CollisionRegistryFilter filter;filter.options=3;filter.groupMask=filter.bucketMask=1;
			if(!selectCollisionDynamicProxies(proxyRegistry,filter,bounds,candidates) || candidates.size()!=1 || candidates[0]!=proxyHandle)return fail("Yawn root query dispatcher lost its proxy");
			filter.options=proxyFrame.stationary ? 1:2;
			if(!selectCollisionDynamicProxies(proxyRegistry,filter,bounds,candidates) || !candidates.empty())return fail("Yawn root query ignored its stationary option gate");
			// Explicit profile fixtures exercise query preparation, not the
			// still-unrecovered actor profile or triangle/contact response.
			for(uint slot=0;slot<3;++slot)for(uint kind=0;kind<3;++kind) {
				CollisionQueryFrame scope;if(!bindCollisionQueryFrame(proxyFrame,slot,2,scope))return false;
				CollisionSphereQuery query;query.position=actor.position;query.offset=Math::Vector3d(5,10,-5);query.movement=Math::Vector3d(4,0,2);query.radius=50;query.frameKind=kind;
				query.endpoints[0]=actor.position-Math::Vector3d(80,0,0);query.endpoints[1]=actor.position+Math::Vector3d(80,0,0);
				query.extraCenter=actor.position+Math::Vector3d(10,20,30);query.extraRadius=30;query.extraMovement=Math::Vector3d(-2,0,3);
				CollisionPreparedSphere prepared;Math::Vector3d normal;
				if(!prepareCollisionSphereQuery(query,&scope,prepared) || prepared.radius!=50 || !collisionQueryWorldNormal(scope,Math::Vector3d(1,0,0),normal) || fabsf(normal.length()-1)>.00001f)return fail("Yawn root frame query preparation refused or changed its radius/normal");
				++preparedQueries;
			}
			if(actor.normalPose.size()!=model.mesh.vertices.size() || actor.position.y()!=1.2f)return fail("Yawn front movement lost normals or incorrectly applied vertical velocity");
			for(uint v=0;v<actor.pose.size();++v){if(!(fabsf(actor.pose[v].x())<100000 && fabsf(actor.pose[v].y())<100000 && fabsf(actor.pose[v].z())<100000))return false;if(before.size()==actor.pose.size())frontChanges+=(actor.pose[v]-before[v]).length()>.001f;}
		}
		if(actor.position.length()<10 || front.turn==0 || !(front.motionFlags&0x40))return fail("Yawn source front filter or root movement remained static");
		if(!updateCollisionProxyFrame(proxyRegistry,proxyHandle,nullptr,0) || proxyRegistry.proxies[proxyHandle].family!=-1 || proxyRegistry.buckets[0].leafCount!=1 || proxyRegistry.stationary[0].leafCount || proxyRegistry.moving[0].leafCount)return fail("Cleared Yawn proxy did not return to the static registry");
		const auto saved=actor;const auto points=body;const auto rng=bodyRandom;const auto savedFront=front;movement.playerPresent=false;
		if(!poseYawnMovement(model,actor,body,damage,front,bodyFlags,1,movement,bodyRandom,_status,nullptr,&rootFixture) || actor.pose!=saved.pose || actor.position!=saved.position || front.turn!=savedFront.turn || points.previous[32]!=body.previous[32] || memcmp(rng.words,bodyRandom.words,sizeof(rng.words)))return fail("Absent player changed Yawn movement state");
		movement.playerPresent=true;if(poseYawnMovement(model,actor,body,damage,front,bodyFlags,0,movement,bodyRandom,_status,nullptr,&rootFixture) || actor.pose!=saved.pose || actor.position!=saved.position)return fail("Zero-step Yawn movement changed state");_status.clear();
		if(ConfMan.hasKey("hd_transition_capture")){if(!loadBackground(2))return false;Graphics::Surface image;image.copyFrom(_background);auto depth=_roomDepth;
			drawPlayer(image,model.mesh,RoomProjection(_cameras[2], kSceneWidth, kSceneHeight),actor.position,actor.yaw,depth,&model.materials,&model.textures,&actor.pose,nullptr,&actor.normalPose);
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("yawn-front-fixture-head%u.png",binding))).createWriteStream());bool ok=out && Image::writePNG(*out,image);image.free();if(!ok)return false;
			// The attic can hide most of this large actor. Keep a separate,
			// explicitly artificial camera to inspect its complete solved rig.
			Math::Vector3d low=actor.pose[0],high=low;for(const auto &point:actor.pose)for(uint axis=0;axis<3;++axis){low.getData()[axis]=MIN(low.getData()[axis],point.getData()[axis]);high.getData()[axis]=MAX(high.getData()[axis],point.getData()[axis]);}
			const auto center=(low+high)*.5f;const float span=MAX(100.f,(high-low).length());RoomCamera camera={};
			for(uint axis=0;axis<3;++axis)camera.target[axis]=center.getData()[axis];camera.position[0]=center.x()+span*.9f;camera.position[1]=center.y()+span*.7f;camera.position[2]=center.z()+span*.9f;camera.fovY=45;
			image.create(kSceneWidth, kSceneHeight,Graphics::PixelFormat::createFormatRGBA32());image.fillRect(Common::Rect(kSceneWidth, kSceneHeight),image.format.RGBToColor(48,48,48));depth.resize(kScenePixels);for(auto &z:depth)z=1;
			drawPlayer(image,model.mesh,RoomProjection(camera, kSceneWidth, kSceneHeight),Math::Vector3d(),0,depth,&model.materials,&model.textures,&actor.pose,nullptr,&actor.normalPose);
			out.reset(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(Common::String::format("yawn-front-rig-head%u.png",binding))).createWriteStream());ok=out && Image::writePNG(*out,image);image.free();if(!ok)return false;
		}
	}
	if(rootFixture.calls!=180 || !rootFixture.hits || frontChanges<100 || proxyFrames!=180 || movingProxyFrames<100)return fail("Yawn movement fixture missed root queries or animated front joints");
	debug("HD collision frames: PASS %u installed-model root transforms/%u moving frames; original queued frame copy/flush and direct clear, three registry families, retained history/source bounds and transactional migration; actual actor SBC/profile/notifications remain pending",proxyFrames,movingProxyFrames);
	if(preparedQueries!=1620)return fail("Yawn root query fixture skipped a frame slot or extra profile");
	debug("HD collision query frames: PASS %u sphere preparations across current/midpoint/previous and three explicit profiles; dynamic dispatcher/options and world normals; model-bounds fixture, not actual actor SBC/contact response",preparedQueries);
	debug("HD Yawn front movement: PASS: 180 original-model updates across bindings18/22/26, %u changing vertices, %u root queries/%u controlled hits, source joint counterturn/head compensation/velocity, body propagation/normals and absent-player/zero-step conservation; targets/velocities/query responses are fixtures, not original AI or attic scene traversal",frontChanges,rootFixture.calls,rootFixture.hits);
	_progress=original;if(!loadRoom(stage,room,&feet,cut,yaw,&original))return false;_campaignRandom=random;
	debug("HD Yawn foundation: PASS: original Shield lock/page9 and actual attic door; original pattern15/family26/em30,49 bones/9960 triangles,%u posed clips,%u visible/%u changed pixels; full scene path/sight/contact rays and ordinary registered body/root sphere response composed separately above. Controlled foundation proof; normal Chris first-attic encounter has a separate native replay; Jill, second encounter and original EFL child execution remain unfinished",poses,visible,animated);return true;
}
} }
