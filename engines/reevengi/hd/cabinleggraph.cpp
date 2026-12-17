/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cabinleggraph.h"
#include <cstring>
namespace Reevengi { namespace HD { namespace {
bool fail(Common::String&e,const char*s){e=s;return false;}
void mark(CabinLegGraph&g,uint physical){for(int p=physical;p>=0;p=g.parents[p])g.bones[p].flags94|=0x10000;}
bool depth(CabinLegGraph&g,uint b){
 auto&bone=g.bones[b];if(bone.depthC!=0xffffffffu)return true;
 if(bone.flags94&0x20000)return false;
 bone.flags94|=0x20000;const int parent=g.parents[b];
 if(parent<0)bone.depthC=0;
 else{if(!depth(g,parent))return false;if(!g.registered[b].empty())mark(g,b);bone.depthC=g.bones[parent].depthC+1;}
 bone.flags94&=~0x20000u;return true;
}
bool rebuild(CabinLegGraph&g){
 for(auto&b:g.bones){b.flags94&=~0x30000u;b.depthC=0xffffffffu;}
 for(uint b=0;b<g.bones.size();++b)if(!depth(g,b))return false;
 for(uint b=0;b<g.bones.size();++b)g.order48C[b]=b;
 // Source selection/exchange sort, including its indirect tie ordering.
 for(uint i=0;i<g.order48C.size();++i)for(uint j=i+1;j<g.order48C.size();++j)
  if(g.bones[g.order48C[j]].depthC<g.bones[g.order48C[i]].depthC){const byte tmp=g.order48C[i];g.order48C[i]=g.order48C[j];g.order48C[j]=tmp;}
 g.dirtyF39=false;return true;
}
}
bool bindCabinLegGraph(const std::vector<CabinLegDefinition>&definitions,CabinLegPhysicalModel&m,uint32 lifeFlags,uint32 flags,uint32 actorFlags,CabinLegGraph&out,Common::String&e){
 if((lifeFlags&7)!=1&&(lifeFlags&7)!=2)return fail(e,"Leg registration requires the actual living native model owner");
 if(m.bones.empty()||m.bones.size()>255||definitions.empty()||definitions.size()>2)return fail(e,"Leg registration has no admitted physical skeleton/resources");
 CabinLegGraph g;g.model=&m;g.definitions=definitions;g.model498=flags|0x1000000;g.model108=actorFlags;g.bones.resize(m.bones.size());g.parents.resize(m.bones.size());g.registered.resize(m.bones.size());g.order48C.resize(m.bones.size());
 std::memcpy(g.animationMap,m.animationMap,256);
 for(uint b=0;b<m.bones.size();++b){const int p=m.bones[b].parent;if(p < -1||p>=int(m.bones.size()))return fail(e,"Leg registration has an invalid physical parent");g.parents[b]=p;}
 // Validate topology before marking parent chains.
 if(!rebuild(g))return fail(e,"Leg registration has cyclic physical parents");
 g.dirtyF39=true;
 for(uint leg=0;leg<definitions.size();++leg){
  CabinLegSolver solver;if(!initializeCabinLegSolver(definitions[leg],solver,e))return false;
  g.solvers.push_back(solver);
  for(uint joint=0;joint<3;++joint){const uint selector=definitions[leg].joints[joint].selector;
   if(selector>255||m.animationMap[selector]==255||m.animationMap[selector]>=m.bones.size())return fail(e,"Leg registration selector has no actual physical bone");
   const uint physical=m.animationMap[selector];
   if(joint){const uint previous=g.nodes.back().physical;int parent=g.parents[physical];while(parent>=0&&uint(parent)!=previous)parent=g.parents[parent];if(parent<0)return fail(e,"Leg registration is not an ordered physical leg chain");}
   CabinLegGraphNode node;node.leg=leg;node.joint=joint;node.physical=physical;node.enabled61=solver.profile.nodeEnabled;node.priority50=joint?1000:definitions[leg].priority;
   auto&list=g.registered[physical];list.push_back(g.nodes.size());g.nodes.push_back(node);
   for(uint i=0;i<list.size();++i)for(uint j=i+1;j<list.size();++j)if(g.nodes[list[j]].priority50<g.nodes[list[i]].priority50){const uint tmp=list[i];list[i]=list[j];list[j]=tmp;}
   mark(g,physical);
  }
 }
 out=g;e.clear();return true;
}
bool detachCabinLegRoot7C3670(CabinLegGraph&g,uint leg,uint32 lifeFlags,Common::String&e){
 if(!g.model||leg>=g.solvers.size()||g.registered.size()!=g.bones.size())return fail(e,"IK root detach lacks its actual registered model/leg");
 for(uint physical=0;physical<g.registered.size();++physical){auto&list=g.registered[physical];for(uint i=0;i<list.size();++i){const auto&node=g.nodes[list[i]];if(node.leg!=leg||node.joint)continue;
  if(i==0&&((lifeFlags&7)==1||(lifeFlags&7)==2)){g.model498|=0x1000000;mark(g,physical);}
  list.erase(list.begin()+i);break;
 }}
 e.clear();return true;
}
bool detachCabinLegGraph900210(CabinLegGraph&g,uint leg,uint32 lifeFlags,Common::String&e){
 if(!g.model||leg>=g.solvers.size()||g.registered.size()!=g.bones.size())return fail(e,"IK detach lacks its actual registered model/leg");
 for(uint joint=0;joint<3;++joint)for(uint physical=0;physical<g.registered.size();++physical){auto&list=g.registered[physical];for(uint i=0;i<list.size();++i){const auto&node=g.nodes[list[i]];if(node.leg!=leg||node.joint!=joint)continue;
   if(i==0&&((lifeFlags&7)==1||(lifeFlags&7)==2)){g.model498|=0x1000000;mark(g,physical);}
   list.erase(list.begin()+i);break;
  }}
 g.solvers[leg].ground.explicitTarget=false;e.clear();return true;
}
bool evaluateCabinLegGraph(CabinLegGraph&state,CabinLegPhysicalModel&model,const CabinLegPoint&actorScale,uint32 flags,uint64 epoch,const std::vector<CabinLegGroundOwner *>&ground,CabinLegPackedXYOwner*trig,Common::String&e){
 if(state.model!=&model||!model.currentWorldBound||model.epoch!=epoch||state.bones.size()!=model.bones.size()||state.definitions.size()!=state.solvers.size()||ground.size()!=state.solvers.size())return fail(e,"Registered hierarchy lacks the actual same-epoch physical model/leg owners");
 if(std::memcmp(state.animationMap,model.animationMap,256))return fail(e,"Registered hierarchy animation map changed without rebinding");
 for(uint b=0;b<model.bones.size();++b)if(state.parents[b]!=model.bones[b].parent)return fail(e,"Registered hierarchy physical topology changed without rebinding");
 auto g=state;auto m=model;
 if(g.dirtyF39&&!rebuild(g))return fail(e,"Registered hierarchy dependency graph is cyclic");
 const auto mode=selectCabinBoneWorld7C92E0(g.model498,g.model108);const bool callbacks=!(flags&2)&&(g.model498&0x1000000);
 for(byte physical:g.order48C){
  const auto&bone=g.bones[physical];if((bone.flags90&0x20)||((flags&1)&&!(bone.flags94&0x10000)))continue;
  if(!updateCabinBoneWorld(m,physical,mode,actorScale,epoch))return fail(e,"Original ordinary WORLD profile has invalid current physical inputs");
  if(callbacks)for(uint binding:g.registered[physical]){
   const auto&node=g.nodes[binding];auto&solver=g.solvers[node.leg];const bool oldEnabled=solver.profile.nodeEnabled;solver.profile.nodeEnabled=node.enabled61;bool applied=false;
   const bool ok=node.joint?applyCabinLegSolverJoint(solver,m,node.joint,epoch,applied,e):evaluateCabinLegSolver8F17D0(g.definitions[node.leg],solver,m,epoch,ground[node.leg],trig,applied,e);
   solver.profile.nodeEnabled=oldEnabled;if(!ok)return false;
  }
 }
 g.completedEpoch=epoch;g.lastFlags=flags;++g.passes;state=g;model=m;e.clear();return true;
}
} }
