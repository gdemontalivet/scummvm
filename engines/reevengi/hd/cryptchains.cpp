/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/graveyard.h"
#include <cmath>
namespace Reevengi { namespace HD {
//4a7680/573d90: four original anchors, ten nodes/nine ido148 models.
// The coffin end is node0; the fixed ceiling anchor is node9.
static const Math::Vector3d anchors[]={
 Math::Vector3d(-36.8999977f,549.9000244f,-4321.1000977f),
 Math::Vector3d(-41.4000015f,579.5f,-3986.1999512f),
 Math::Vector3d(192.3000031f,337,-4397.2998047f),
 Math::Vector3d(206.5000153f,337,-3905.6999512f)
};
static bool finiteChainPoint(const Math::Vector3d &p){for(uint a=0;a<3;++a)if(!(p.getData()[a]>=-1000000 && p.getData()[a]<=1000000))return false;return true;}
bool updateCryptChains(GraveyardScene &scene,float units,Common::String &error){
 auto &s=scene.suspension;
 if(!(units>=0 && units<=3) || scene.chainLink.mesh.vertices.empty() || scene.chainLink.mesh.normals.size()!=scene.chainLink.mesh.vertices.size()){error="Original coffin chain mesh/clock is absent";return false;}
 if(!s.initialized){
  for(uint c=0;c<4;++c){
   auto direction=anchors[c]-s.attachment[c];s.spacing[c]=direction.length()*.980000019f/9;
   if(!(s.spacing[c]>0)){error="Original coffin chain endpoints coincide";return false;}direction.normalize();
   s.nodes[c][9]=anchors[c];
   //5741d0 initializes successive nodes one unit apart before5744b0.
   for(int n=8;n>=0;--n)s.nodes[c][n]=s.nodes[c][n+1]-direction;
   for(uint n=0;n<10;++n)s.previous[c][n]=s.nodes[c][n];
  }
  s.initialized=true;
 }
 bool sampleVelocity=false;if(units>0){s.clock+=units;if(s.clock>=1){s.clock-=1;sampleVelocity=true;}}
 for(uint c=0;c<4;++c){
  const bool released=s.stage>=4 || (c==2 && s.stage>=1) || (c==3 && s.stage>=2);
  auto *p=s.nodes[c];auto *v=s.velocity[c];
  for(uint n=0;n<10;++n){
   p[n]+=v[n]*units;
   //5744b0's r10b branch: released coffin end, gravity8 and the
   // authored rear/front limits. Mask releases do not request14d4 RNG.
   if(released && units>0){
    p[n].y()-=units*8;
    if(p[n].z()<-4400 || p[n].z()>-3900){s.previous[c][n]=p[n];p[n].z()-=2*v[n].z()*units;}
   }
  }
  if(!released)p[0]=s.attachment[c];
  const uint forward=released?9:8;
  for(uint n=0;n<forward;++n){auto d=p[n+1]-p[n];const float length=d.length();if(length>s.spacing[c]){d/=length;p[n+1]=p[n]+d*s.spacing[c];}}
  p[9]=anchors[c];
  for(int n=8;n>=0;--n){auto d=p[n]-p[n+1];const float length=d.length();if(length>.00000011920929f)d/=length;p[n]=p[n+1]+d*s.spacing[c];}
  for(uint n=0;n<10;++n){
   if(!finiteChainPoint(p[n])){error="Nonfinite original coffin chain node";return false;}
   if(sampleVelocity){const auto d=p[n]-s.previous[c][n];v[n]=d*(d.y()<0?.75f:.175f);s.previous[c][n]=p[n];}
  }
  for(uint n=0;n<9;++n){
   auto forwardAxis=p[n+1]-p[n];if(forwardAxis.length()<=.000001f){error="Degenerate coffin chain segment";return false;}forwardAxis.normalize();
   //5744b0 publishes yaw/negative pitch; its local Z follows the nodes.
   Math::Vector3d right(forwardAxis.z(),0,-forwardAxis.x());
   if(right.length()<.000001f)right=Math::Vector3d(1,0,0);else right.normalize();
   const auto up=Math::Vector3d::crossProduct(forwardAxis,right);
   const float scale=s.spacing[c]*.10000000149f;auto &segment=s.segments[c][n];
   segment.pose.resize(scene.chainLink.mesh.vertices.size());segment.normals.resize(scene.chainLink.mesh.normals.size());
   for(uint i=0;i<segment.pose.size();++i){const auto &a=scene.chainLink.mesh.vertices[i],&b=scene.chainLink.mesh.normals[i];
    segment.pose[i]=p[n]+(right*a.x()+up*a.y()+forwardAxis*a.z())*scale;
    segment.normals[i]=right*b.x()+up*b.y()+forwardAxis*b.z();
   }
  }
 }
 error.clear();return true;
}
} }
