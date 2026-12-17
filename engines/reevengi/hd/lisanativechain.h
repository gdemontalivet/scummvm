/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISANATIVECHAIN_H
#define REEVENGI_HD_LISANATIVECHAIN_H
#include "cabinnativelife.h"
#include "chain.h"
#include "chainlifecycle.h"
#include "routeactorbox.h"
namespace Graphics {struct Surface;}
namespace Reevengi { namespace HD {
class LisaNativeActor;class RoomProjection;struct ActorFlash;
// Actual693B90 actor/694390 chain unit. Nodes use em0af's skeleton;
// collision capsules retain the parent em0a namespace and current pose epoch.
class LisaNativeChain final {
 friend class ProbeEngine;
 LisaNativeActor &_parent;CabinNativeLife _life;CabinNativeHandle _parentIdentity;
 RouteActorBox _routeBody;
 const void *_linkedFB4=nullptr; // Actual535520 constructor field, current model-birth profile.
 ChainUnitLife _unit;ChainCallbackGraph _callbacks;bool _unitPresent=false;
 Common::Array<ChainPoint> _points;Common::Array<ChainFrame> _frames;
 Common::Array<Math::Matrix4> _joints;
 Common::Array<Math::Vector3d> _vertices,_normals;
 float _clock=0,_previousDelta=1;uint64 _parentEpoch=~uint64(0);uint _steps=0,_contacts=0;
 bool _bound=false,_retired=false;
 bool currentParent()const;
 bool publish();bool sceneContacts();bool limitEdges();bool advanceGroup(float seconds);
public:
 explicit LisaNativeChain(LisaNativeActor&);
 ~LisaNativeChain();
 bool bind(uint selector);bool advance(float seconds);bool reposition();bool retire();
 bool setQuery(uint32 mask,bool set);
 bool removeVirtual3C();
 const CabinNativeLife&life()const{return _life;}
 const RouteActorBox*routeBody()const;
 const Common::Array<ChainPoint>&points()const{return _points;}
 const Common::Array<Math::Matrix4>&joints()const{return _joints;}
 const Common::Array<Math::Vector3d>&vertices()const{return _vertices;}
 uint64 parentEpoch()const{return _parentEpoch;}
 uint steps()const{return _steps;}uint contacts()const{return _contacts;}
 bool bound()const;
 void draw(Graphics::Surface&,const RoomProjection&,Common::Array<float>&,const ActorFlash&);
};
} }
#endif
