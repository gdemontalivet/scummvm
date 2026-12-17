/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/debug.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::loadMagnum(uint character){
 if(character>1)return false;
 if(_magnum.character==character && !_magnum.motions.empty())return true;
 MagnumResources next;Common::File file;ArcIndex arc;
 if(!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/wep/wep%u3.arc",character)))) || !arc.load(file,_status))return false;
 const auto model=Common::String::format("model\\wep\\wep%u0\\wep%u3",character,character);
 const auto player=Common::String::format("pl%02u\\pl%02u_2w03",character,character);
 const auto weapon=Common::String::format("motion\\wep\\wep%u0\\wep%u3_000",character,character);
 if(!loadSceneActorModel(file,arc,model,next.model,_status))return false;
 for(uint i=0;i<arc.entries().size();++i){const auto &e=arc.entries()[i];Common::Array<byte> bytes;
  if(e.path=="motion\\pl\\"+player){if(!arc.readEntry(file,i,bytes,_status) || !decodeMotions(bytes,next.motions,_status) || !decodeMotionChannelResources(bytes,next.channels,_status))return false;}
  else if(e.path=="motseq\\pl\\"+player){if(!arc.readEntry(file,i,bytes,_status) || !decodeEnemySignals(bytes,next.signals,_status))return false;}
  else if(e.path==weapon){if(!arc.readEntry(file,i,bytes,_status) || !decodeMotions(bytes,next.weaponMotions,_status))return false;}
 }
 if(next.motions.size()!=(character ? 84U:82U) || next.channels.size()!=next.motions.size() || next.signals.empty() || next.weaponMotions.size()!=3 || next.model.bones.size()!=2){_status="Original Magnum model/motion banks differ";return false;}
 debug("HD Magnum asset validation: character%u banks%u/%u weapon frames%u/%u/%u",character,next.motions.size(),next.channels.size(),next.weaponMotions[0].frames,next.weaponMotions[1].frames,next.weaponMotions[2].frames);
 for(uint i:{32U,33U,34U,35U,36U,37U,38U,39U,40U,41U,48U,49U,50U,52U})if(!next.motions[i].frames){_status=Common::String::format("Original Magnum required player clip%u is empty",i);return false;}
 if(next.weaponMotions[0].frames!=2 || next.weaponMotions[1].frames!=0 || next.weaponMotions[2].frames!=88 || !posePlayer(next.model.mesh,next.model.bones,&next.weaponMotions[0],0,next.restPose,_status)){_status="Original Magnum cylinder motion validation failed: "+_status;return false;}
 next.character=character;_magnum=next;debug("HD Magnum resources: character%u original class3, %u player clips, 3 cylinder clips, 6 rounds",character,next.motions.size());return true;
}
} }
