/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
bool decodeOutsideCameraRegions(const Common::Array<byte> &data,uint stage,uint room,uint cameras,
 Common::Array<CameraRegion> &regions,Common::String &error){
 if(stage==5 && room==3){
  Common::Array<CameraRegion> next;
  if(cameras!=13 || !decodeCameraRegions(data,cameras,next,error) || next.size()!=9 || next[8].cut!=8 || !next[8].enabled){error="Unexpected r503 missing-backdrop profile";return false;}
  // The installation contains r50300..07 only. Camera8 has no baked
  // background; its live scene rendering is still unimplemented. Retain the
  // previous valid view in that zone rather than substitute another image.
  next[8].enabled=false;regions=next;error.clear();return true;
 }
 if(stage!=3 || room!=0x19)return decodeCameraRegions(data,cameras,regions,error);
 // Installed r319 exports 21 CCH regions but only 20 CCI cameras. Its
 // final region references nonexistent camera21. Do not invent a projection
 // or make the whole room inaccessible: retain the 20 real regions and hold
 // the last valid view in that one unsupported zone.
 Common::Array<CameraRegion> next;
 if(cameras!=20 || !decodeCameraRegions(data,22,next,error) || next.size()!=21 ||
    next[20].cut!=21 || !next[20].enabled){error="Unexpected r319 unbound-camera profile";return false;}
 for(uint i=0;i<20;++i)if(next[i].cut>=cameras){error="Unexpected r319 camera reference";return false;}
 next[20].enabled=false;regions=next;error.clear();return true;
}
// Ordinary Chris supplies recovered from the owned executable's room initializers.
// 481c40/481cb0 and masked 481e10/481e50/481e80 feed 4819e0;
// bit4 selects absolute placement, otherwise 481f70 adds the AEV center.
// This table does not infer quest rewards or scripted encounter completion.
bool bindOutsidePickups(uint stage,uint room,const Common::Array<RoomEvent> &events,
        Common::Array<RoomPickup> &pickups,Common::String &error,uint difficulty) {
 struct Profile {uint stage,room,count,event,number,area,item,quantity,bit,mask,flags;float x,y,z,yaw;};
 static const Profile profiles[]={
  // r304: original room initializer/shared body.
  {3,4,4,3,0,1,35,1,166,51,1,0.0f,0.0f,0.0f,0.0f},
  // r307: original room initializer/shared body.
  {3,7,8,2,0,17,68,3,125,55,0,-63.29999923706055f,110.0f,42.5f,0.0f},
  {3,7,8,4,0,17,34,1,116,55,0,-11.40000057220459f,31.80000114440918f,7.700000286102295f,0.0f},
  {3,7,8,6,0,17,36,1,126,49,1,25.899999618530273f,0.0f,0.0f,-0.8726646304130554f},
  // r30b: original room initializer/shared body.
  {3,11,9,1,0,17,18,6,168,51,0,-22.0f,122.0f,-26.0f,0.0f},
  {3,11,9,1,0,17,17,15,168,52,24,-13.0f,122.0f,-26.0f,0.0f},
  // r30d: original room initializer/shared body.
  {3,13,7,4,0,1,36,1,163,51,5,57.0f,20.0f,1822.8978271484375f,0.0f},
  {3,13,7,5,0,1,36,1,164,55,5,87.63714599609375f,14.0f,1743.5982666015625f,0.0f},
  {3,13,7,6,0,1,34,1,165,49,5,-10.450965881347656f,18.0f,1821.085693359375f,0.0f},
  // r313: original room initializer/shared body.
  {3,19,4,1,0,1,34,1,222,49,1,0.0f,0.0f,0.0f,0.0f},
  {3,19,4,2,0,1,34,1,223,49,1,0.0f,0.0f,0.0f,0.0f},
  // r317: original room initializer/shared body.
  {3,23,10,7,0,1,34,1,259,55,1,0.0f,0.0f,0.0f,0.0f},
  {3,23,10,8,0,1,34,1,261,52,1,0.0f,0.0f,0.0f,0.0f},
  {3,23,10,9,0,1,35,1,260,51,1,0.0f,0.0f,0.0f,0.0f},
  // r318: original room initializer/shared body.
  {3,24,12,9,0,1,25,6,376,51,25,0.0f,0.0f,0.0f,0.0f},
  {3,24,12,10,0,1,17,15,375,55,29,2127.492431640625f,453.0f,-86.52172088623047f,0.0f},
  // r319: original room initializer/shared body.
  {3,25,16,13,0,1,34,1,402,55,1,0.0f,0.0f,0.0f,0.0f},
  {3,25,16,14,0,1,36,1,403,55,1,0.0f,0.0f,0.0f,0.0f},
  {3,25,16,9,0,17,112,1,404,49,8,0.0f,60.0f,0.0f,0.0f},
  // r400: original room initializer/shared body.
  {4,0,10,2,0,17,36,1,225,51,0,21.80000114440918f,45.0f,0.0f,0.0f},
  {4,0,10,3,0,17,36,1,226,55,0,21.80000114440918f,45.0f,0.0f,0.0f},
  {4,0,10,4,0,17,36,1,227,51,0,21.80000114440918f,45.0f,0.0f,0.0f},
  // r401: original room initializer/shared body.
  {4,1,7,3,0,17,17,15,256,51,24,3.799999952316284f,89.70000457763672f,5.0f,0.0f},
  {4,1,7,6,0,17,17,15,257,49,24,20.0f,76.5999984741211f,31.700000762939453f,0.0f},
  // r403: original room initializer/shared body.
  {4,3,8,0,0,17,68,3,229,55,16,-30.0f,100.0f,0.0f,0.0f},
  {4,3,8,5,0,1,33,1,230,49,17,0.0f,0.0f,0.0f,0.0f},
  // r404: original room initializer/shared body.
  {4,4,24,11,0,1,34,1,231,55,1,0.0f,0.0f,0.0f,0.0f},
  {4,4,24,12,0,17,34,1,232,51,1,0.0f,0.0f,0.0f,0.0f},
  {4,4,24,14,0,17,18,6,234,51,16,0.0f,90.0f,0.0f,0.0f},
  // r408: original room initializer/shared body.
  {4,8,12,8,0,1,35,1,380,49,1,0.0f,0.0f,0.0f,0.0f},
  {4,8,12,9,0,1,35,1,379,55,1,0.0f,0.0f,0.0f,0.0f},
  {4,8,12,5,0,17,17,15,381,55,16,18.838001251220703f,74.80000305175781f,-22.927000045776367f,0.0f},
  // r40a: original room initializer/shared body.
  {4,10,12,11,0,17,68,3,170,49,24,0.0f,69.5f,-14.0f,0.0f},
  // r40d: original room initializer/shared body.
  {4,13,14,4,0,1,34,1,389,55,1,0.0f,0.0f,0.0f,0.0f},
  {4,13,14,5,0,17,25,6,390,51,8,0.0f,44.0f,0.0f,0.0f},
  // r410: original room initializer/shared body.
  {4,16,7,4,25,1,25,6,359,52,9,0.0f,0.0f,0.0f,0.0f},
  {4,16,7,3,18,17,18,6,358,50,16,0.0f,0.0f,0.0f,0.0f},
  // r502: original room initializer/shared body.
  {5,2,3,2,0,1,68,3,258,55,25,0.0f,0.0f,0.0f,0.0f},
  // r503: original room initializer/shared body.
  {5,3,8,1,0,17,34,1,395,55,1,0.0f,0.0f,0.0f,0.0f},
  {5,3,8,4,0,1,34,1,396,51,1,0.0f,0.0f,0.0f,0.0f},
  {5,3,8,5,0,1,34,1,397,49,1,0.0f,0.0f,0.0f,0.0f},
  // r504: original room initializer/shared body.
  {5,4,17,9,0,17,33,1,117,51,16,0.0f,78.0999984741211f,1.0f,0.0f},
  {5,4,17,12,0,17,18,6,408,51,0,0.0f,120.0f,1.0f,0.0f},
  // r506: original room initializer/shared body.
  {5,6,14,1,0,17,25,6,172,51,24,0.0f,0.0f,0.0f,0.0f},
  // r50a: original room initializer/shared body.
  {5,10,16,1,0,17,68,3,173,49,16,15.199999809265137f,47.0f,-6.0f,0.0f},
  {5,10,16,2,0,17,25,6,174,51,24,0.0f,85.0f,0.0f,0.0f},
  {5,10,16,2,0,17,17,15,174,52,24,0.0f,85.0f,0.0f,0.0f},
  // r512: original room initializer/shared body.
  {5,18,4,0,0,1,18,6,252,55,17,0.0f,0.0f,0.0f,0.0f},
  // r514: original room initializer/shared body.
  {5,20,2,0,0,17,18,6,410,49,0,0.0f,0.0f,0.0f,0.0f},
  {5,20,2,1,0,17,18,6,411,51,0,0.0f,0.0f,0.0f,0.0f},
 };
 if(difficulty>3){error="Unknown outside-area supply difficulty";return false;}
 Common::Array<RoomPickup> next;
 for(const auto &p:profiles){
  if(stage!=p.stage || room!=p.room)continue;
  // Validate even a difficulty-excluded binding against the installed original.
  if(events.size()!=p.count || p.event>=events.size() || !events[p.event].enabled ||
     events[p.event].type!=4 || events[p.event].number!=p.number ||
     events[p.event].areaType!=p.area || events[p.event].polygon.size()!=4){
   error="Outside-area supply region differs from its original initializer";return false;
  }
  if(!originalPickupAllowed(p.mask,difficulty))continue;
  for(const auto &other:next)if(other.event==p.event || other.collectedBit==p.bit){error="Conflicting outside-area supply alternatives";return false;}
  RoomPickup item;item.item=p.item;item.quantity=p.quantity;item.collectedBit=p.bit;item.event=p.event;
  item.sourceMask=p.mask;item.sourceFlags=p.flags;item.position=Math::Vector3d(p.x,p.y,p.z);item.yaw=p.yaw;
  if(!(p.flags&4)){item.position.y()+=events[p.event].floor*50.f;
   for(const auto &point:events[p.event].polygon)item.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);
  }
  next.push_back(item);
 }
 pickups=next;error.clear();return true;
}
} }
