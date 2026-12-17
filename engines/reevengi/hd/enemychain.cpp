/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/enemy.h"
#include "common/util.h"
namespace Reevengi { namespace HD {
bool poseEnemyChain(const EnemyModel &model,EnemyActor &actor,Common::Array<Math::Matrix4> &bones,
		Common::Array<Math::Vector3d> &pose,uint32 elapsed,Common::String &error) {
	if(!actor.dog.active || actor.dog.type!=2 || model.chain.nodes.empty())return true;
	error="Invalid live dog chain binding";
	const ChainDefinition &chain=model.chain;const ChainBinding &binding=model.chainBinding;
	if(chain.groups.size()!=1 || binding.nodes.size()!=chain.nodes.size() || actor.scale!=1)return false;
	Math::Matrix4 transform;transform.setToIdentity();const float sine=sinf(actor.yaw),cosine=cosf(actor.yaw);
	transform(0,0)=cosine;transform(0,2)=sine;transform(2,0)=-sine;transform(2,2)=cosine;transform.setPosition(actor.position);
	Math::Matrix4 inverse=transform;inverse.invertAffineOrthonormal();
	Common::Array<Math::Matrix4> world;for(const auto &bone:bones)world.push_back(transform*bone);
	const uint parent=model.bones[binding.nodes[0]].parent;if(parent>=bones.size())return false;
	const bool initialize=actor.chainPoints.size()!=chain.nodes.size();
	if(initialize){
		actor.chainPoints.clear();actor.chainFrames.clear();actor.chainClock=0;
		for(uint n=0;n<binding.nodes.size();++n){
			ChainPoint point;point.position=point.previous=world[binding.nodes[n]].getPosition();
			ChainFrame frame;frame.frame=world[binding.nodes[n]];
			if(n+1<binding.nodes.size()){
				frame.restDirection=model.bones[binding.nodes[n+1]].localBind.getPosition();point.length=frame.restDirection.length();
				if(point.length<=0)return false;frame.restDirection/=point.length;
			}
			actor.chainPoints.push_back(point);actor.chainFrames.push_back(frame);
		}
	}
	Common::Array<ChainCapsule> capsules;if(!buildChainCapsules(chain,binding,world,1,capsules))return false;
	// Physics advances once per simulation interval, never per draw. A short
	// initial settle removes the resource's vertical construction pose.
	actor.chainClock+=MIN<uint32>(elapsed,100)*.001f;
	uint steps=initialize ? 90 : uint(actor.chainClock/chain.step);
	if(!initialize)actor.chainClock-=steps*chain.step;
	actor.chainPoints[0].position=world[binding.nodes[0]].getPosition();
	ChainForceInput force;force.delta=force.previousDelta=chain.step;
	for(uint step=0;step<steps;++step){
		for(auto &point:actor.chainPoints)point.contactFlags=0;
		if(!advanceChainForces(chain,0,force,actor.chainPoints))return false;
		for(uint pass=0;pass<chain.iterations[0];++pass)if(!solveChainStretch(chain,0,actor.chainPoints))return false;
		for(uint pass=0;pass<chain.iterations[3];++pass)if(!resolveChainSelfContacts(chain,0,1,actor.chainPoints))return false;
		for(uint pass=0;pass<chain.iterations[2];++pass)if(!resolveChainBodyContacts(chain,0,capsules,actor.chainPoints))return false;
	}
	for(uint n=0;n<binding.nodes.size();++n)actor.chainFrames[n].frame.setPosition(actor.chainPoints[n].position);
	if(!finalizeChainFrames(chain,0,world[parent],false,actor.chainPoints,actor.chainFrames))return false;
	for(uint n=0;n<binding.nodes.size();++n)bones[binding.nodes[n]]=inverse*actor.chainFrames[n].frame;
	// Publish the solved frames to both vertices and normals. Keeping the
	// solver separate from skinning left the visible chain in its bind pose.
	Common::Array<Math::Matrix4> skin;for(uint b=0;b<bones.size();++b)skin.push_back(bones[b]*model.bones[b].inverseBind);
	Common::Array<Math::Vector3d> vertices;
	for(uint v=0;v<model.mesh.vertices.size();++v){
		Math::Vector3d point;
		for(uint w=0;w<ARRAYSIZE(model.mesh.skin[v].weight);++w){
			const float weight=model.mesh.skin[v].weight[w];if(!weight)continue;
			const uint bone=model.mesh.skin[v].bone[w];if(bone>=skin.size())return false;
			Math::Vector3d vertex=model.mesh.vertices[v];skin[bone].transform(&vertex,true);point+=vertex*weight;
		}
		if(!(fabsf(point.x())<100000 && fabsf(point.y())<100000 && fabsf(point.z())<100000))return false;
		vertices.push_back(point);
	}
	pose=vertices;error.clear();return true;
}
} }
