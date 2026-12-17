/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/debug.h"
#include "common/system.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::prepareKennethActors(Common::Array<StoryActor> &actors) {
 Common::File file;ArcIndex archive;StoryActor actor;actor.npc=5;
 if(!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/pl/pl05.arc"))) || !archive.load(file,_status))return false;
 // pl05 contains shared limbs plus alternate intact/damaged torso/head groups.
 // Use the damaged corpse variant, without drawing overlapping intact parts.
 Common::Array<uint> groups;groups.push_back(0);groups.push_back(2);
 if(!loadSceneActorModel(file,archive,"model\\pl\\pl05\\pl05",actor.model,_status,&groups))return false;
 for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path=="motion\\pl\\pl05\\pl05" && archive.entries()[i].type==0x76820d81){
  Common::Array<byte> bytes;if(!archive.readEntry(file,i,bytes,_status) || !decodeMotions(bytes,actor.motions,_status))return false;
 }
 if(actor.motions.size()!=1 || actor.motions[0].frames!=2){_status="Original Kenneth resting motion differs";return false;}
 // cRoom103/4a2650 creates actor0x105 using cb8b80/cb8b90. The
 // state selector681190(4,0,0,0) retains the model's sole resting clip0.
 actor.transform.position=Math::Vector3d(-1019.1000366210938f,391.1000061035156f,2.4000000953674316f);
 actor.transform.rotation=Math::Vector4d(sinf(-.35f/2),0,0,cosf(-.35f/2));
 if(!bindSceneActorRoot(actor.motions[0],0,actor.root) || !poseSceneActor(actor.model,actor.motions[0],0,actor.root,actor.transform,actor.pose,_status))return false;
 Common::Array<Math::Vector3d> local;
 if(!posePlayerWithNormals(actor.model.mesh,actor.model.bones,&actor.motions[0],0,local,actor.normals,_status))return false;
 for(auto &n:actor.normals){const float y=n.y(),z=n.z();n.y()=y*cosf(-.35f)-z*sinf(-.35f);n.z()=y*sinf(-.35f)+z*cosf(-.35f);}
 Common::Array<StoryActor> prepared;prepared.push_back(actor);actors=prepared;
 debug("HD Kenneth: pl05 damaged body, original resting clip/room transform; %u triangles",actor.model.mesh.triangles.size());return true;
}
bool ProbeEngine::kennethContact() const {
 if(_customRoom || _stage!=1 || _room!=3 || !_progress.campaign.get(1,3) || _events.size()<=14)return false;
 // Room callback2/event67 owns AEV14 before acquisition; the ordinary
 // examination AEV7 has the same original area after bank3/483 is set.
 const uint index=_progress.campaign.get(3,483) ? 7 : 14;
 RoomEvent area=_events[index];
 // Event67 completion enables AEV7; its archive default is disabled.
 if(index==7)area.enabled=true;
 return area.number==(_progress.campaign.get(3,483) ? 0U : 2U) && area.type==(_progress.campaign.get(3,483) ? 10U : 9U) && canReachEvent(area,_playerPosition,_playerYaw);
}
bool ProbeEngine::interactKenneth() {
 if(!kennethContact())return false;
 const bool collected=_progress.campaign.get(3,483);const GameMessage *message=findMessageById(_roomMessages,collected ? 0 : 5);Common::String film;
 if(!message || (!collected && !collectedFileText(1,film)) || !showMessage(message->text)){
  _notice="Cannot inspect Kenneth: "+_status;_noticeUntil=_system->getMillis()+5000;return true;
 }
 _pendingKennethFilm=!collected;return true;
}
bool ProbeEngine::completeKennethFilm() {
 if(!kennethContact() || _progress.campaign.get(3,483))return false;
 Common::String text;if(!collectedFileText(1,text) || !showMessage(text))return false;
 // Original event67 requests special file item201 with collected bit483;
 // files do not consume a normal weapon/herb inventory slot.
 _progress.campaign.set(3,483);_notice.clear();_noticeUntil=0;_bookRead=3;_fileReturnMode=0;_inventoryOpen=false;_examineOpen=false;
 if(_sound)_sound->pickup();debug("HD Kenneth: film file1 acquired, bank3/483; corpse remains");return true;
}
} }
