/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_LISANATIVELEGS_H
#define REEVENGI_HD_LISANATIVELEGS_H
#include "cabinleggraph.h"
#include "cabinleglifecycle.h"
#include "cabinmotion.h"
#include "cabinnativelife.h"
namespace Reevengi { namespace HD {
class ProbeEngine;
struct LisaNativeLegResources {std::vector<CabinLegDefinition> definitions;};
bool loadLisaNativeLegResources(const Common::Path&,LisaNativeLegResources&,Common::String&);
// Actual main1570: weight frame and registered interleaved physical WORLD
// publication. It owns no actor identity, animation/MSL clock or fake floor.
class LisaNativeLeg1570 final:public CabinLegGroundOwner {
 ProbeEngine &_engine;const CabinNativeLife &_life;
 CabinLegGraph _graph;CabinLegPhysicalModel _physical;CabinLegWeights _weights;
 CabinLegControllerLife _controllerLife;const void*_sourceParent=nullptr;
 bool _bound=false;uint64 _identity=0,_preparedEpoch=0,_preparedClock=0;
 bool import(const CabinMotionRuntime&,const SourceActorWorldState&,CabinLegPhysicalModel&,Common::String&);
 bool query(const CabinLegGroundQuery&,CabinLegGroundHit&)override;
public:
 LisaNativeLeg1570(ProbeEngine&,const CabinNativeLife&,const void*sourceParent);
 ~LisaNativeLeg1570();
 bool bind(const LisaNativeLegResources&,const CabinMotionRuntime&,const SourceActorWorldState&,Common::String&);
 //572B50:6800E0/1570 virtual20 AFTER94 sampling/clock,BEFOREtransitions.
 bool prepareFrame48(const CabinMotionRuntime&,Common::String&);
 bool publish(const CabinAssets&,CabinMotionRuntime&,const SourceActorWorldState&,bool clocked,Common::String&);
 bool removeVirtual3C();bool postVirtual28()const;
 const CabinLegControllerLife&controllerLife()const{return _controllerLife;}
 bool translatePhysical(const Math::Vector3d&,Common::String&);
 uint64 passes()const{return _graph.passes;}
 uint64 preparedEpoch()const{return _preparedEpoch;}
 uint64 preparedClock()const{return _preparedClock;}
 const CabinLegGraph&graph()const{return _graph;}
 const CabinLegPhysicalModel&physical()const{return _physical;}
};
} }
#endif
