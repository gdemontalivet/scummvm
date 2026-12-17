/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/collisionlinemodel.h"
namespace Reevengi { namespace HD {
static float mul(float a,float b) { volatile float value=a*b;return value; }
static float add(float a,float b) { volatile float value=a+b;return value; }
static float square(const Math::Vector3d &v) {
 return add(add(mul(v.y(),v.y()),mul(v.x(),v.x())),mul(v.z(),v.z()));
}
static bool finite(const Math::Vector3d &v) {
 for(uint a=0;a<3;++a)if(!(v.getData()[a]>=-3.4028234663852886e+38f && v.getData()[a]<=3.4028234663852886e+38f))return false;
 return true;
}
static Math::Vector3d reverseCross(const Math::Vector3d &a,const Math::Vector3d &b) {
 return Math::Vector3d(mul(a.z(),b.y())-mul(a.y(),b.z()),
  mul(a.x(),b.z())-mul(a.z(),b.x()),mul(a.y(),b.x())-mul(a.x(),b.y()));
}
bool resolveCollisionLineModelTriangle(const CollisionLineModelResource &r,uint mesh,uint raw,
 CollisionLineModelTriangle &triangle) {
 if(mesh>=r.meshes.size() || raw>=r.meshes[mesh].primitiveMap.size())return false;
 const uint mapped=r.meshes[mesh].primitiveMap[raw];if(mapped>=r.primitives.size())return false;
 const auto &indices=r.primitives[mapped];Math::Vector3d v[3];
 for(uint a=0;a<3;++a){if(indices.vertex[a]>=r.posedVertices.size())return false;v[a]=r.posedVertices[indices.vertex[a]];if(!finite(v[a]))return false;}
 auto next=triangle;next.vertices[0]=v[0];next.vertices[1]=v[2];next.vertices[2]=v[1];
 next.normal=reverseCross(v[1]-v[0],v[2]-v[0]);
 const float length=sqrtf(square(next.normal));
 if(length>=1.1920928955078125e-7f){const float inverse=1.f/length;for(uint a=0;a<3;++a)next.normal.getData()[a]=mul(next.normal.getData()[a],inverse);}
 if(!finite(next.normal))return false;
 next.geometryPrimitive=mapped;triangle=next;return true;
}
static bool usable(const CollisionLineModelTriangle &t) {
 const auto e1=t.vertices[1]-t.vertices[0],e2=t.vertices[2]-t.vertices[1],e3=t.vertices[0]-t.vertices[2];
 const float first=square(e1),second=square(e2),epsilon=1.1920928955078125e-7f;
 if(first<epsilon || second<epsilon || square(e3)<epsilon)return false;
 const float i1=1.f/sqrtf(first),i2=1.f/sqrtf(second);
 const float dot=add(add(mul(mul(mul(e1.y(),i1),i2),e2.y()),mul(mul(mul(e1.x(),i1),i2),e2.x())),
  mul(mul(mul(e1.z(),i1),i2),e2.z()));
 if(fabsf(dot)>=.9999998807907104f)return false;
 return square(reverseCross(e1,t.vertices[2]-t.vertices[0]))>=9.999999747378752e-5f;
}
bool executeCollisionLineModelPrimitive(const CollisionLineModelResource &r,uint mesh,uint tree,uint primitive,
 const CollisionPreparedLine &query,const Math::Vector3d &padding,uint32 mask,bool primitiveFilter,
 CollisionLineModelHost *host,CollisionLineModelResult &result,bool &accepted) {
 if(mesh>=r.meshes.size() || tree>=r.meshes[mesh].subtrees.size() || tree>65535 || (primitiveFilter && !host))return false;
 const uint base=r.meshes[mesh].subtrees[tree].primitiveBase;
 if(base>r.primitives.size() || primitive>=r.primitives.size()-base)return false;
 // Scope791760 byte49 is zero. Do not apply a second actor transform.
 CollisionPreparedLine local;if(!prepareCollisionLineFrame(query,nullptr,padding,local))return false;
 const uint raw=base+primitive,material=r.primitives[raw].material;
 if(material>=r.materialCategories.size())return false;
 if(!collisionAttributeMatches(mask,r.materialCategories[material])){accepted=false;return true;}
 if(primitiveFilter){bool allow=false;if(!host->acceptModelPrimitive(mesh,tree,primitive,raw,material,allow))return false;if(!allow){accepted=false;return true;}}
 CollisionLineModelTriangle triangle;if(!resolveCollisionLineModelTriangle(r,mesh,raw,triangle))return false;
 if(!usable(triangle)){accepted=false;return true;}
 auto next=result;bool hit=false;
 if(!accumulateCollisionLineTriangle(triangle.vertices,triangle.normal,local.query,next.contact.selected,hit))return false;
 if(hit){next.contact.customScope=true;next.mesh=mesh;next.tree=tree;next.primitive=primitive;next.rawPrimitive=raw;
  next.geometryPrimitive=triangle.geometryPrimitive;next.material=material;result=next;}
 accepted=hit;return true;
}
} }
