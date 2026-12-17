/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "chainlifecycle.h"
namespace Reevengi { namespace HD {
namespace {
void head7C9010(ChainCallbackGraph &g,uint physical,int head,uint32 life){
 g.heads[physical]=head;
 if((life&7)!=1&&(life&7)!=2)return;
 g.model498|=0x1000000;
 for(int b=physical;b>=0;b=g.parents[b]){
  g.flags94[b]|=0x10000;
 }
}
}
bool detachChainCallback7C3670(ChainCallbackGraph&g,uint index,uint32 life){
 auto &n=g.nodes[index];if(n.physical<0)return false;
 if(n.previous<0){if(n.next>=0)g.nodes[n.next].previous=-1;head7C9010(g,n.physical,n.next,life);}
 else {g.nodes[n.previous].next=n.next;if(n.next>=0)g.nodes[n.next].previous=n.previous;}
 n.previous=n.next=n.physical=-1;n.rank4C=0xffffffffU;return true;
}
bool registerChainCallback7C37A0(ChainCallbackGraph&g,uint index,uint selector,uint32 life){
 if(index>=g.nodes.size())return false;
 detachChainCallback7C3670(g,index,life);
 if(!g.modelOwner||selector>255||g.animationMap[selector]>=g.parents.size())return false;
 const uint physical=g.animationMap[selector];auto &n=g.nodes[index];
 int head=g.heads[physical];
 if(head<0){n.physical=physical;n.rank4C=0;head7C9010(g,physical,index,life);return true;}
 Common::Array<uint> list;
 for(int at=head;at>=0;at=g.nodes[at].next){if(list.size()>=31)return false;list.push_back(at);}
 n.physical=physical;n.previous=list.back();g.nodes[list.back()].next=index;n.rank4C=list.size();
 setChainCallbackPriority7C38D0(g,index,n.priority50,life);return true;
}
void setChainCallbackPriority7C38D0(ChainCallbackGraph&g,uint index,uint32 priority,uint32 life){
 auto&n=g.nodes[index];n.priority50=priority;if(n.physical<0)return;
 Common::Array<uint> list;for(int at=g.heads[n.physical];at>=0;at=g.nodes[at].next)list.push_back(at);
 if(list.size()<2)return;
 // Source unsigned pairwise exchanges, including their tie permutations.
 for(uint i=0;i+1<list.size();++i)for(uint j=i+1;j<list.size();++j)
  if(g.nodes[list[i]].priority50>g.nodes[list[j]].priority50){const uint tmp=list[i];list[i]=list[j];list[j]=tmp;}
 for(uint i=0;i<list.size();++i){auto &entry=g.nodes[list[i]];entry.previous=i?int(list[i-1]):-1;entry.next=i+1<list.size()?int(list[i+1]):-1;entry.rank4C=i;}
 head7C9010(g,n.physical,list[0],life);
}
bool registerChainUnitRoot7C37A0(ChainUnitLife&u,ChainCallbackGraph&g,uint selector,uint32 life){
 if(!registerChainCallback7C37A0(g,u.root,selector,life))return false;
 // An empty target list takes7C3824 and does not call virtual54. Otherwise
 // A0A6A0 first sorts the root, then A0A670 sets EVERY group node to root+1.
 const auto&root=g.nodes[u.root];
 if(root.previous>=0||root.next>=0)for(auto&group:u.groups)for(uint i=0;i<group.count;++i)
  setChainCallbackPriority7C38D0(g,group.first+i,root.priority50+1,life);
 return true;
}
void unbindChainUnitA0A250(ChainUnitLife&u,ChainCallbackGraph&g,uint32 life){
 for(auto&group:u.groups){for(uint i=0;i<group.count;++i)detachChainCallback7C3670(g,group.first+i,life);group.active18=false;}
 detachChainCallback7C3670(g,u.root,life);
}
void removeChainUnit7C35A0(ChainUnitLife&u,ChainCallbackGraph&g,uint32 life){
 if(u.flags0C&0x2000)return;
 const uint low=u.flags0C&7;if(low==1||low==2)u.flags0C=(u.flags0C&~7U)|3;
 unbindChainUnitA0A250(u,g,life);
}
} }
