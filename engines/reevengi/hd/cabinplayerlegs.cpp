/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cabinplayerlegs.h"
#include <cmath>
#include <cstring>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String&e,const char*s){e=s;return false;}
}
CabinPlayerRegisteredLeg1570::CabinPlayerRegisteredLeg1570(CabinLegGraph&g,CabinLegPhysicalModel&p,CabinPlayerMotionRuntime&m,const CabinNativeLife&life,const float&playerUnits,const float&globalUnits,CabinLegGroundOwner&scene):_graph(g),_physical(p),_motion(m),_player(life),_playerUnits(playerUnits),_globalUnits(globalUnits),_heightScene(scene){}
CabinPlayerRegisteredLeg1570::~CabinPlayerRegisteredLeg1570(){
 if(_bound&&_graph.controller1570==this){if(_graph.model==&_physical){Common::String ignored;for(uint leg=0;leg<2;++leg)detachCabinLegGraph900210(_graph,leg,_player.flags0C,ignored);}_graph.controller1570=nullptr;}
}
bool CabinPlayerRegisteredLeg1570::owner(Common::String&e)const{
 if(!_bound||_graph.controller1570!=this||!_player.present||_player.token()!=_playerToken||!_motion.bound||_graph.model!=&_physical||_graph.solvers.size()!=2||_graph.definitions.size()!=2)return fail(e,"Player1570 lacks its actual bound player/model/leg lifetime");e.clear();return true;
}
bool CabinPlayerRegisteredLeg1570::bind(Common::String&e){
 if(_bound||_graph.controller1570)return fail(e,"Player1570 is already bound to its actual controller");
 if(!_player.present||(_player.stateLow3()!=1&&_player.stateLow3()!=2)||!_motion.bound||_graph.model!=&_physical||_graph.solvers.size()!=2||_graph.definitions.size()!=2)return fail(e,"Player1570 binding requires the actual living player and both leg graphs");
 for(uint leg=0;leg<2;++leg){uint attached=0;for(const auto&list:_graph.registered)for(uint index:list)if(_graph.nodes[index].leg==leg)++attached;if(attached!=3)return fail(e,"Player1570 binding has an incomplete leg registration");}
 _playerToken=_player.token();for(uint leg=0;leg<2;++leg){auto&w=_weights.legs[leg];w.current=_graph.solvers[leg].profile.weight;w.enabled=_graph.solvers[leg].profile.solverEnabled;w.hasTimeOwner=true;w.timeOwnerFlags=_player.flags0C;w.timeOwnerUnits=_playerUnits;}_graph.controller1570=this;_bound=true;e.clear();return true;
}
bool CabinPlayerRegisteredLeg1570::configure6800E0(bool enabled,Common::String&e){return configureMask6800E0(enabled?1:0,1,e);}
bool CabinPlayerRegisteredLeg1570::configureMask6800E0(byte enabled,uint32 mask,Common::String&e){
 if(!owner(e))return false;cabinLegEnabled6800E0(_weights,enabled,mask);for(uint leg=0;leg<2;++leg)_graph.solvers[leg].profile.solverEnabled=_weights.legs[leg].enabled;e.clear();return true;
}
bool CabinPlayerRegisteredLeg1570::advanceVirtual20(CabinPlayerMotionRuntime&m,Common::String&e){
 if(!owner(e)||&m!=&_motion)return e.empty()?fail(e,"Player1570 received a different native model"):false;
 if(!std::isfinite(_weights.units)||!std::isfinite(_playerUnits)||!std::isfinite(_globalUnits)||!std::isfinite(_motion.actor.position.y()))return fail(e,"Player1570 units/actor44 are nonfinite");
 auto weights=_weights;auto graph=_graph;
 for(uint leg=0;leg<2;++leg){auto&w=weights.legs[leg];if(w.hasTimeOwner){w.timeOwnerFlags=_player.flags0C;w.timeOwnerUnits=_playerUnits;}if(!std::isfinite(w.current)||!std::isfinite(w.target)||!std::isfinite(w.rate))return fail(e,"Player1570 common-node weight is nonfinite");}
 bool detach[2];cabinLegWeights680050(weights,_globalUnits,detach);
 for(uint leg=0;leg<2;++leg){if(detach[leg]&&!detachCabinLegGraph900210(graph,leg,_player.flags0C,e))return false;if(!std::isfinite(weights.legs[leg].current))return fail(e,"Player1570 weight update is nonfinite");graph.solvers[leg].profile.weight=weights.legs[leg].current;graph.solvers[leg].profile.solverEnabled=weights.legs[leg].enabled;graph.solvers[leg].ground.actorY=_motion.actor.position.y();}
 _weights=weights;_graph=graph;e.clear();return true;
}
bool CabinPlayerRegisteredLeg1570::root50(CabinLegMatrix&out,Common::String&e){
 if(!owner(e)||(_player.stateLow3()!=1&&_player.stateLow3()!=2)||_motion.frameOpen||!_motion.currentWorldCache||!_motion.currentWorldCache->modelClockAndHierarchyComplete||_motion.currentWorldCache->epoch!=_motion.updateEpoch||_motion.worldEpoch!=_motion.updateEpoch)return e.empty()?fail(e,"Player6802E0 has no complete current native WORLD owner"):false;
 std::memcpy(out.words,_motion.currentWorldCache->root.words,64);e.clear();return true;
}
bool CabinPlayerRegisteredLeg1570::position44(float&out,Common::String&e){if(!owner(e))return false;out=_motion.actor.position.y();e.clear();return true;}
bool CabinPlayerRegisteredLeg1570::height6802E0(float&out,Common::String&e){if(!owner(e))return false;return cabinLegHeight6802E0(true,this,&_heightScene,out,e);}
} }
