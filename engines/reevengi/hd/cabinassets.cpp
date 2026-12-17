/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "cabinassets.h"
#include "common/file.h"
#include "common/fs.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
namespace {
bool resource(Common::SeekableReadStream &file,const ArcIndex &archive,const Common::String &name,uint32 type,Common::Array<byte> &out,Common::String &error){
 uint found=archive.entries().size();
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==name && archive.entries()[i].type==type){
  if(found!=archive.entries().size()){error="Duplicate Cabin resource: "+name;return false;}found=i;
 }
 if(found==archive.entries().size()){error="Original Cabin resource is absent: "+name;return false;}
 if(!archive.readEntry(file,found,out,error)){error=name+": "+error;return false;}return true;
}
bool motions(Common::SeekableReadStream &file,const ArcIndex &archive,const Common::String &name,uint slots,CabinMotionBank &out,Common::String &error){
 CabinMotionBank next;Common::Array<byte> bytes;next.resource=name;
 if(!resource(file,archive,name,0x76820d81,bytes,error) || !decodeMotions(bytes,next.clips,error) || !decodeMotionChannelResources(bytes,next.channels,error)){
  error=name+": "+error;return false;
 }
 if(next.clips.size()!=slots || next.channels.size()!=slots){error="Original Cabin LMT slot count differs: "+name;return false;}
 for(uint i=0;i<slots;++i)if(next.channels[i].bound!=(next.clips[i].frames!=0) || (next.channels[i].bound && (next.channels[i].frames!=next.clips[i].frames || next.channels[i].loopFrame!=next.clips[i].loopFrame))){error="Original Cabin MOT/LMT binding differs: "+name;return false;}
 next.sourceLmt=bytes;out=next;return true;
}
bool externalModel(const Common::Path &game,const char *arc,const char *name,SceneActorModel &out,Common::String &error){
 Common::File file;ArcIndex archive;
 if(!file.open(Common::FSNode(game.join(arc)))){error="Original Cabin model archive is missing: "+Common::String(arc);return false;}
 return archive.load(file,error) && loadSceneActorModel(file,archive,name,out,error);
}
bool parentCollisionBindings(const ChainDefinition &chain,const Common::Array<PlayerBone> &bones,Common::Array<uint> &a,Common::Array<uint> &b,Common::String &error){
 int map[256];for(uint i=0;i<256;++i)map[i]=-1;
 for(uint i=0;i<bones.size();++i){const uint id=bones[i].animationId;if(id>=255 || map[id]>=0){error="Ambiguous Lisa parent animation-ID mapping";return false;}map[id]=i;}
 for(const auto &c:chain.collisions){
  if(c.boneA>=255 || map[c.boneA]<0 || c.type>1 || (c.type==1 && (c.boneB>=255 || map[c.boneB]<0))){error="Lisa CCL body is absent from the parent skeleton";return false;}
  a.push_back(map[c.boneA]);b.push_back(c.type==1 ? uint(map[c.boneB]):uint(map[c.boneA]));
 }
 return true;
}
bool posed(const SceneActorModel &model,const MotionClip *clip,float frame,Common::Array<Math::Vector3d> &out,Common::String &error){
 Common::Array<Math::Vector3d> normals;
 if(!posePlayerWithNormals(model.mesh,model.bones,clip,frame,out,normals,error)){error=model.resource+": "+error;return false;}
 if(out.size()!=model.mesh.vertices.size() || normals.size()!=out.size() || out.empty()){error="Cabin posed vertex/normal ownership differs: "+model.resource;return false;}
 for(const auto &p:out)for(uint k=0;k<3;++k)if(!(p.getData()[k]>=-100000000 && p.getData()[k]<=100000000)){error="Nonfinite Cabin pose: "+model.resource;return false;}
 return true;
}
bool poseChanges(const SceneActorModel &model,const MotionClip &clip,Common::String &error){
 if(!clip.frames){error="Selected original Cabin clip is unbound: "+model.resource;return false;}
 Common::Array<Math::Vector3d> a,b;if(!posed(model,&clip,0,a,error) || !posed(model,&clip,float(clip.frames-1),b,error))return false;
 uint changed=0;for(uint i=0;i<a.size();++i)if((a[i]-b[i]).length()>.001f)++changed;
 if(!changed){error="Selected original Cabin clip did not change the posed mesh: "+model.resource;return false;}return true;
}
}
bool loadCabinAssets(Common::SeekableReadStream &roomFile,const ArcIndex &roomArchive,const Common::Path &game,CabinAssets &out,Common::String &error){
 CabinAssets next;
 if(!loadSceneActorModel(roomFile,roomArchive,"model\\ido\\ido012\\ido012",next.ido012,error) ||
  !motions(roomFile,roomArchive,"motion\\ido\\ido012",2,next.idoMotions,error) ||
  !externalModel(game,"nativePC/arc/model/item/i060p.arc","model\\item\\i060\\i060p",next.crank,error) ||
  !externalModel(game,"nativePC/arc/model/item/f20.arc","model\\item\\f20\\f20",next.familyPicture,error) ||
  !externalModel(game,"nativePC/arc/model/item/m04.arc","model\\item\\m04\\m04",next.courtyardMap,error))return false;
 Common::File file;ArcIndex archive;Common::Array<byte> bytes;
 if(!file.open(Common::FSNode(game.join("nativePC/arc/em/em0a.arc")))){error="Original Lisa ARC is absent";return false;}
 if(!archive.load(file,error) ||
  !loadSceneActorModel(file,archive,"model\\em\\em0a\\em0a",next.lisa,error) ||
  !loadSceneActorModel(file,archive,"model\\em\\em0a\\em0aa",next.childModel,error) ||
  !loadSceneActorModel(file,archive,"model\\em\\em0a\\em0af",next.chainModel,error) ||
  !motions(file,archive,"motion\\em\\em0a\\em0a_000",54,next.lisaMotions,error) ||
  !resource(file,archive,"motseq\\em\\em0a\\em0a_000",0x54dc440a,bytes,error) || !decodeEnemySignals(bytes,next.lisaSignals,error))return false;
 if(next.lisaSignals.size()!=256){error="Original Lisa common MSL slot count differs";return false;}
 next.sourceLisaMsl=bytes;
 if(!resource(file,archive,"effect\\prov\\em\\em0a",0x12191ba1,next.sourceLisaEffect,error))return false;
 // The actual common MSL retains slot15 seq_free=1 at frames34..59,
 // beyond that LMT clip's34 frames. Preserve these26 authored records;
 // the real assigned motion interval determines their reachability.
 // Neither reject the bank nor trim/re-time the source command table.
 for(uint m=0;m<next.lisaSignals.size();++m)if(m>=next.lisaMotions.clips.size() && !next.lisaSignals[m].empty()){
  error="Original Lisa signal has no MAIN motion slot";return false;
 }
 // CCF720 five48-byte records: joint+00, Euler+10, local position+20.
 static const uint joints[]={2,3,3,4,24};
 static const float eulers[][3]={{-3.839724540710449f,-.6108652353286743f,1.4835299253463745f},{-.471238911151886f,1.2217304706573486f,1.7976891994476318f},{2.0245819091796875f,.645771861076355f,4.398229598999023f},{-.767944872379303f,.4363323152065277f,.13962633907794952f},{1.2217304706573486f,-.6283185482025146f,-2.670353889465332f}};
 static const float offsets[][3]={{-1,34,9},{0,6,-12},{6,5,-5},{-2,-2,-1},{-2,-7,-3}};
 for(uint i=0;i<5;++i){
  auto &child=next.children[i];child.parentJoint=joints[i];child.localEuler=Math::Vector3d(eulers[i][0],eulers[i][1],eulers[i][2]);child.localOffset=Math::Vector3d(offsets[i][0],offsets[i][1],offsets[i][2]);
  if(!motions(file,archive,Common::String::format("motion\\em\\em0a\\em0a%c_000",'a'+i),8,child.motions,error))return false;
 }
 if(!resource(file,archive,"model\\em\\em0a\\em0af_chain",0x535d969f,next.sourceChainCtc,error) || !decodeChain(next.sourceChainCtc,next.chain,error) ||
  !resource(file,archive,"model\\em\\em0a\\em0a_col",0x0026e7ff,next.sourceChainCcl,error) || !decodeChainCollisions(next.sourceChainCcl,next.chain.collisions,error))return false;
 ChainDefinition nodesOnly=next.chain;nodesOnly.collisions.clear();
 if(!bindChainSkeleton(nodesOnly,next.chainModel.bones,next.chainNodes,error) ||
  !parentCollisionBindings(next.chain,next.lisa.bones,next.parentCollisionA,next.parentCollisionB,error))return false;
 next.loaded=true;out=next;error.clear();return true;
}
bool verifyCabinAssets(const Common::Path &game,Common::String &error){
 auto fail=[&](const Common::String &s){error="Cabin original-install assets: "+s;return false;};
 Common::File file;ArcIndex archive;CabinAssets assets;
 if(!file.open(Common::FSNode(game.join("nativePC/arc/room/st03/r314.arc"))))return fail("r314 ARC missing");
 if(!archive.load(file,error) || !loadCabinAssets(file,archive,game,assets,error))return false;
 if(!assets.loaded || assets.ido012.bones.size()!=4 || assets.lisa.bones.size()!=27 || assets.childModel.bones.size()!=16 || assets.chainModel.bones.size()!=9 || assets.chain.groups.size()!=1 || assets.chain.nodes.size()!=8 || assets.chain.collisions.size()!=5 || assets.chainNodes.nodes.size()!=8 || assets.parentCollisionA.size()!=5 || assets.parentCollisionB.size()!=5)return fail("actual model/skeleton or separately owned chain binding counts differ");
 if(assets.idoMotions.clips[0].frames!=62 || assets.idoMotions.clips[1].frames!=65 || assets.idoMotions.clips[0].loopFrame!=-1 || assets.idoMotions.clips[1].loopFrame!=-1)return fail("ido012 original two nonloop clips differ");
 uint soundNotices=0;for(const auto &slot:assets.lisaSignals)for(const auto &s:slot)soundNotices+=s.sound!=0;
 if(soundNotices!=22)return fail("Lisa common MSL22 authored sound notices differ");
 uint retainedTail=0;for(uint m=0;m<assets.lisaMotions.clips.size();++m)for(const auto &s:assets.lisaSignals[m])if(s.frame>=assets.lisaMotions.clips[m].frames){
  if(m!=15 || assets.lisaMotions.clips[m].frames!=34 || s.frame<34 || s.frame>59 || s.flags!=1 || s.sound)return fail("Lisa retained source MSL tail differs");++retainedTail;
 }
 if(retainedTail!=26)return fail("Lisa MSL tail records were discarded");
 for(const auto *model:{&assets.crank,&assets.familyPicture,&assets.courtyardMap,&assets.chainModel}){
  Common::Array<Math::Vector3d> bind;if(!posed(*model,nullptr,0,bind,error))return false;
 }
 if(!poseChanges(assets.ido012,assets.idoMotions.clips[0],error))return false;
 // Main motion0 and each independently bound child motion0 exist in the
 // retail resources. Decode/pose BOTH endpoints, without claiming that
 // these snapshots implement the procedural child/presentation controllers.
 Common::Array<Math::Vector3d> pose;
 if(!posed(assets.lisa,&assets.lisaMotions.clips[0],0,pose,error) || !posed(assets.lisa,&assets.lisaMotions.clips[0],float(assets.lisaMotions.clips[0].frames-1),pose,error))return false;
 for(uint i=0;i<5;++i)if(!posed(assets.childModel,&assets.children[i].motions.clips[0],0,pose,error) || !posed(assets.childModel,&assets.children[i].motions.clips[0],float(assets.children[i].motions.clips[0].frames-1),pose,error))return false;
 // No mutation to the retail data: an empty supplied index is an in-memory
 // missing-room-resource fixture. Prior published assets must survive.
 ArcIndex empty;Common::String expected;const uint oldVertices=assets.lisa.mesh.vertices.size();const auto oldResource=assets.ido012.resource;
 if(loadCabinAssets(file,empty,game,assets,expected) || expected.empty() || !assets.loaded || assets.lisa.mesh.vertices.size()!=oldVertices || assets.ido012.resource!=oldResource || assets.children[4].motions.clips.size()!=8 || assets.chainNodes.nodes.size()!=8)return fail("failed transactional load replaced published resource owners");
 debug("HD Cabin assets: PASS exact room ido012(two LMT clips), Crank60/file229/map304 typed models; Lisa MAIN54-slot LMT/MSL22 cues and five separately owned8-slot child banks; chain8 nodes bound to em0af,5 collision bodies bound to parent; bind/animated endpoint poses and missing-resource failure conservation. Child motion/parent-joint presentation controllers and chain simulation remain separate");error.clear();return true;
}
} }
