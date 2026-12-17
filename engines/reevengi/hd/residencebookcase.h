/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_RESIDENCEBOOKCASE_H
#define REEVENGI_HD_RESIDENCEBOOKCASE_H
#include "cabinnativelife.h"
#include "movableboxscene.h"
#include "movableboxactors.h"
#include "lisabodypair.h"
#include "routeactorbox.h"
#include "playerpushanchor.h"
#include "scene.h"
#include "sourceworld.h"
#include "lisabodyframe.h"
namespace Reevengi { namespace HD {
struct RoomCollisionScene;
// Stable actual source actor/model/body owner. The room kernel supplies its
//factory type, execution group and position; this class grants no puzzle flags,
//door access, pickups or scenario completion. No render-derived collision box.
class ResidenceBookcase:private LisaRootFrameHost {
 CabinNativeLifeRegistry &_registry;CabinNativeSerial &_serial;
 CabinNativeLife _life;MovablePushActor _controller;MovablePushBox _box;
 SceneActorModel _asset;SourceModelBounds _bounds;SourceActorWorldState _world;
 Common::Array<MotionClip> _motions;
 Common::Array<Math::Matrix4> _modelJoints,_worldJoints;
 Common::Array<Math::Vector3d> _worldVertices,_worldNormals;
 Math::Vector3d _euler,_home;uint32 _flags1440=0;
 Math::Vector3d _previous10B0,_displacement10D0,_center1140,_snapshot1480;
 bool _constructed=false,_loaded=false,_registered=false;
 bool _bodyFrameOpen=false,_bodyFrameEntered=false,_controllerPrepared=false,_frameModelPublished=false,_bodyPredicateRead=false;
 bool publishGeometry(Common::String&);
 bool cacheOnlyMove681070(const Math::Vector3d&,Common::String&)override;
 bool refreshCenters4741B0(Common::String&)override;
 void rootCenter1140(const Math::Vector3d&p)override{_center1140=p;}
public:
 ResidenceBookcase(CabinNativeLifeRegistry&r,CabinNativeSerial&s):_registry(r),_serial(s){}
 ResidenceBookcase(const ResidenceBookcase&)=delete;
 ResidenceBookcase&operator=(const ResidenceBookcase&)=delete;
 ~ResidenceBookcase();
 bool construct(uint32 type,uint32 executionGroup,const Math::Vector3d&,Common::String&);
 bool create(Common::SeekableReadStream&,const ArcIndex&,Common::String&);
 bool retire(Common::String&);
 bool setEuler(const Math::Vector3d&,Common::String&);
 bool loadMotions(Common::SeekableReadStream&,const ArcIndex&,const Common::String&,Common::String&);
 bool poseMotion(uint clip,float frame,Common::String&);
 const Common::Array<MotionClip> &motions()const{return _motions;}
 //681BE0's unanimated actual model publication. No local motion is assigned
 //by66FE90/670050; the original null-channel model uses its real bind pose.
 bool publishWorld(Common::String&);
 //681070/7C9120: current physical bone translations, actor40/home10C0 and
 //1440bit40. Previous physical publications/actorB0 are not rewritten here.
 bool move681070(const Math::Vector3d&,bool cacheOnly,Common::String&);
 //68DE90 calls ALL681410 before saving1480. Begin only prepares root fields;
 //the controller reads the PREVIOUS68DE90 snapshot, then its actual host runs
 //68D500/68D6E0. Publish84 precedes98 body pairs and the moved predicate;
 //the caller must run those pairs and, when requested, actual471C20 scene
 //physics BEFORE finish saves NEW1480. No boundary advances a model clock.
 bool beginBodyFrame(Common::String&);
 bool publishBodyFrameModel(Common::String&);
 bool bodyFrameSceneRequired(bool&,Common::String&);
 bool finishBodyFrame(Common::String&);
 bool defer6811C0(const Math::Vector3d&,Common::String&);
 bool prepareController(MovableControllerPreparation&,Common::String&);
 bool resolveScene(RoomCollisionScene&,uint32 &returned,Common::String&);
 bool resolveBookPair(ResidenceBookcase&,uint32 &returned,Common::String&);
 MovableBoxActorGeometry geometry()const;
 MovableBoxSceneState sceneBody()const;
 LisaPairActor pairBody(const Math::Vector3d&actualPreviousRoot)const;
 RouteActorBox routeBody()const;
 PlayerPushAnchorTarget anchorBody();
 const CabinNativeLife &life()const{return _life;}
 CabinNativeLife &life(){return _life;}
 MovablePushActor &controller(){return _controller;}
 const MovablePushActor &controller()const{return _controller;}
 const MovablePushBox &box()const{return _box;}
 const Math::Vector3d &euler()const{return _euler;}
 const Math::Vector3d &home()const{return _home;}
 uint32 flags1440()const{return _flags1440;}
 const Math::Vector3d &previousRoot()const{return _previous10B0;}
 const Math::Vector3d &snapshot1480()const{return _snapshot1480;}
 const CabinSourceWorldMatrix &rootWorld()const{return _world.world;}
 const Math::Vector3d &pendingDisplacement()const{return _displacement10D0;}
 const Math::Vector3d &storedCenter()const{return _center1140;}
 const SceneActorModel &asset()const{return _asset;}
 const Common::Array<Math::Vector3d> &vertices()const{return _worldVertices;}
 const Common::Array<Math::Vector3d> &normals()const{return _worldNormals;}
 const Common::Array<Math::Matrix4> &physicalJoints()const{return _worldJoints;}
 bool ready()const{return _loaded&&_registered&&_life.present;}
};
class ProbeEngine;
class NativePlayerPush;
uint32 residenceMovablePushInput(const ProbeEngine &e);
MovablePushPlayer residenceMovablePushPlayer(const ProbeEngine &e);
bool resolveResidencePushTarget(ProbeEngine &e,PlayerPushAnchorTarget (&targets)[3],uint32 low,uint32 high,PlayerPushAnchorTarget *&out);
bool residencePushTargetYaw(const ProbeEngine &e,const PlayerPushAnchorTarget &t,float &yaw);
bool residencePushTargetSinCos(ProbeEngine &e,float yaw,float &sy,float &cy);
bool runResidenceBookcaseController(ProbeEngine &e,NativePlayerPush &push,ResidenceBookcase &book);
} }
#endif
