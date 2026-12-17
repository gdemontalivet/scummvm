/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/map.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
Common::Rect MapViewTransform::rectangle(const Common::Rect &r) const {
 return Common::Rect(int(floorf(offsetX+r.left*scale+.5f)),int(floorf(offsetY+r.top*scale+.5f)),
  int(floorf(offsetX+r.right*scale+.5f)),int(floorf(offsetY+r.bottom*scale+.5f)));
}
bool fitMapView(const Common::Rect &bounds,const Common::Rect &viewport,MapViewTransform &transform){
 if(bounds.isEmpty() || viewport.isEmpty())return false;
 MapViewTransform next;next.scale=MIN(float(viewport.width())/bounds.width(),float(viewport.height())/bounds.height());
 next.offsetX=viewport.left+(viewport.width()-bounds.width()*next.scale)*.5f-bounds.left*next.scale;
 next.offsetY=viewport.top+(viewport.height()-bounds.height()*next.scale)*.5f-bounds.top*next.scale;
 transform=next;return true;
}
Common::Rect MapRoom::bounds() const {
 // Original 5552a0 scales HQ room widths/heights before the common UI fit.
 return Common::Rect(x,y,x+int(source.width()*.9375f),y+int(source.height()*.8035f));
}
Math::Vector2d MapRoom::position(const Math::Vector3d &world) const {
 float wx=world.x(),wz=world.z();
 // Source 555060: the two special areas have a rotated world coordinate basis.
 if(stage==4 && (room==1 || room==2)){wx=world.z()-world.x()*4.371138828673793e-8f;wz=world.z()*72.f-world.x();}
 return Math::Vector2d(x+originX-int(wx*scaleX*-.015f),y-originY-int(wz*scaleY*-.015f));
}
const MapRoom *MapData::get(uint stage,uint room) const { for(const auto &r:rooms)if(r.stage==stage && r.room==room)return &r;return nullptr; }
uint32 MapData::aliasRoom(uint32 code,bool logical,const CampaignFlags&flags,const MapRoomContext&context,bool player,float height)const{
 const auto exploredCode=[&](uint32 target){const auto*r=get(target>>8,target&255);return r&&flags.get(5,r->flag);};
 if(logical){
  for(const auto&a:joinedAliases)if((code==a.first||code==a.second)&&exploredCode(a.to))return a.to;
  const uint32 current=(context.stage<<8)+context.room;
  for(const auto&a:contextAliases)if(code==a.from&&current==a.context)return a.to;
  for(const auto&a:pairAliases)if(code==a.from&&exploredCode(a.to))return a.to;
 }
 if(!player)return 0xffffffffU;
 for(const auto &entry:heightRooms)if(entry.room==code && height>=entry.minimum){
  uint target=entry.target;
  if((code==0x104 || code==0x221) && flags.get(5,34))target=0x122;
  return target;
 }
 return 0xffffffffU;
}
const MapRoom *MapData::locate(uint stage,uint room,float height,const CampaignFlags&flags,const MapRoomContext*context)const{
 const MapRoomContext empty;const auto&state=context?*context:empty;uint32 code=(stage<<8)+room;
 if(state.bound&&state.physicalStage==stage&&state.physicalRoom==room){
  code=(state.stage<<8)+state.room;const uint32 upper=aliasRoom(code,false,flags,state,true,height);if(upper!=0xffffffffU)code=upper;
 }else{
  const uint32 first=aliasRoom(code,true,flags,state,true,height);
  if(first!=0xffffffffU){code=first;const uint32 second=aliasRoom(code,false,flags,state,true,height);if(second!=0xffffffffU)code=second;}
 }
 return get(code>>8,code&255);
}
void MapData::visit(CampaignFlags&flags,uint stage,uint room,float height,MapRoomContext*context,bool entering)const{
 auto state=context?*context:MapRoomContext();if(entering)state.bound=false;
 const auto*r=locate(stage,room,height,flags,&state);
 if(r&&r->drawable()){
  //Retain the native UI's existing visited/visible publication. Alias and
  //explicit layout-refresh operations use the original bank5 decisions.
  flags.set(5,r->flag);flags.set(7,r->flag);
  if(context){context->stage=r->stage;context->room=r->room;context->physicalStage=stage;context->physicalRoom=room;context->bound=true;}
 }
}
bool MapData::refreshRoomLayout(CampaignFlags&flags,uint stage,uint room,MapRoomContext&context,bool&changed)const{
 if(!aliasesBound)return false;
 for(const auto&a:pairAliases)if(a.from==(stage<<8)+room){
  const auto*old=get(a.from>>8,a.from&255);const auto*next=get(a.to>>8,a.to&255);if(!old||!next)return false;
  auto result=flags;
  if(!result.set(5,old->flag,false)||!result.set(5,next->flag)||!result.set(5,old->flag,false)||!result.set(5,next->flag))return false;
  flags=result;context.stage=next->stage;context.room=next->room;context.physicalStage=stage;context.physicalRoom=room;context.bound=true;changed=true;return true;
 }
 changed=false;return true;
}
bool MapData::explored(const CampaignFlags &flags,const MapRoom &room) const{return flags.get(5,room.flag);}
bool MapData::visible(const CampaignFlags&flags,const MapRoom&room)const{
 if(!room.drawable()||(!explored(flags,room)&&!flags.get(7,room.flag)))return false;
 //Acquired maps may retain bank7 for BOTH layouts. Use the same original
 //logical replacement decision as4F5740, rather than painting the old closed
 //outline over its opened replacement or changing unrelated acquisition bits.
 const uint32 code=(room.stage<<8)+room.room;
 const auto replaced=[&](uint32 target){const auto*r=get(target>>8,target&255);return r&&flags.get(5,r->flag);};
 for(const auto&a:joinedAliases)if((code==a.first||code==a.second)&&replaced(a.to))return false;
 for(const auto&a:pairAliases)if(code==a.from&&replaced(a.to))return false;
 return true;
}
bool MapData::revealMansionFirstFloor(CampaignFlags &flags) const {
 CampaignFlags next=flags;uint count=0;
 for(const auto &room:rooms)if(room.acquisitionMask&1){if(!next.set(7,room.flag))return false;++count;}
 if(!count)return false;
 // Source555a50 keeps explored combined outlines instead of drawing both
 // the joined stair/corridor record and its component rooms on top.
 static const uint replacements[][3]={{0x11e,0x10f,0},{0x121,0x117,0},{0x122,0x103,0x104},{0x123,0x109,0x113},{0x124,0x111,0x11d}};
 for(const auto &replacement:replacements){const auto *joined=get(replacement[0]>>8,replacement[0]&255);if(!joined || !next.get(5,joined->flag))continue;
  next.set(7,joined->flag);for(uint i=1;i<3 && replacement[i];++i){const auto *part=get(replacement[i]>>8,replacement[i]&255);if(part){next.set(5,part->flag,false);next.set(7,part->flag,false);}}
 }
 flags=next;return true;
}
bool MapData::revealMansionSecondFloor(CampaignFlags &flags) const {
 // 544f2c subtracts300 from item302;555a50 reveals exact mask bit2.
 CampaignFlags next=flags;uint count=0;
 for(const auto &room:rooms)if(room.acquisitionMask&4){if(!next.set(7,room.flag))return false;++count;}
 if(!count)return false;flags=next;return true;
}
bool MapData::revealCourtyard(CampaignFlags &flags) const {
 // Original544f2c: Cabin map304 minus300 selects acquisition bit4.
 // Reveal the CC8E00 table records without inventing room visits.
 CampaignFlags next=flags;uint count=0;
 for(const auto &room:rooms)if(room.acquisitionMask&16){if(!next.set(7,room.flag))return false;++count;}
 if(!count)return false;flags=next;return true;
}
bool MapData::revealMapItem(uint item, CampaignFlags &flags) const {
 if(item<300 || item>309)return false;
 if(item==300)return revealMansionFirstFloor(flags);
 const uint32 mask=1U<<(item-300);
 CampaignFlags next=flags;uint count=0;
 for(const auto &room:rooms)if(room.acquisitionMask&mask){if(!next.set(7,room.flag))return false;++count;}
 if(!count)return false;flags=next;return true;
}
const char *mapRegionName(uint region){static const char *names[]={"Mansion","Courtyard","Residence","Altar","Laboratory"};return region<5 ? names[region] : "Unknown area";}
const char *mapFloorName(uint floor){static const char *names[]={"3F","2F","1F","B1","B2","B3","B4"};return floor<7 ? names[floor] : "?";}
bool decodeMapData(const Common::Array<byte> &image,MapData &data,Common::String &error){
 error="Original map layout tables are invalid";
 if(image.size()<64 || image.size()>32*1024*1024 || READ_LE_UINT16(image.data())!=0x5a4d)return false;
 const uint32 pe=READ_LE_UINT32(image.data()+60);
 if(uint64(pe)+24>image.size() || READ_LE_UINT32(image.data()+pe)!=0x4550 || READ_LE_UINT16(image.data()+pe+4)!=0x14c)return false;
 const uint count=READ_LE_UINT16(image.data()+pe+6),optional=READ_LE_UINT16(image.data()+pe+20);const uint64 sections=uint64(pe)+24+optional;
 if(!count || count>16 || optional<60 || sections+count*40>image.size() || READ_LE_UINT16(image.data()+pe+24)!=0x10b || READ_LE_UINT32(image.data()+pe+52)!=0x400000)return false;
 const auto at=[&](uint32 va,uint32 length)->const byte *{
  const byte *found=nullptr;
  for(uint i=0;i<count;++i){const byte *s=image.data()+sections+i*40;const uint32 rva=READ_LE_UINT32(s+12),size=READ_LE_UINT32(s+16),raw=READ_LE_UINT32(s+20);
   if(uint64(raw)+size>image.size() || (size && raw<sections+count*40))return nullptr;
   if(va>=0x400000 && rva<=va-0x400000 && uint64(rva)+size>=uint64(va-0x400000)+length){if(found)return nullptr;found=image.data()+raw+(va-0x400000-rva);}
  }return found;
 };
 const byte *counts=at(0xc30560,28),*table=at(0xcc8e00,154*96),*stages=at(0xc3cf90,35*4);if(!counts || !table || !stages)return false;
 const uint expected[]={0,0,37,35,32,25,25};for(uint i=0;i<7;++i)if(READ_LE_UINT32(counts+i*4)!=expected[i])return false;
 MapData next;for(uint i=0;i<35;++i){next.stages[i]=READ_LE_UINT32(stages+i*4);if(next.stages[i]>5)return false;}uint index=0;
 for(uint stage=1;stage<=5;++stage)for(uint room=0;room<expected[stage+1];++room,++index){
  const byte *p=table+index*96;MapRoom r;r.stage=stage;r.room=room;r.flag=index;
  r.x=READ_LE_INT32(p);r.y=READ_LE_INT32(p+4);r.originX=READ_LE_INT32(p+8);r.originY=READ_LE_INT32(p+12);r.scaleX=READ_LE_FLOAT32(p+16);r.scaleY=READ_LE_FLOAT32(p+20);
  r.acquisitionMask=READ_LE_UINT32(p+64);r.region=READ_LE_UINT32(p+24);r.floor=READ_LE_UINT32(p+28);r.atlas=READ_LE_UINT32(p+72);
  const uint u=READ_LE_UINT32(p+80),v=READ_LE_UINT32(p+84),w=READ_LE_UINT32(p+88),h=READ_LE_UINT32(p+92);
  if(r.region>5 || r.floor>6 || r.atlas>1 || (r.atlas && stage!=3) || u>1024 || v>1024 || w>1024-u || h>1024-v ||
     r.x<0 || r.x>1200 || r.y<0 || r.y>1000 || r.originX<-1500 || r.originX>1500 || r.originY<-1500 || r.originY>1500 ||
     !(r.scaleX>=0 && r.scaleX<=32) || !(r.scaleY>=0 && r.scaleY<=32))return false;
  r.source=Common::Rect(u,v,u+w,v+h);next.rooms.push_back(r);
 }
 if(index!=154)return false;
 const byte *pairs=at(0xc30820,9*8),*contexts=at(0xc30580,10*12),*joined=at(0xc30868,3*12);if(!pairs||!contexts||!joined)return false;
 const auto validCode=[&](uint32 code){return next.get(code>>8,code&255)!=nullptr;};
 for(uint i=0;i<9;++i){MapData::PairAlias a;a.from=READ_LE_UINT32(pairs+i*8);a.to=READ_LE_UINT32(pairs+i*8+4);if(!validCode(a.from)||!validCode(a.to))return false;next.pairAliases.push_back(a);}
 for(uint i=0;i<10;++i){MapData::ContextAlias a;a.from=READ_LE_UINT32(contexts+i*12);a.context=READ_LE_UINT32(contexts+i*12+4);a.to=READ_LE_UINT32(contexts+i*12+8);if(!validCode(a.from)||!validCode(a.context)||!validCode(a.to))return false;next.contextAliases.push_back(a);}
 for(uint i=0;i<3;++i){MapData::JoinedAlias a;a.first=READ_LE_UINT32(joined+i*12);a.second=READ_LE_UINT32(joined+i*12+4);a.to=READ_LE_UINT32(joined+i*12+8);if(!validCode(a.first)||!validCode(a.second)||!validCode(a.to))return false;next.joinedAliases.push_back(a);}
 next.aliasesBound=true;
 const byte *heights=at(0xc306d8,27*12);if(!heights)return false;
 for(uint i=0;i<27;++i){const byte *p=heights+i*12;const uint room=READ_LE_UINT32(p),count=READ_LE_UINT32(p+4);if(!next.get(room>>8,room&255) || !count || count>3)return false;
  const byte *choices=at(READ_LE_UINT32(p+8),count*8);if(!choices)return false;
  for(uint j=0;j<count;++j){MapData::HeightRoom entry;entry.room=room;entry.minimum=READ_LE_FLOAT32(choices+j*8);entry.target=READ_LE_UINT32(choices+j*8+4);
   if(!(entry.minimum>=-10000 && entry.minimum<=10000) || !next.get(entry.target>>8,entry.target&255))return false;next.heightRooms.push_back(entry);
  }
 }
 data=next;error.clear();return true;
}
} }
