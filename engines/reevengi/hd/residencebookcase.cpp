/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "residencebookcase.h"
#include "sourcebounds.h"
#include <cmath>
namespace Reevengi { namespace HD {
namespace {
bool fail(Common::String&e,const char*m){e=m;return false;}
bool finite(const Math::Vector3d&p){return std::isfinite(p.x())&&std::isfinite(p.y())&&std::isfinite(p.z());}
}
ResidenceBookcase::~ResidenceBookcase(){Common::String error;retire(error);}
bool ResidenceBookcase::construct(uint32 type,uint32 group,const Math::Vector3d&p,Common::String&e){
 if(_constructed||group>=64||!finite(p))return fail(e,"Bookcase construction requires a fresh actor and finite source position/group");
 if(!originalResidenceBookcaseBox(type,_box))return fail(e,"Bookcase factory type has no original66FD90/66FF50 body");
 cabinNativeConstructIdentity5F66C0(_serial,_life);
 cabinNativeIdentityBits(_life,0xfffffcdfU,0xc0); //6982D0 uDoor.
 cabinNativeIdentityBits(_life,0xfffffcbfU,0xa0); //68CA50 movable category5.
 //Common7C4570/535520 constructor, then factory execution group publication.
 _life.flags0C=((0xf4ff9U&0xfc01ffffU)|0x10000U);_life.flags0C=(_life.flags0C&~0x3f8U)|(group<<3);
 _life.query=0x2a3|0x20c;_life.present=true;
 _controller.position=p;_controller.positionW=0;_controller.units=1;_controller.controller=0;
 _controller.category=_life.handle.low;_controller.identity=_life.handle.high;
 _asset.resource=type==0x37?"model\\ido\\ido056\\ido056":type==0x39?"model\\ido\\ido058\\ido058":type==0x3a?"model\\ido\\ido059\\ido059":type==0x3b?"model\\ido\\ido060\\ido060":"model\\ido\\ido068\\ido068";
 _constructed=true;return setEuler(Math::Vector3d(),e);
}
bool ResidenceBookcase::create(Common::SeekableReadStream&file,const ArcIndex&arc,Common::String&e){
 if(!_constructed||_loaded||_registered)return fail(e,"Bookcase creation requires its actual uncreated constructor");
 _life.flags0C=(_life.flags0C&0xfffffffaU)|2; //681320 before virtual14.
 //68E3D0 ->698470/5F6910, before the concrete model5356F0 initializer.
 bool registered=false;
 if(!_registry.register4EC3A0(_life,this,_life.handle.low,int16(_life.handle.high&65535),registered,e)||!registered)return false;
 _registered=true;_life.flags0C|=0xc00;_life.registrationFE1=_life.registrationFE2=0;
 _controller.category=_life.handle.low;_controller.identity=_life.handle.high;
 const Common::String resource=_asset.resource;Common::Array<byte> bytes;bool found=false;
 for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==resource&&arc.entries()[i].type==0x58a15856){
  if(found)return fail(e,"Duplicate original bookcase MOD");found=true;if(!arc.readEntry(file,i,bytes,e))return false;
 }
 if(!found||!decodeSourceModelBounds210(bytes,_bounds,e)||!loadSceneActorModel(file,arc,resource,_asset,e))return false;
 Common::Array<Math::Vector3d> unused;
 if(!posePlayer(_asset.mesh,_asset.bones,nullptr,0,unused,e,false,&_modelJoints))return false;
 _loaded=true;_home=_previous10B0=_snapshot1480=_controller.position;
 return publishWorld(e)&&refreshCenters4741B0(e);
}
bool ResidenceBookcase::retire(Common::String&e){
 if(_registered){if(!_registry.unregister4EC260(_life,e))return false;_registered=false;_life.handle.high|=0xffff0000U;}
 cabinNativeMarkRemovedFlags5356A0(_life);_life.present=false;_loaded=false;
 _bodyFrameOpen=_bodyFrameEntered=_controllerPrepared=_frameModelPublished=_bodyPredicateRead=false;e.clear();return true;
}
bool ResidenceBookcase::setEuler(const Math::Vector3d&angles,Common::String&e){
 if(!_constructed)return fail(e,"Bookcase Euler setter has no actual constructed actor");
 Math::Vector4d q;if(!sourceEuler78D510(kSourceActorConstructorOrder38,angles,kSourceModernPacked,q,e))return false;
 for(uint i=0;i<4;++i)_world.quaternion[i]=q.getData()[i];
 //78D2B0 reads the actually assigned quaternion, including source rounding.
 if(!sourceEuler78D2B0(kSourceActorConstructorOrder38,q,_euler,e))return false;return true;
}
bool ResidenceBookcase::loadMotions(Common::SeekableReadStream&file,const ArcIndex&arc,const Common::String&path,Common::String&e){
 Common::Array<byte> bytes;bool found=false;
 for(uint i=0;i<arc.entries().size();++i)if(arc.entries()[i].path==path&&arc.entries()[i].type==0x76820d81){
  if(found)return fail(e,"Duplicate original bookcase LMT");found=true;if(!arc.readEntry(file,i,bytes,e))return false;
 }
 if(!found||!decodeMotions(bytes,_motions,e))return false;
 return true;
}
bool ResidenceBookcase::poseMotion(uint clip,float frame,Common::String&e){
 if(!ready()||clip>=_motions.size()||!_motions[clip].frames)return fail(e,"Bookcase motion pose lacks loaded clip");
 const float clamped=frame<0?float(_motions[clip].frames-1):CLIP(frame,0.f,float(_motions[clip].frames-1));
 Common::Array<Math::Vector3d> unused;
 if(!posePlayer(_asset.mesh,_asset.bones,&_motions[clip],clamped,unused,e,false,&_modelJoints))return false;
 return publishWorld(e);
}
bool ResidenceBookcase::publishGeometry(Common::String&e){
 Common::Array<Math::Matrix4> skin;
 for(uint b=0;b<_worldJoints.size();++b)skin.push_back(_worldJoints[b]*_asset.bones[b].inverseBind);
 Common::Array<Math::Vector3d> vertices,normals;
 for(uint v=0;v<_asset.mesh.vertices.size();++v){Math::Vector3d p;const auto&weights=_asset.mesh.skin[v];
  for(uint w=0;w<ARRAYSIZE(weights.weight);++w){if(!weights.weight[w])continue;if(weights.bone[w]>=skin.size())return fail(e,"Bookcase skin references an absent physical joint");auto point=_asset.mesh.vertices[v];skin[weights.bone[w]].transform(&point,true);p+=point*weights.weight[w];}
  if(!finite(p))return fail(e,"Bookcase current physical world skin is nonfinite");vertices.push_back(p);
 }
 if(!poseNormals(_asset.mesh,_asset.bones,_worldJoints,normals))return fail(e,"Bookcase current physical normal publication refused");
 _worldVertices=vertices;_worldNormals=normals;e.clear();return true;
}
bool ResidenceBookcase::publishWorld(Common::String&e){
 if(!ready()||_modelJoints.size()!=_asset.bones.size())return fail(e,"Bookcase world publication lacks its actual model/lifetime");
 for(uint i=0;i<3;++i)_world.position[i]=_controller.position.getData()[i];
 if(!sourceLocalMatrix78DFE0(_world,e)||!sourceModelWorld7F41D0(_world,nullptr,0,&_bounds,e))return false;
 Math::Matrix4 root;for(uint r=0;r<4;++r)for(uint c=0;c<4;++c)root(r,c)=_world.world.words[c*4+r];
 _worldJoints.clear();for(const auto&joint:_modelJoints)_worldJoints.push_back(root*joint);
 return publishGeometry(e);
}
bool ResidenceBookcase::move681070(const Math::Vector3d&delta,bool cacheOnly,Common::String&e){
 if(!ready())return fail(e,"Bookcase movement has no actual created model/lifetime");
 LisaBodyMoveState move;move.position=_controller.position;move.home10C0=_home;move.flags1440=_flags1440;
 for(const auto&joint:_worldJoints){const auto p=joint.getPosition();move.currentBonePoints.push_back(Math::Vector4d(p.x(),p.y(),p.z(),1));}
 if(!moveLisaBodyCachedWorld(move,delta,cacheOnly))return fail(e,"Bookcase681070 current physical-cache movement refused");
 _controller.position=move.position;_home=move.home10C0;_flags1440=move.flags1440;
 for(uint b=0;b<_worldJoints.size();++b){const auto&p=move.currentBonePoints[b];_worldJoints[b].setPosition(Math::Vector3d(p.x(),p.y(),p.z()));}
 return publishGeometry(e);
}
MovableBoxActorGeometry ResidenceBookcase::geometry()const{MovableBoxActorGeometry g;g.position=_controller.position;g.angles=_euler;g.box=_box;g.trig=kSourceModernPacked;return g;}
MovableBoxSceneState ResidenceBookcase::sceneBody()const{
 MovableBoxSceneState s;s.bound=ready();s.actorPresent=_life.present;s.queryFlags=_life.query;s.shapeFlags=3;s.position=_controller.position;s.box=_box;
 s.profile=sourceLisaInitializedBodyProfile();s.profile.filter.triangleMask=0x800;return s; //6982D0/66FD90, not Lisa's200.
}
LisaPairActor ResidenceBookcase::pairBody(const Math::Vector3d&previous)const{
 LisaPairActor a;a.body.bound=ready();a.body.actorPresent=_life.present;a.body.actor=_life.handle.low;a.body.queryFlags=_life.query;a.body.position=_controller.position;a.body.angles=_euler;a.body.trig=kSourceModernPacked;
 a.body.root.offset=_box.center;a.body.root.radius=_box.halfX;a.body.root.lower=_box.halfZ;a.body.root.height=_box.halfY;a.body.root.bone=0;a.body.root.flags=3;a.body.root.storedCenter=_center1140;
 a.identityBound=ready();a.identityLow=_life.handle.low;a.identityHigh=_life.handle.high;a.packedCategory=_life.flags0C;a.addressOrder=uint64(reinterpret_cast<uintptr_t>(this));a.previousRootBound=true;a.previousRoot=previous;return a;
}
RouteActorBox ResidenceBookcase::routeBody()const{
 RouteActorBox a;a.position=_controller.position;a.offset=_box.center;a.yaw=_euler.y();a.extentX=_box.halfX;a.extentZ=_box.halfZ;a.extentY=_box.halfY;a.shapeFlags=3;a.trig=kSourceModernPacked;return a;
}
PlayerPushAnchorTarget ResidenceBookcase::anchorBody(){PlayerPushAnchorTarget t;t.actor=this;t.position=_controller.position;t.box=_box;return t;}
} }
