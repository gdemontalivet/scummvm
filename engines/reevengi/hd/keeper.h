/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef REEVENGI_HD_KEEPER_H
#define REEVENGI_HD_KEEPER_H
#include "engines/reevengi/hd/scene.h"
#include "engines/reevengi/hd/gameplay.h"
#include "engines/reevengi/hd/room.h"
namespace Reevengi { namespace HD {
// Event101 (0x60aa00). The host owns camera completion, model/actor allocation
// and AEV publication; this owner preserves the script's waits and branch order.
struct KeeperEvent {
 uint phase=0,flags=0;float wait=0,counter=0;bool active=false,locked=false;
};
enum KeeperAction {
 kKeeperNone=0,kKeeperAlign=1,kKeeperSpawn=2,kKeeperOpen=4,
 kKeeperRelease=8,kKeeperRestore=16,kKeeperReward=32,kKeeperFinish=64
};
bool beginKeeperEvent(KeeperEvent &event);
bool advanceKeeperEvent(KeeperEvent &event,float units,bool objectFinished,bool enemyInside,uint &actions);
struct KeeperScene {
 bool loaded=false,opened=false,remapped=false,alternate=false,gatePending=false;
 bool opening=false,controlled=false,diaryPresented=false,staticOpen=false,manualPending=false,entering=false;
 uint rattlePhase=0;float rattleWait=0,taskClock=0,frame=0;
 KeeperEvent event;
 SceneActorModel closed,open;
 Common::Array<MotionClip> motions;
 Common::Array<Math::Vector3d> closedPose,closedNormals,openPose,openNormals;
 Math::Vector3d position=Math::Vector3d(-200.994f,0,171.910f);
};
bool loadKeeperScene(Common::SeekableReadStream &file,const ArcIndex &archive,const ProgressState &progress,KeeperScene &scene,Common::String &error);
bool configureKeeperEvents(Common::Array<RoomEvent> &events,const ProgressState &progress,KeeperScene &scene,Common::String &error);
uint keeperCameraCut(const KeeperScene &scene,uint cut);
} }
#endif
