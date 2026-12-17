/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/bathroom.h"
#include "engines/reevengi/hd/roomgeometry.h"
namespace Reevengi { namespace HD {
static SceneMesh bathroomCollision(const SceneMesh &base,const SceneMesh &auxiliary,uint32 mask){
 SceneMesh next=base;const uint first=next.vertices.size();
 for(const auto &vertex:auxiliary.vertices)next.vertices.push_back(vertex);
 for(auto face:auxiliary.triangles)if(collisionAttributeMatches(mask,face.collisionFlags)){
  for(uint k=0;k<3;++k)face.vertex[k]+=first;next.triangles.push_back(face);
 }
 return next;
}
bool loadBathroomAmbushRoom(Common::SeekableReadStream &file,const ArcIndex &archive,
 const SceneMesh &base,RoomGeometryScene &geometry,RoomCollisionScene &registry,
 BathroomAmbushRoom &room,Common::String &error){
 BathroomAmbushRoom next;
 for(uint mode=0;mode<2;++mode){
  const Common::String name=Common::String("room\\sbc\\st01\\r109\\r1092_")+(mode ? "em":"no");bool found=false;
  next.auxiliary[mode].reset(new SbcCollision());
  for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==name){
   Common::Array<byte> bytes;if(found || archive.entries()[i].type!=0x51fc779f || !archive.readEntry(file,i,bytes,error) || !decodeSbcCollision(bytes,*next.auxiliary[mode],error))return false;found=true;
  }
  if(!found){error="Original bathroom entry collision is absent";return false;}
  // Source enemy queries use0x100; player queries use0x200. The em
  // suffix excludes the enemy from this broad shell, retaining the player
  // barrier. Do not turn it into a shared, unfiltered doorway wall.
  next.enemyCollision[mode]=bathroomCollision(base,next.auxiliary[mode]->mesh,0x100);
 }
 if(next.auxiliary[0]->objectBounds.minimum!=next.auxiliary[1]->objectBounds.minimum ||
    next.auxiliary[0]->objectBounds.maximum!=next.auxiliary[1]->objectBounds.maximum){error="Bathroom collision swap changes its registered bounds";return false;}
 next.playerCollision=bathroomCollision(base,next.auxiliary[0]->mesh,0x200);
 const RoomGeometryObject *door=nullptr;for(const auto &object:geometry.objects)if(object.doorSource && object.door.model==80)door=&object;
 if(!door || door->doorMotions.size()<2 || door->doorMotions[1].frames!=60){error="Original bathroom opening motion is absent";return false;}
 RoomGeometryScene posed=geometry;
 for(float frame:{0.f,59.f})if(!poseRoomDoorGeometry(posed,80,1,frame,true,error))return false;
 // Original48deb0/4d43f0/4d4831: static bucket0, group3 for AEV2
 // mVal0. Stable owned SBC pointers keep the live C8 queries synchronized.
 CollisionStaticProxy proxy;proxy.identity=proxy.objectIdentity=0x10902;
 proxy.enabled=proxy.objectEnabled=true;proxy.groupMask=3;proxy.bucketMask=1;proxy.resource=next.auxiliary[0].get();
 if(!addCollisionProxy(registry.registry,proxy,0,next.proxy)){error="Bathroom collision registration failed";return false;}
 next.loaded=true;room=next;error.clear();return true;
}
bool setBathroomAmbushCollision(const BathroomAmbushRoom &room,RoomCollisionScene &registry,bool entering){
 if(!room.loaded || room.proxy>=registry.registry.proxies.size())return false;
 auto &proxy=registry.registry.proxies[room.proxy];
 if(proxy.identity!=0x10902 || !proxy.enabled || (proxy.resource!=room.auxiliary[0].get() && proxy.resource!=room.auxiliary[1].get()))return false;
 // Both original resources have identical registered bounds and geometry;
 // only the surface attributes change. The tree/handle remain valid.
 proxy.resource=room.auxiliary[entering ? 1:0].get();return true;
}
uint bathroomScreen(uint cut,bool drained){return drained && (cut==12 || cut==13) ? cut+4 : cut;}
bool configureBathroomDoors(Common::Array<RoomDoor> &doors,const Math::Vector3d &arrival,Common::String &error){
 //4a5c90 disables ADR1 on the corridor side and ADR3 on the bathroom
 // side. Their authored rectangles overlap; leaving both live selects the
 // earlier return ADR even while Chris is approaching from the corridor.
 if(doors.size()!=6 || doors[1].stage!=1 || doors[1].room!=9 || doors[3].stage!=1 || doors[3].room!=9){error="Original bathroom paired door profile differs";return false;}
 // The two real ADR arrivals identify the sides without a second saved
 // position/room authority. This also restores older saves in either half.
 const bool inside=(arrival-doors[3].destination).length()<(arrival-doors[1].destination).length();
 doors[1].enabled=inside;doors[3].enabled=!inside;error.clear();return true;
}
bool configureBathroomEvents(Common::Array<RoomEvent> &events,bool drained,Common::String &error){
 if(events.size()!=15 || events[5].type!=0 || events[5].number!=1 || events[5].areaType!=17 || events[8].type!=4 || events[8].number!=77 || events[8].areaType!=17){error="Original bathtub interaction profile differs";return false;}
 auto next=events;next[5].enabled=!drained;next[8].enabled=drained;events=next;error.clear();return true;
}
} }
