/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionregistry.h"
#include "common/hashmap.h"
namespace Reevengi { namespace HD {
static const uint nullNode=~0U;
static bool valid(const CollisionBox &b) {
	for (uint a=0;a<3;++a) if (!(b.minimum.getData()[a]>=-1000000 && b.maximum.getData()[a]<=1000000 && b.minimum.getData()[a]<=b.maximum.getData()[a])) return false;
	return true;
}
static CollisionBox merge(const CollisionBox &a,const CollisionBox &b) {
	CollisionBox r;for (uint i=0;i<3;++i) { r.minimum.getData()[i]=MIN(a.minimum.getData()[i],b.minimum.getData()[i]);r.maximum.getData()[i]=MAX(a.maximum.getData()[i],b.maximum.getData()[i]); }return r;
}
static bool equal(const CollisionBox &a,const CollisionBox &b) { return a.minimum==b.minimum && a.maximum==b.maximum; }
static bool contains(const CollisionBox &a,const CollisionBox &b) {
	for (uint i=0;i<3;++i) if (a.minimum.getData()[i]>b.minimum.getData()[i] || b.maximum.getData()[i]>a.maximum.getData()[i]) return false;return true;
}
static float centreDistance(const CollisionBox &a,const CollisionBox &b) {
	const auto ac=a.minimum+a.maximum,bc=b.minimum+b.maximum;
	return (fabsf(ac.y()-bc.y())+fabsf(ac.x()-bc.x()))+fabsf(ac.z()-bc.z());
}
class RegistryEdit {
	CollisionRegistryTree &_tree;
	Common::HashMap<uint,CollisionRegistryNode> _changes;
	Common::Array<uint> _released;
	uint _popped=0,_added=0,_limit;
public:
	uint root,count;
	RegistryEdit(CollisionRegistryTree &tree,uint limit):_tree(tree),_limit(limit),root(tree.root),count(tree.leafCount) {}
	uint size() const { return _tree.nodes.size()+_added; }
	bool read(uint id,CollisionRegistryNode &node,bool active=true) const {
		if (id>=size()) return false;
		const auto found=_changes.find(id);
		if (found!=_changes.end()) node=found->_value;else { if (id>=_tree.nodes.size()) return false;node=_tree.nodes[id]; }
		return !active || (node.active && valid(node.bounds));
	}
	void write(uint id,const CollisionRegistryNode &node) { _changes[id]=node; }
	bool allocate(uint &id) {
		if (!_released.empty()) { id=_released.back();_released.pop_back(); }
		else if (_popped<_tree.freeNodes.size()) {
			id=_tree.freeNodes[_tree.freeNodes.size()-1-_popped++];CollisionRegistryNode old;
			if (!read(id,old,false) || old.active) return false;
		} else { if (size()>=_limit) return false;id=_tree.nodes.size()+_added++; }
		write(id,CollisionRegistryNode());return true;
	}
	bool release(uint id) {
		CollisionRegistryNode n;if (!read(id,n)) return false;
		n.active=false;n.parent=n.left=n.right=nullNode;write(id,n);_released.push_back(id);return true;
	}
	bool refit(uint id) {
		for (uint guard=0;id!=nullNode && guard<=size();++guard) {
			CollisionRegistryNode n,a,b;if (!read(id,n) || !read(n.left,a) || !read(n.right,b) || a.parent!=id || b.parent!=id) return false;
			const auto bounds=merge(a.bounds,b.bounds);if (equal(n.bounds,bounds)) return true;
			n.bounds=bounds;write(id,n);id=n.parent;
		}
		return id==nullNode;
	}
	bool attach(uint start,uint leaf) {
		CollisionRegistryNode item;if (!read(leaf,item) || item.right!=nullNode || count==nullNode) return false;
		++count;
		if (root==nullNode) { root=leaf;item.parent=nullNode;write(leaf,item);return true; }
		uint id=start,side=0;CollisionRegistryNode n;uint guard=0;
		for (;;) {
			if (!read(id,n) || ++guard>size()) return false;
			if (n.right==nullNode) break;
			CollisionRegistryNode a,b;if (!read(n.left,a) || !read(n.right,b) || a.parent!=id || b.parent!=id) return false;
			side=centreDistance(item.bounds,b.bounds)<centreDistance(item.bounds,a.bounds) ? 1:0;
			id=side ? n.right:n.left;
		}
		const uint parent=n.parent;uint branch;
		if (!allocate(branch)) return false;
		CollisionRegistryNode link;link.bounds=merge(n.bounds,item.bounds);link.parent=parent;link.left=id;link.right=leaf;write(branch,link);
		n.parent=branch;item.parent=branch;write(id,n);write(leaf,item);
		if (parent==nullNode) { if (root!=id) return false;root=branch;return true; }
		CollisionRegistryNode p;if (!read(parent,p)) return false;
		if (side==0 && p.left==id) p.left=branch;else if (side==1 && p.right==id) p.right=branch;else return false;
		write(parent,p);return refit(parent);
	}
	bool detach(uint leaf,bool freeLeaf) {
		CollisionRegistryNode n;if (!count || !read(leaf,n) || n.right!=nullNode) return false;
		--count;
		if (root==leaf) { root=nullNode;return !freeLeaf || release(leaf); }
		const uint parent=n.parent;CollisionRegistryNode p;if (!read(parent,p)) return false;
		const uint sibling=p.left==leaf ? p.right:p.right==leaf ? p.left:nullNode;
		CollisionRegistryNode s;if (!read(sibling,s) || s.parent!=parent) return false;
		const uint grand=p.parent;s.parent=grand;write(sibling,s);
		if (grand==nullNode) { if (root!=parent) return false;root=sibling; }
		else { CollisionRegistryNode g;if (!read(grand,g)) return false;if (g.left==parent)g.left=sibling;else if(g.right==parent)g.right=sibling;else return false;write(grand,g); }
		if (!release(parent) || !refit(grand)) return false;
		return !freeLeaf || release(leaf);
	}
	void commit() {
		_tree.nodes.resize(size());for (const auto &entry:_changes) _tree.nodes[entry._key]=entry._value;
		for (uint i=0;i<_popped;++i) _tree.freeNodes.pop_back();for (uint id:_released) _tree.freeNodes.push_back(id);
		_tree.root=root;_tree.leafCount=count;
	}
};
static bool managed(const CollisionRegistryTree &tree) {
	if (tree.nodes.size()>1000000 || tree.freeNodes.size()>tree.nodes.size()) return false;
	if (tree.root==nullNode) return !tree.leafCount;
	return tree.leafCount && tree.root<tree.nodes.size() && tree.nodes[tree.root].active && tree.nodes[tree.root].parent==nullNode;
}
bool insertCollisionRegistryLeaf(CollisionRegistryTree &tree,const CollisionBox &bounds,uint proxy,uint &leaf,uint limit) {
	if (!managed(tree) || !valid(bounds) || proxy==nullNode || limit>1000000) return false;
	RegistryEdit edit(tree,limit);uint next;if (!edit.allocate(next)) return false;
	CollisionRegistryNode n;n.bounds=bounds;n.left=proxy;edit.write(next,n);
	if (!edit.attach(edit.root,next)) return false;
	edit.commit();leaf=next;return true;
}
bool removeCollisionRegistryLeaf(CollisionRegistryTree &tree,uint leaf) {
	if (!managed(tree)) return false;RegistryEdit edit(tree,1000000);
	if (!edit.detach(leaf,true)) return false;edit.commit();return true;
}
bool updateCollisionRegistryLeaf(CollisionRegistryTree &tree,uint leaf,const CollisionBox &bounds,uint mode,uint limit) {
	if (!managed(tree) || !valid(bounds) || mode>2 || limit>1000000) return false;
	RegistryEdit edit(tree,limit);CollisionRegistryNode n;if (!edit.read(leaf,n) || n.right!=nullNode) return false;
	if (equal(n.bounds,bounds)) return true;n.bounds=bounds;edit.write(leaf,n);
	if (!mode) { if (!edit.refit(n.parent)) return false; }
	else if (mode==2) { if (!edit.detach(leaf,false) || !edit.attach(edit.root,leaf)) return false; }
	else {
		uint id=leaf,guard=0;CollisionRegistryNode current=n;
		while (current.parent!=nullNode) {
			if (++guard>edit.size()) return false;
			CollisionRegistryNode p,a,b;if (!edit.read(current.parent,p) || !edit.read(p.left,a) || !edit.read(p.right,b)) return false;
			if (a.parent!=current.parent || b.parent!=current.parent) return false;
			if (contains(p.bounds,merge(a.bounds,b.bounds))) break;
			id=current.parent;current=p;
		}
		if (id!=leaf) { uint start=current.parent;if (!edit.detach(leaf,false)) return false;if (start==nullNode)start=edit.root;if (!edit.attach(start,leaf)) return false; }
	}
	edit.commit();return true;
}
bool transferCollisionRegistryLeaf(CollisionRegistryTree &source,uint sourceLeaf,
		CollisionRegistryTree &destination,const CollisionBox &bounds,uint proxy,uint &destinationLeaf,uint limit) {
	if (&source==&destination || !managed(source) || !managed(destination) || !valid(bounds) || proxy==nullNode || limit>1000000) return false;
	RegistryEdit from(source,1000000),to(destination,limit);CollisionRegistryNode old;
	if (!from.read(sourceLeaf,old) || old.right!=nullNode || old.left!=proxy || !from.detach(sourceLeaf,true)) return false;
	uint next;if (!to.allocate(next)) return false;
	CollisionRegistryNode n;n.bounds=bounds;n.left=proxy;to.write(next,n);
	if (!to.attach(to.root,next)) return false;
	from.commit();to.commit();destinationLeaf=next;return true;
}
} }
