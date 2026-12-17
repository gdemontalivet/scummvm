/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/cabinitems.h"
#include <cmath>
namespace Reevengi { namespace HD {
static bool profile(const Common::Array<RoomEvent>&events,Common::String&e){
 if(events.size()!=13){e="Original Cabin item area count differs";return false;}
 for(uint index:{0U,6U,11U}){const auto&a=events[index];const uint bit=index==0?502:index==6?96:468;if(a.type!=4||(a.number&&a.number!=bit)||(a.areaType!=17&&a.areaType!=0x51)||a.polygon.size()!=4||a.floor!=(index==6?0:2)){e="Original Cabin item area differs";return false;}}
 return true;
}
bool bindCabinWorldItems(const Common::Array<RoomEvent>&events,Common::Array<RoomPickup>&out,Common::String&e){
 if(!profile(events,e))return false;Common::Array<RoomPickup> items;
 // Original4BD390's three481C40 requests. Relative placement follows4819E0.
 const uint ids[]={229,60,304},bits[]={502,96,468},areas[]={0,6,11},flags[]={4,0x18,0};
 const Math::Vector3d offsets[]={Math::Vector3d(-198.8000030517578f,181.40000915527344f,-176.1999969482422f),Math::Vector3d(0,38.79999923706055f,0),Math::Vector3d(13.90000057220459f,138.5f,-8)};
 for(uint i=0;i<3;++i){RoomPickup p;p.item=ids[i];p.quantity=1;p.collectedBit=bits[i];p.event=areas[i];p.sourceFlags=flags[i];p.position=offsets[i];p.yaw=i==2?-3.1415927410125732f:0;
  if(!(flags[i]&4)){p.position.y()+=events[p.event].floor*50.f;for(const auto&point:events[p.event].polygon)p.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);}
  items.push_back(p);
 }
 out=items;e.clear();return true;
}
bool configureCabinWorldItemAreas(Common::Array<RoomEvent>&events,const CampaignFlags&flags,Common::String&e){
 if(!profile(events,e))return false;const uint areas[]={0,6,11},bits[]={502,96,468},items[]={229,60,304},spawnFlags[]={4,0x18,0};
 for(uint i=0;i<3;++i){auto&a=events[areas[i]];a.enabled=!flags.get(3,bits[i]);a.areaType|=0x40;a.number=bits[i];a.value=spawnFlags[i];a.work[0]=(items[i]<<16)|1;a.work[1]=0;}
 // Source work2 is a 32-bit original identity. Native owned pickup descriptors
 // provide that lookup; never truncate a native pointer into the raw field.
 e.clear();return true;
}
bool cabinSpecialItemModel(uint item,Common::String&archive,Common::String&resource){
 struct Entry { uint item; const char *stem; bool numbered; };
 static const Entry entries[] = {
  {   8, "i007", true  }, {   9, "i007", true  },
  {  23, "i003", true  }, {  30, "i044", true  }, {  50, "i048", true  }, {  66, "i112", true  },
  {  94, "i093", true  }, {  95, "i093", true  }, { 111, "i098", true  }, { 119, "i120", true  },
  { 129, "i104", true  }, { 131, "i104", true  }, { 132, "i104", true  },
  { 205, "f02",  false }, { 206, "f27",  false }, { 207, "f01",  false }, { 208, "f03",  false },
  { 209, "f07",  false }, { 210, "f05",  false }, { 211, "f05",  false }, { 212, "f05",  false },
  { 213, "f05",  false }, { 214, "f24",  false }, { 215, "f09",  false },
  { 216, "f26",  false }, { 217, "f10",  false }, { 218, "f17",  false }, { 219, "f17",  false },
  { 220, "f17",  false }, { 221, "f17",  false }, { 222, "f17",  false }, { 223, "f18",  false },
  { 224, "f18",  false }, { 225, "f17",  false },
  { 226, "f18",  false }, { 227, "f19",  false }, { 228, "f03",  false }, { 229, "f20",  false },
  { 300, "m01",  false }, { 303, "m03",  false }, { 304, "m04",  false }, { 305, "m05",  false },
  { 307, "m07",  false }, { 308, "m08",  false }, { 309, "m09",  false }
 };
 for (const auto &e : entries) {
  if (e.item != item) continue;
  if (e.numbered) {
   archive = Common::String::format("nativePC/arc/model/item/%sp.arc", e.stem);
   resource = Common::String::format("model\\item\\%s\\%sp", e.stem, e.stem);
  } else {
   archive = Common::String::format("nativePC/arc/model/item/%s.arc", e.stem);
   resource = Common::String::format("model\\item\\%s\\%s", e.stem, e.stem);
  }
  return true;
 }
 return false;
}
bool canReachWorldPickup(uint stage,uint room,const RoomEvent&event,const Math::Vector3d&position,float yaw){
 const bool strict=(stage==3&&room==0x14)||(stage==4&&room==6);
 if(!strict&&(event.areaType!=0x51||event.polygon.size()!=4))return canReachEvent(event,position,yaw);
 if(!event.enabled||event.areaType!=0x51||event.polygon.size()!=4||!std::isfinite(yaw))return false;
 // Original47FE80 ->46C060 uses C228B8=55, then46BB80 tests the
 // projected point. The prototype's35-unit nearest-edge reach strands the
 // Crank behind the platform edge. Do not move the item or grant it remotely.
 const Math::Vector3d point=position+Math::Vector3d(sinf(yaw)*55,0,cosf(yaw)*55);
 const int band=int(point.y()*.02f+.125f);
 if(event.height&&(band<event.floor||band>=event.floor+int(event.height)))return false;
 //4819E0 ORs40 into the area flags:47FE80 chooses46BC80, testing
 // the actual root-to-forward segment, rather than a nearest-edge radius.
 if(insidePolygon(event.polygon,point.x(),point.z())||insidePolygon(event.polygon,position.x(),position.z()))return true;
 const Math::Vector2d a(point.x(),point.z()),b(position.x(),position.z());
 const auto cross=[](const Math::Vector2d&u,const Math::Vector2d&v){return u.getX()*v.getY()-u.getY()*v.getX();};
 const auto direction=b-a;
 for(uint i=0;i<4;++i){const auto c=event.polygon[i],d=event.polygon[(i+1)%4];const auto edge=d-c;const float determinant=cross(direction,edge);
  if(fabsf(determinant)<1e-8f)continue;
  const float t=cross(c-a,edge)/determinant,u=cross(c-a,direction)/determinant;
  if(t>=0&&t<=1&&u>=0&&u<=1)return true;
 }
 return false;
}
} }
