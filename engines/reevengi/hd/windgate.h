/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_WINDGATE_H
#define REEVENGI_HD_WINDGATE_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/forestweather.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/enemy.h"
namespace Reevengi { namespace HD {
// Native/source indices0/1 are blue/red: IDO040 at the lower switch,
// IDO039 at the upper switch. Camera10/9 must see those same actors.
// Native/source indices2/3 are their corresponding guard dogs.
// Slower native interaction pacing requested for the timing puzzle. Apply the
// same rate to free rotation and the accepted stop; dog/event clocks stay30Hz.
inline float windGateDegreesPerUnit(int speed) { return MAX(1,speed/10)/3.f; }
struct WindGateScene {
 Common::SharedPtr<ForestWeather> weather;float weatherFrame=0;
 bool loaded=false,stopped[2]={false,false};
 SceneActorModel models[4];Common::Array<Math::Vector3d> pose[4],normals[4];
 float yaw[4]={0,0,0,float(M_PI/2)},clock=0,frame=0,start=0,target=0,wait=0;
 uint dialog=0,action=0,phase=0,returnCut=0,direction[2]={0,0};
 struct Wind { int speed=100,target=100,step=0,countdown=0; } wind[2];
 // Wind variation is a presentation clock, isolated from combat RNG.
 CampaignRandom random;
};
Math::Vector3d windGateOrigin(uint slot);
struct RoomGeometryScene;struct RoomDiffuseLighting;
bool prepareWindGateLighting(const RoomGeometryScene &,uint cut,uint slot,RoomDiffuseLighting &,Common::String &error);
bool loadWindGate(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &progress,WindGateScene &scene,Common::String &error);
} }
#endif
