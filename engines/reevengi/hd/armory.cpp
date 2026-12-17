/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/armory.h"
namespace Reevengi { namespace HD {
uint armoryPushResult(uint mask,uint knight){
 if(mask>15 || knight>3)return mask;
 // 617270/617960/617d10/618220: linked knights, not a fixed order code.
 return knight==0 ? 1:knight==1 ? mask|3:knight==2 ? (mask&~3U)|4:(mask&~5U)|8;
}
Math::Vector3d armoryKnightPosition(uint i,bool in){
 static const float p[4][3]={{-79.26799774f,113.15100098f,167.75100708f},{184.44700623f,-200,-256.5f},{176.18901062f,113.11000061f,173.13900757f},{-79.26799774f,-200.02500916f,-260.0249939f}};
 return i<4 ? Math::Vector3d(p[i][0],0,p[i][in ? 2:1]):Math::Vector3d();
}
ShelfBody armoryKnightBody(uint i){
 ShelfBody b;static const float p[4][6]={{-.3f,112.15599823f,.04399999976f,57.92499924f,38.90000153f,106.16400146f},{-.4f,106.62999725f,-1.7f,59.09249878f,39,106.16400146f},{1.2f,116.60600281f,-4.8f,59.09249878f,39,116.60600281f},{-1.1f,116.60600281f,2,57.92499924f,37.20000076f,116.60600281f}};
 if(i<4){b.center=Math::Vector3d(p[i][0],p[i][1],p[i][2]);b.halfX=p[i][3];b.halfZ=p[i][4];b.halfY=p[i][5];}return b;
}
uint armoryKnightContact(uint i,const Math::Vector3d &position,const Math::Vector3d &feet,float yaw){
 if(i>3 || fabsf(feet.y()-position.y())>10)return 0;const auto b=armoryKnightBody(i);const auto relative=feet-position-b.center;const float sign=i==0 || i==2 ? 1.f:-1.f;
 if(fabsf(relative.x())>b.halfX-10 || relative.z()*sign> -b.halfZ || relative.z()*sign< -b.halfZ-34 || cosf(yaw)*sign<.707f)return 0;
 return sign>0 ? 4:2;
}
bool configureArmoryEvents(Common::Array<RoomEvent> &events,uint mask,bool solved,bool collected,bool gas,Common::String &error){
 if(events.size()!=18 || events[0].type!=10 || events[1].type || events[1].number!=5 || events[6].type!=4 || events[6].number!=103 || events[17].type || events[17].number!=6){error="Original armory interaction profile differs";return false;}
 const uint knight[]={1,3,0,2};auto next=events;next[0].enabled=!solved;next[1].enabled=!solved && !gas;next[6].enabled=false;next[7].enabled=solved && collected;next[17].enabled=solved && !collected;
 for(uint i=0;i<4;++i){next[2+i].enabled=!solved && !gas && !(mask&(1U<<knight[i]));next[8+i].enabled=!solved && !(mask&(1U<<knight[i]));next[12+i].enabled=solved || (mask&(1U<<knight[i]));}
 events=next;error.clear();return true;
}
bool poseArmory(ArmoryScene &s,Common::String &error){
 for(uint i=0;i<4;++i)if(!posePlayerWithNormals(s.knights[i].mesh,s.knights[i].bones,&s.motions[i][0],s.frames[i],s.pose[i],s.normals[i],error))return false;
 return true;
}
bool loadArmory(Common::SeekableReadStream &file,const ArcIndex &archive,uint stage,uint room,const ProgressState &p,ArmoryScene &scene,Common::String &error){
 ArmoryScene next;if(stage!=2 || room!=5){scene=next;return true;}
 for(uint i=0;i<4;++i){const auto model=Common::String::format("model\\ido\\ido%03u\\ido%03u",20+i,20+i);if(!loadSceneActorModel(file,archive,model,next.knights[i],error))return false;
  for(uint j=0;j<archive.entries().size();++j)if(archive.entries()[j].path==Common::String::format("motion\\ido\\ido%03u",20+i) && archive.entries()[j].type==0x76820d81){Common::Array<byte> b;if(!archive.readEntry(file,j,b,error) || !decodeMotions(b,next.motions[i],error))return false;}
  if(next.motions[i].size()!=1 || next.motions[i][0].frames!=30){error="Original armory knight motion differs";return false;}
 }
 if(!loadSceneActorModel(file,archive,"model\\ido\\ido024\\ido024",next.grate,error))return false;
 RoomPickup tilt;tilt.pitch=.05235987901687622f;for(auto v:next.grate.mesh.vertices)next.gratePose.push_back(rotatePickupLocal(tilt,v));for(auto n:next.grate.mesh.normals)next.grateNormals.push_back(rotatePickupLocal(tilt,n));
 next.loaded=true;next.solved=p.campaign.get(1,134);next.mask=next.solved ? 15:0;next.action=next.solved ? 0:1;
 for(uint i=0;i<4;++i)next.positions[i]=next.targets[i]=armoryKnightPosition(i,true);
 if(next.solved)next.gratePosition.y()=151.41999817f;
 if(!poseArmory(next,error))return false;scene=next;return true;
}
bool buildArmoryCollision(const ArmoryScene &s,SceneMesh &collision){
 if(!s.loaded || s.baseCollision.vertices.empty())return false;auto next=s.baseCollision;
 for(uint i=0;i<4;++i){const auto b=armoryKnightBody(i);const auto center=s.positions[i]+b.center;const uint first=next.vertices.size();
  for(uint y=0;y<2;++y)for(uint c=0;c<4;++c)next.vertices.push_back(center+Math::Vector3d(c==0 || c==3 ? -b.halfX:b.halfX,y ? b.halfY:-b.halfY,c<2 ? -b.halfZ:b.halfZ));
  for(uint edge=0;edge<4;++edge)for(uint half=0;half<2;++half){SceneTriangle face;const uint a=edge,c=(edge+1)%4;face.vertex[0]=first+a;face.vertex[1]=first+(half ? c+4:c);face.vertex[2]=first+(half ? a+4:c+4);const auto v=next.vertices[first+c]-next.vertices[first+a];face.surfaceNormal=Math::Vector3d(v.z(),0,-v.x());face.surfaceNormal.normalize();face.collisionFlags=0x40008000;next.triangles.push_back(face);}
 }
 collision=next;return true;
}
int jewelryBoxFace(float pitch,float yaw){
 if(!(fabsf(pitch)<1000 && fabsf(yaw)<1000))return -1;
 const float front=cosf(pitch)*cosf(yaw),side=-sinf(yaw);
 if(front>.9f)return 0;if(front<-.9f)return 1;if(side<-.8f)return 2;if(side>.8f)return 3;
 return sinf(pitch)*cosf(yaw)>.8f ? -2:-1;
}
bool openJewelryBox(ProgressState &p,uint slot,uint buttons){
 if(buttons!=3 || slot>=p.inventory.capacity || p.inventory.slots[slot].item!=103 || p.inventory.slots[slot].quantity!=1)return false;
 auto next=p;next.inventory.slots[slot]=InventorySlot();next.inventory.slots[slot].item=125;next.inventory.slots[slot].quantity=1;if(!next.inventory.valid())return false;p=next;return true;
}
} }
