/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/residencebath.h"
#include "engines/reevengi/hd/residenceshelf.h"
#include "engines/reevengi/hd/residencebridge.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "engines/reevengi/hd/texture.h"
#include "engines/reevengi/hd/render.h"
#include "engines/reevengi/hd/saveio.h"
#include "common/config-manager.h"
#include "common/fs.h"
#include "common/savefile.h"
#include "common/system.h"
#include "common/debug.h"
#include "common/tokenizer.h"
#include "common/endian.h"
#include "graphics/font.h"
#include "graphics/fontman.h"

namespace Reevengi {
namespace HD {

bool ProbeEngine::showDoorMessage(uint id, bool choice) {
	const GameMessage *message = findMessageById(_commonMessages,id);
	Common::String plain;
	return message && doorMessageText(message->text,plain) && showMessage(plain,choice);
}

void ProbeEngine::unlockDoor(uint index) {
	if (index >= _doors.size() || facingDoor(_doors,_playerPosition,_playerYaw) != int(index)) return;
	const RoomDoor &door = _doors[index];
	const DoorDecision decision = _itemRules.door(door.key,door.page,_progress);
	ProgressState candidate = _progress; uint discard = 0;
	if (!_itemRules.unlockDoor(door.key,door.page,candidate,discard) || !showDoorMessage(decision.message)) return;
	_progress = candidate; _discardAfterMessage = discard;
	debug("HD door: unlocked: code %u, bank 4 bit %u; discard candidate %u",door.key&0x7f,door.page,discard);
}

bool ProbeEngine::loadPickupModels(const Common::Array<RoomPickup> &pickups) {
	if (pickups.size() > 32) { _status = "Too many world pickup models for the current room cache"; return false; }
	for (uint p = 0; p < pickups.size(); ++p) {
		if((pickups[p].sourceFlags&8) && !loadPickupGlints(ConfMan.getPath("path"),_pickupGlints,_status))return false;
		const uint item = pickups[p].item;
		if (!pickups[p].hasModel) { if (item <= Inventory::kMaxItem && !loadInventoryIcon(item)) return false; continue; }
		bool cached = false;
		for (uint m = 0; m < _pickupModels.size(); ++m) if (_pickupModels[m].item == item) cached = true;
		if (cached) continue;
		Common::File file; ArcIndex archive;
		Common::String path,specialResource;
  const bool special=cabinSpecialItemModel(item,path,specialResource);
  if(!special)path=Common::String::format("nativePC/arc/model/item/i%03up.arc",item);
		if (!file.open(Common::FSNode(ConfMan.getPath("path").join(path))) || !archive.load(file,_status)) return false;
		const Common::String name = special?specialResource:Common::String::format("model\\item\\i%03u\\i%03up",item,item);
		PickupModel model; model.item = item;
		for (uint i = 0; i < archive.entries().size(); ++i) {
			if (archive.entries()[i].path != name || archive.entries()[i].type != 0x58a15856) continue;
			Common::Array<byte> data;
			if (!archive.readEntry(file,i,data,_status) || !decodePlayerMesh(data,model.mesh,_status)) return false;
			break;
		}
		if (model.mesh.vertices.empty()) { _status = "World item mesh was not found: "+name; return false; }
		if (!loadModelMaterials(file,archive,name,model.mesh.materialNames,model.materials,model.textures,_status) || (item<=Inventory::kMaxItem&&!loadInventoryIcon(item))) return false;
		if (_pickupModels.size() >= 32) _pickupModels.remove_at(0);
		_staticRaster.clear();_pickupModels.push_back(model);
		debug("HD pickup: item %u world model: %u vertices, %u triangles",item,model.mesh.vertices.size(),model.mesh.triangles.size());
	}
	return true;
}

bool ProbeEngine::publishLibraryYawnPickup(const RoomPickup &pickup, Common::String &error) {
 //481e50's two herbs and481c40's earned book publish through their real
 // source constructors. Their caller must first resolve collected/difficulty
 // absence; this leaf never grants an inventory item or a defeat flag.
 const bool book=pickup.item==92 && pickup.collectedBit==364 && pickup.event==4 && pickup.sourceMask==0x37 && pickup.sourceFlags==9;
 const bool herb=pickup.item==34 && pickup.sourceMask==0x33 && pickup.sourceFlags==1 &&
  ((pickup.event==11 && pickup.collectedBit==324) || (pickup.event==12 && pickup.collectedBit==329));
 const ItemDefinition *definition=_itemRules.get(pickup.item);
 if(_customRoom || _stage!=2 || _room!=0x16 || !definition || !definition->available() ||
  !(book || herb) || pickup.quantity!=1 || !pickup.hasModel || pickup.gateBank!=~0U ||
  pickup.searchCut!=-1 || pickup.event>=_events.size() || !pickupAvailable(pickup,_progress) ||
  !itemMessage(pickup.item) || _pickups.size()>=16){error="Original library world-pickup publication differs";return false;}
 bool model=false;
 for(const auto &entry:_pickupModels)if(entry.item==pickup.item && !entry.mesh.vertices.empty())model=true;
 if(!model){error="Library world item was not prepared before the event";return false;}
 for(const auto &entry:_pickups)if(entry.event==pickup.event || entry.collectedBit==pickup.collectedBit){
  error="Duplicate library world-pickup owner";return false;
 }
 _pickups.push_back(pickup);_events[pickup.event].enabled=true;_staticRaster.clear();
 return true;
}

bool ProbeEngine::completeLibraryYawn(uint category,uint record) {
 //4d1fd0(sBhdAchievement,0,14). This is a session-owned achievement record
 // and its two dirty words; game-save campaign bits are a different owner.
 if(_customRoom || _stage!=2 || _room!=0x16 || category || record!=14)return false;
 if(!(_libraryAchievement14&1)){_keyPointFlagsE4784|=0x40;_achievementDirtyE0|=0x40;}
 _libraryAchievement14|=1;
 return true;
}

void ProbeEngine::drawPickups(Graphics::Surface &screen, const RoomProjection &projection, Common::Array<float> &depth, const ActorFlash &flash) {
	for (uint p = 0; p < _pickups.size(); ++p) {
		const RoomPickup &pickup = _pickups[p];
		const bool greenhouseHerb=_greenhouse.loaded && pickup.item==34 && !_progress.campaign.get(3,pickup.collectedBit);
		if (!pickup.hasModel || !((pickupAvailable(pickup,_progress) || greenhouseHerb) && corridorPickupVisible(pickup))) continue;
		if (pickup.searchCut>=0 && (_searchedPickup!=int(p) || _cameraIndex!=uint(pickup.searchCut))) continue;
		for (uint m = 0; m < _pickupModels.size(); ++m) {
			const PickupModel &model = _pickupModels[m];
			if (model.item != pickup.item) continue;
			Common::Array<Math::Vector3d> tilted,normals;
			const auto rotate=[&](const Math::Vector3d &v){return rotatePickupLocal(pickup,v);};
			if(pickup.pitch || pickup.roll || pickup.scale!=1)for(const auto &vertex:model.mesh.vertices)tilted.push_back(rotate(vertex*pickup.scale));
			if(pickup.pitch || pickup.roll)for(const auto &normal:model.mesh.normals)normals.push_back(rotate(normal));
			ActorFlash herbFlash=flash;if(greenhouseHerb)herbFlash.baseColor*= _greenhouse.herbShade;
			Common::Array<Math::Vector3d> herbLight;
			if(greenhouseHerb && _greenhouse.herbShade<1 && model.mesh.normals.size()==model.mesh.vertices.size()){
				Common::Array<Math::Vector3d> positions,worldNormals;const float sy=sinf(pickup.yaw),cy=cosf(pickup.yaw);
				for(uint i=0;i<model.mesh.vertices.size();++i){const auto &v=tilted.empty() ? model.mesh.vertices[i]:tilted[i];const auto &n=normals.empty() ? model.mesh.normals[i]:normals[i];
					positions.push_back(pickup.position+Math::Vector3d(v.x()*cy+v.z()*sy,v.y(),v.z()*cy-v.x()*sy));worldNormals.push_back(Math::Vector3d(n.x()*cy+n.z()*sy,n.y(),n.z()*cy-n.x()*sy));}
				Common::String error;if(!roomGeometryVertexLighting(_roomGeometry,_cameraIndex,positions,worldNormals,0x13,herbLight,error))return;
				for(auto &light:herbLight)light*= _greenhouse.herbShade;
			}
			_staticRaster.draw(screen,model.mesh,projection,pickup.position,pickup.yaw,depth,
				_showTextures ? &model.materials : nullptr,_showTextures ? &model.textures : nullptr,tilted.empty() ? nullptr : &tilted,greenhouseHerb ? &herbFlash:&flash,normals.empty() ? nullptr : &normals,herbLight.empty() ? nullptr:&herbLight);
			break;
		}
	}
}

void ProbeEngine::drawPickupGlints(Graphics::Surface &screen,const RoomProjection &projection,const Common::Array<float> &depth) {
 if(_customRoom || pickupGlintStrength(_pickupGlints.timeMs)<=0)return;
 for(const auto &pickup:_pickups) {
  const int variant=pickupGlintVariant(pickup,_progress);if(variant<0 || !corridorPickupVisible(pickup))continue;
  for(const auto &model:_pickupModels) {
   if(model.item!=pickup.item || model.mesh.vertices.empty())continue;
   // The closest model vertex supplies a surface depth bias; attachment
   // itself uses the actor root, as in the original item creator.
   float nearZ=1e9f;
   for(const auto &vertex:model.mesh.vertices) {
    const auto v=vertex*pickup.scale;
    const auto local=rotatePickupLocal(pickup,v);
    const Math::Vector3d world=pickup.position+Math::Vector3d(local.x()*cosf(pickup.yaw)+local.z()*sinf(pickup.yaw),local.y(),-local.x()*sinf(pickup.yaw)+local.z()*cosf(pickup.yaw));
    ProjectedPoint point;if(!projection.project(world,point))continue;
    nearZ=MIN(nearZ,point.z);
   }
   ProjectedPoint base,up;
   if(nearZ==1e9f || !projection.project(pickup.position,base) || !projection.project(pickup.position+Math::Vector3d(0,24,0),up))break;
   // 481c0f attaches the effect at the item's root with zero offset.
   // Its model bounds can move substantially when the Arrow is tilted.
   const ProjectedPoint center={base.x,base.y,base.z};
   drawPickupGlint(screen,depth,center,fabsf(up.y-base.y)/24.f,projection.depth(MAX(projection.nearPlane(),nearZ-.5f)),_pickupGlints,variant,pickup.collectedBit);
   break;
  }
 }
}

bool ProbeEngine::loadMessages(const char *archivePath, const char *resource, Common::Array<GameMessage> &messages) {
	Common::File file; ArcIndex archive;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join(archivePath))) || !archive.load(file,_status)) {
		_status = Common::String("Cannot read message archive: ") + archivePath; return false;
	}
	for (uint i = 0; i < archive.entries().size(); ++i) {
		if (archive.entries()[i].path != resource || archive.entries()[i].type != 0x242bb29a) continue;
		Common::Array<byte> data;
		return archive.readEntry(file,i,data,_status) && decodeMessages(data,messages,_status);
	}
	_status = Common::String("Message table was not found: ") + resource; return false;
}

bool ProbeEngine::loadInventoryIcon(uint item) {
	if (!item) return true;
	if (item > Inventory::kMaxItem) { _status = "Invalid inventory icon item"; return false; }
	for (uint i = 0; i < _inventoryIcons.size(); ++i) if (_inventoryIcons[i].item == item) return true;
	Common::File file; ArcIndex archive;
	if (!file.open(Common::FSNode(ConfMan.getPath("path").join("nativePC/arc/id/e_rom/subscr/itemicon.arc"))) || !archive.load(file,_status)) return false;
	const uint iconId = (item == 8 || item == 9) ? 7U : (item == 89) ? 88U : (item == 131 || item == 132) ? 104U : item;
	const Common::String path = Common::String::format("id\\e_rom\\common\\tex\\common\\sub\\item\\i%03us_ID",iconId);
	for (uint i = 0; i < archive.entries().size(); ++i) {
		if (archive.entries()[i].path != path || archive.entries()[i].type != 0x241f5deb) continue;
		Common::Array<byte> data; Graphics::Surface surface;
		if (!archive.readEntry(file,i,data,_status) || !decodeTexture(data,surface,_status)) return false;
		if (surface.w > 256 || surface.h > 256) { surface.free(); _status = "Oversized inventory icon"; return false; }
		InventoryIcon icon; icon.item = item; icon.texture.width = surface.w; icon.texture.height = surface.h;
		icon.texture.pixels.resize(surface.w*surface.h);
		for (int y = 0; y < surface.h; ++y) for (int x = 0; x < surface.w; ++x) {
			byte a,r,g,b; surface.format.colorToARGB(READ_UINT32(surface.getBasePtr(x,y)),a,r,g,b);
			icon.texture.pixels[y*surface.w+x] = (uint32(a)<<24)|(uint32(r)<<16)|(uint32(g)<<8)|b;
		}
		surface.free();
		if (_inventoryIcons.size() >= Inventory::kMaxItem) _inventoryIcons.remove_at(0);
		_inventoryIcons.push_back(icon); return true;
	}
	_status = "Inventory icon was not found: "+path; return false;
}

void ProbeEngine::drawInventoryIcon(Graphics::Surface &screen, uint item, const Common::Rect &area) {
	for (uint i = 0; i < _inventoryIcons.size(); ++i) {
		if (_inventoryIcons[i].item != item) continue;
		const SceneTexture &texture = _inventoryIcons[i].texture;
		const float scale = MIN<float>(float(area.width())/texture.width,float(area.height())/texture.height);
		const int width = MAX<int>(1,int(roundf(texture.width*scale))), height = MAX<int>(1,int(roundf(texture.height*scale)));
		const int left = area.left+(area.width()-width)/2, top = area.top+(area.height()-height)/2;
		for (int y = 0; y < height; ++y) {
			if (top+y < 0 || top+y >= screen.h) continue;
			const float sv = (y + 0.5f) * texture.height / height - 0.5f;
			const int y0 = CLIP<int>(int(floorf(sv)), 0, int(texture.height) - 1), y1 = MIN<int>(y0 + 1, int(texture.height) - 1);
			const uint fy = uint(CLIP<int>(int((sv - floorf(sv)) * 256.0f), 0, 256));
			uint32 *dstRow = static_cast<uint32 *>(screen.getBasePtr(0, top + y));
			for (int x = 0; x < width; ++x) {
				if (left+x < 0 || left+x >= screen.w) continue;
				const float su = (x + 0.5f) * texture.width / width - 0.5f;
				const int x0 = CLIP<int>(int(floorf(su)), 0, int(texture.width) - 1), x1 = MIN<int>(x0 + 1, int(texture.width) - 1);
				const uint fx = uint(CLIP<int>(int((su - floorf(su)) * 256.0f), 0, 256));
				const uint w00=(256-fx)*(256-fy), w10=fx*(256-fy), w01=(256-fx)*fy, w11=fx*fy;
				const uint32 p00=texture.pixels[y0*texture.width+x0], p10=texture.pixels[y0*texture.width+x1];
				const uint32 p01=texture.pixels[y1*texture.width+x0], p11=texture.pixels[y1*texture.width+x1];
				const uint a=(((p00>>24)&255)*w00+((p10>>24)&255)*w10+((p01>>24)&255)*w01+((p11>>24)&255)*w11+32768)>>16;
				if (!a) continue;
				const uint pr=(((p00>>16)&255)*w00+((p10>>16)&255)*w10+((p01>>16)&255)*w01+((p11>>16)&255)*w11+32768)>>16;
				const uint pg=(((p00>>8)&255)*w00+((p10>>8)&255)*w10+((p01>>8)&255)*w01+((p11>>8)&255)*w11+32768)>>16;
				const uint pb=((p00&255)*w00+(p10&255)*w10+(p01&255)*w01+(p11&255)*w11+32768)>>16;
				byte r,g,b; screen.format.colorToRGB(dstRow[left+x],r,g,b);
				dstRow[left+x] = screen.format.RGBToColor((pr*a+r*(255-a))/255,(pg*a+g*(255-a))/255,(pb*a+b*(255-a))/255);
			}
		}
		return;
	}
}

int ProbeEngine::currentInteraction() const {
 const int ladder=currentPoolLadder();if(ladder>=0)return ladder;
 const int platform=currentPoolPlatform();if(platform>=0)return platform;
 const int crest=currentCrestTomb();if(crest>=0)return crest;
 if(_windGate.loaded && !_customRoom && !windGateBusy())for(uint i=0;i<6 && i<_events.size();++i)if(!(i==1 || i==2 || i==3) || !_progress.campaign.get(1,76))if(canReachEvent(_events[i],_playerPosition,_playerYaw))return i;
 if(!_customRoom && _stage==2 && _room==0x1c && _kitchen.loaded && _kitchen.elevatorY>0 && _events.size()>2 && canReachEvent(_events[2],_playerPosition,_playerYaw))return 2;
	const int specimen=currentSpecimen();if(specimen>=0)return specimen;
	const int fuel=currentFuelRefill();if(fuel>=0)return fuel;
	if (!_customRoom && _stage==1 && _room==14 && !_progress.campaign.get(3,480) && _events.size()>10 && canReachEvent(_events[10],_playerPosition,_playerYaw))return 10;
 if(!_customRoom && _roofedPassage && _events.size()==8 && canReachEvent(_events[1],_playerPosition,_playerYaw))return 1;
 const int rack=currentShotgunRack();if(rack>=0)return rack;
	if (!_customRoom && _stage==1 && _room==9 && !_bathroomDrained && _events.size()==15 && canReachEvent(_events[5],_playerPosition,_playerYaw))return 5;
	if (atRichardBarrier()) return 3;
	if (!_customRoom && _stage==2 && _room==13 && _events.size()>5 && _progress.campaign.get(1,116) && !_progress.campaign.get(0,98) && canReachEvent(_events[5],_playerPosition,_playerYaw)) return 5;
	const int pedestal=currentArmorPedestal();
	if (pedestal>=0) return pedestal;
	const int tomb=currentGraveyardExamination();
	if (tomb>=0) return tomb;
	if(!_customRoom && _stage==2 && _room==11 && fireplaceMapAvailable(_progress) && !fireplaceBusy() && _events.size()>7 && canReachEvent(_events[7],_playerPosition,_playerYaw))return 7;
	// Pickups take priority over overlapping examination regions.
	for (uint p = 0; p < _pickups.size(); ++p) {
		const RoomPickup &pickup = _pickups[p];
		if (pickup.item==22 && !_graveyard.tomb.opened) continue;
		if ((pickupAvailable(pickup,_progress) && corridorPickupVisible(pickup)) && pickup.event < _events.size() && canReachWorldPickup(_stage,_room,_events[pickup.event],_playerPosition,_playerYaw)) return pickup.event;
	}
 if(!_customRoom && _stage==4 && _room==6 && _residenceShelf && !_residenceShelf->busy() && _events.size()>4 && canReachEvent(_events[4],_playerPosition,_playerYaw))return 4;
 if(!_customRoom && _stage==4 && _room==0x0d && _residenceBridge && !_residenceBridge->busy() && _events.size()>8 && canReachEvent(_events[8],_playerPosition,_playerYaw))return 8;
 if(!_customRoom && _stage==2 && _room==0x16)
  for(uint i:{0U,1U,5U})if(i<_events.size() && canReachEvent(_events[i],_playerPosition,_playerYaw))return i;
	if (!_customRoom && _stage==1 && _room==0x0b && _graveyard.tomb.opened && _progress.campaign.get(3,106) && _events.size()>5) {
		// The original event-105 completion enables AEV 5 after collection.
		RoomEvent inscription=_events[5]; inscription.enabled=true;
		if (canReachEvent(inscription,_playerPosition,_playerYaw)) return 5;
	}
	if(!_customRoom && _stage==1 && _room==5 && !_progress.campaign.get(1,77) && !_events.empty() && canReachEvent(_events[0],_playerPosition,_playerYaw))return 0;
	if (_stage == 1 && _room == 5 && _progress.canTakeEmblem())
		for (uint i = 0; i < _events.size(); ++i)
			if (_events[i].type == 9 && _events[i].number == 2 && canReachEvent(_events[i],_playerPosition,_playerYaw)) return i;
	const int box = currentItemBox();
	if (box >= 0) return box;
	const int typewriter = currentTypewriter();
	if (typewriter >= 0) return typewriter;
	for (uint i = 0; i < _events.size(); ++i) {
		const RoomEvent &event = _events[i];
		if (event.type != 10) continue;
		// Original46B420 operation10 passes mNo directly to RoomMes. Labels
  // are editor names, not a room whitelist. High-bit entries request a
  // player reaction instead of a message and need their separate owner.
  if((event.number&0x8000) || !findMessageById(_roomMessages,event.number))continue;
		if (canReachEvent(event,_playerPosition,_playerYaw)) return i;
	}
	return -1;
}

const GameMessage *ProbeEngine::itemMessage(uint item, uint part) const {
	if (part > 1) return nullptr;
	const ItemDefinition *definition = _itemRules.get(item);
 const GameMessage *message=definition ? findMessageById(_itemMessages,part ? definition->description:definition->name) : findMessage(_itemMessages,itemMessageLabel(item,part).c_str());
 if(!part && message && message->text.hasPrefix("<FC")){
  // Original FC06 applies to runtime-initialized masks as well as keys.
  // Resolve either table path; never display or execute the command itself.
  Common::StringTokenizer tokens(message->text," <>");
  if(tokens.nextToken()!="FC" || tokens.nextToken()!="0x06" || tokens.nextToken()!=Common::String::format("%u",item))return nullptr;
  const Common::String generic=tokens.nextToken(),identified=tokens.nextToken();
  if(!tokens.empty() || generic.empty() || identified.empty())return nullptr;
  return findMessage(_itemMessages,(_progress.campaign.get(6,item) ? identified:generic).c_str());
 }
 return message;
}

void ProbeEngine::combineInventoryItems() {
	if (!_inventoryOpen || _inventorySelection >= _progress.inventory.capacity) return;
	if (_combineSource < 0) {
		if (!_progress.inventory.slots[_inventorySelection].item) { _inventoryNotice = "This slot is empty."; return; }
		_combineSource = _inventorySelection; _inventoryNotice = "Select another item and press C. Esc: cancel"; return;
	}
	if (uint(_combineSource) == _inventorySelection) { _combineSource = -1; _inventoryNotice = "Combination cancelled."; return; }
	Inventory next = _progress.inventory;
	const uint first=next.slots[_combineSource].item,second=next.slots[_inventorySelection].item;
	if ((firearmItem(first) && firearmAmmunition(first) && second==firearmAmmunition(first)) ||
	    (firearmItem(second) && firearmAmmunition(second) && first==firearmAmmunition(second))) {
		const uint gun=firearmItem(first) ? uint(_combineSource) : _inventorySelection;
		const uint ammo=gun==uint(_combineSource) ? _inventorySelection : uint(_combineSource);
		if (!next.reloadFirearm(gun,ammo)) { _inventoryNotice="The weapon is full or there is no matching ammunition."; return; }
		_progress.inventory=next; _combineSource=-1; _inventorySelection=gun;
		const GameMessage *gunName=itemMessage(next.slots[gun].item);
		_inventoryNotice=Common::String::format("%s loaded: %u / %u",gunName ? gunName->text.c_str() : "Weapon",next.slots[gun].ammunition,firearmCapacity(next.slots[gun].item));
		if (_sound) _sound->confirm(); return;
	}
	ProgressState combined = _progress;
	uint result = 0, combineMessage = 0; bool poisonGas = false;
	if (!_itemRules.combineInRoom(combined,_stage,_room,_combineSource,_inventorySelection,result,combineMessage,poisonGas)) {
		const GameMessage *refusal = combineMessage ? findMessageById(_itemMessages,combineMessage) : nullptr;
		Common::Array<Common::String> refusalPages;
		if (refusal && messagePages(refusal->text,refusalPages) && !refusalPages.empty()) _inventoryNotice = refusalPages[0];
		else _inventoryNotice = "These items cannot be combined by a supported rule.";
		return;
	}
	const uint srcItem = combined.inventory.slots[_combineSource].item, dstItem = combined.inventory.slots[_inventorySelection].item;
	if ((srcItem && !loadInventoryIcon(srcItem)) || (dstItem && !loadInventoryIcon(dstItem))) {
		_inventoryNotice = "The resulting item's icon could not be loaded."; return;
	}
	if (poisonGas) combined.poisonFlags |= 1;
	_progress = combined; _combineSource = -1;
	const GameMessage *msg = combineMessage ? findMessageById(_itemMessages,combineMessage) : nullptr;
	Common::Array<Common::String> msgPages;
	if (msg && messagePages(msg->text,msgPages) && !msgPages.empty()) {
		_inventoryNotice = msgPages[0];
	} else {
		const GameMessage *name = itemMessage(result);
		_inventoryNotice = "Combined: "+(name ? name->text : Common::String("item"));
	}
	if (_sound) _sound->confirm();
}

bool ProbeEngine::showMessage(const Common::String &text, bool choice) {
	Common::Array<Common::String> pages;
	if (!messagePages(text,pages,choice)) { _notice = "This interaction contains an unsupported command."; _noticeUntil = _system->getMillis()+4000; return false; }
	const Graphics::Font *font = &_dialogFont;
	const int wrapWidth = int(roundf(690 * (kSceneWidth / 800.0f)));
	_dialogPages.clear(); _dialogPage = 0;_dialogRevealMs=0;_dialogRevealAll=false;
	for (uint p = 0; p < pages.size(); ++p) {
		Common::Array<Common::U32String> lines; font->wordWrapText(Common::U32String(pages[p],Common::kUtf8),wrapWidth,lines);
		for (uint l = 0; l < lines.size(); l += 7) {
			Common::String page;
			for (uint j = l; j < MIN<uint>(l+7,lines.size()); ++j) { if (j != l) page += '\n'; page += lines[j].encode(Common::kUtf8); }
			_dialogPages.push_back(page);
		}
	}
	memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _running = false;
	if (_sound && !_dialogPages.empty()) _sound->confirm();
	return !_dialogPages.empty();
}

void ProbeEngine::interact() {
 if(residencePushOwnerBusy() || residenceBeesBusy() || residenceBathBusy() || cabinRuntimeBusy() || playerScriptOwned() || cabinLedgeBusy())return;
	if (kitchenBusy() || corpseBurnBusy() || _corridor.pushing.active() || keeperBusy() || artRoomBusy() || _searchedPickup>=0 || (_capture.active() && _capture.playerHeld) || _darkRoom.pushing.active() || _piano.pushing.active() || _diningStatue.pushing.active() || diningStatueBusy()) return;
	if (!_progress.health || _playerDamage.reaction>=0 || _knife.phase!=KnifeState::kLowered || _handgun.phase!=HandgunState::kLowered || graveyardOpening() || armorBusy() || darkRoomBusy() || fireplaceBusy()) return;
	if (_customRoom) {
		if (canUseCustomPortal(_customData,_playerPosition,_playerYaw)) {
			if (!beginCustomDoor()) { _notice = "Cannot open the door: "+_status; _noticeUntil = _system->getMillis()+5000; }
		} else if (_customData.id == 2) showMessage("Dust has settled over the abandoned study. Follow the clear lane back to the entry door to return to the hall.");
		else if (_customData.id == 3) showMessage("The kitchen passage leads back to the stair lobby. Face the door at the far end and press Enter.");
		else showMessage("The central doors lead into the study. The blue doors beside the spiral staircase lead to the kitchen passage.");
		return;
	}
	if (interactResidenceShelf() || interactResidenceRooms() || interactResidenceBath() || crestTombsBusy() || interactCrestTombs() || poolBusy() || interactPool() || windGateBusy() || interactWindGate() || interactKitchen() || yawnBusy() || roofedPassageBusy() || interactRoofedPassage() || specimenBusy() || interactSpecimen() || interactFuelRefill() || interactKeeperRoom() || armoryBusy() || interactArmory() || galleryBusy() || interactGallery() || interactCryptCoffin() || interactCryptMask() || interactArtRoom() || tigerBusy() || greenhouseBusy() || shotgunBusy() || diningClockBusy() || pianoBusy() || interactTiger() || interactGreenhouse() || interactBathroom() || interactFireplaceMap() || interactShotgunRack() || interactDiningClock() || interactPianoEmblem() || interactPiano() || interactRichard() || interactMedical() || interactKenneth()) return;
	const int index = currentInteraction();
	if (index < 0) { if(!interactCabinLedge())useDoor(); return; }
 if(interactYawnLibrary(index))return;
	if (index==currentArmorPedestal() && examineArmorPedestal()) return;
	const RoomEvent &event = _events[index];
	if (!_customRoom && _stage==1 && _room==0x0b && index==currentGraveyardExamination()) {
		const GameMessage *description=findMessageById(_roomMessages,0);
		if (description) showMessage(description->text);
		return;
	}
	if (!_customRoom && _stage==1 && _room==0x0b && index==5 && _progress.campaign.get(3,106)) {
		const GameMessage *inscription=findMessageById(_roomMessages,2);
		if (inscription) showMessage(inscription->text);
		return;
	}
	const GameMessage *message = nullptr;
	_pendingPickup = false; _pendingUseItem = 0; _pendingWorldPickup = -1; _pendingTypewriter = false;
	if (event.type == 6) { useTypewriter(); return; }
	if (event.type == 8) { openItemBox(); return; }
	for (uint p = 0; p < _pickups.size(); ++p) {
		const RoomPickup &pickup = _pickups[p];
		if (pickup.event != uint(index) || !corridorPickupVisible(pickup)) continue;
  if(readResidenceReport(p))return;
  if(interactCabinWorldItem(p))return;
		if (pickup.searchCut>=0) {
			if (!beginSearchedPickup(p)) { _notice=_status; _noticeUntil=_system->getMillis()+4000; }
			return;
		}
		message = itemMessage(pickup.item);
		const Common::String question = pickup.quantity == 1 || firearmItem(pickup.item) || trackedKey(pickup.item) || pickup.item==27 ? "Take the " : Common::String::format("Take %u x ",pickup.quantity);
		Common::String prefix;
		if (pickup.item==22) {
			const GameMessage *description=findMessageById(_roomMessages,1);
			if (!description) return;
			prefix=description->text+"<PAGE>";
			const uint previous=_cameraIndex;
			if (!loadBackground(15)) return;
			_bookPickupReturnCut=previous;
		}
		if (message && showMessage(prefix+question+message->text+"?")) {
			_pendingPickup = true; _pendingWorldPickup = p;
		} else if (_bookPickupReturnCut>=0) {
			const uint previous=_bookPickupReturnCut; _bookPickupReturnCut=-1; loadBackground(previous);
		}
		return;
	}
	if (event.type == 10) {
  message=(event.number&0x8000) ? nullptr:findMessageById(_roomMessages,event.number);
		if (message && showMessage(message->text) && _stage == 1 && _room == 5 && event.number == 1) _progress.flags |= kPictureExamined;
	} else {
		message = findMessage(_itemMessages,"item0690");
		if (message && showMessage("Take the " + message->text + "?")) _pendingPickup = true;
	}
}

void ProbeEngine::useInventoryItem() {
	if (!_inventoryOpen || _inventorySelection >= _progress.inventory.capacity || graveyardOpening() || armorBusy() || darkRoomBusy() || fireplaceBusy()) return;
	const uint item = _progress.inventory.slots[_inventorySelection].item;
	_combineSource = -1;
	_inventoryNotice = item ? "This item cannot be used here." : "This slot is empty.";
	if((item==69 || item==70) && _stage==1 && _room==15){if(!usePianoEmblem(item))_inventoryNotice="Cannot place this emblem here: "+_status;return;}
	if(item==71){if(!usePianoScore(item,ConfMan.getBool("hd_probe_headless")))_inventoryNotice="Cannot use the score here: "+_status;return;}
	if (useCrestTombItem(item)) return;
 if (useRoofedPassageItem(item)) return;
	if (usePoolCrank(item)) return;
	if (useResidenceRoomsItem(item)) return;
	if (useArmorItem(item)) return;
	if(useSpecimenItem(item))return;
	if(useTigerGem(item))return;
	if (useGreenhouseChemical(item)) return;
	if (useShotgunItem(item)) return;
	if (useFireplaceMount(item)) return;
	if (item==96 && useDogWhistle()) return;
	if (useCryptMask(item) || useGraveyardItem(item)) return;
	if(item==27 && interactFuelRefill()){_inventoryOpen=false;return;}
	if(item==27){useFuelCanteen();return;}
	if (item == 68 && currentTypewriter() >= 0) { useTypewriter(); return; }
	if ((item>=33 && item<=42) || item==78) {
		if (!_progress.health || _playerDamage.reaction>=0) { _inventoryNotice="Cannot use recovery items during a hit reaction or after death."; return; }
		const uint before=_progress.health;
		if (useRecoveryItem(_progress,_inventorySelection,_campaignRandom)) {
			_inventoryNotice=Common::String::format("Health: %u -> %u / %u",before,_progress.health,_progress.maxHealth);
			if (_sound) _sound->confirm();
		} else _inventoryNotice=item==35 ? "A Red Herb cannot be used on its own." : "This item cannot be used here.";
		return;
	}
	if (item == 1 || item == 2 || firearmItem(item)) {
		const bool equipped = _progress.equippedWeapon == item;
		if (_progress.equipWeapon(equipped ? 0 : item)) {
			_inventoryNotice = equipped ? "Weapon unequipped." : "Weapon equipped.";
			if (_sound) _sound->confirm();
		}
		return;
	}
	if ((item!=69 && item!=70) || _stage!=1 || _room!=5 || diningClockBusy() || _progress.campaign.get(1,64) || (item==69 && !_progress.hasEmblem()) || (item==70 && _progress.canTakeEmblem()))return;
	for (uint i = 0; i < _events.size(); ++i) {
		const RoomEvent &event = _events[i];
		if (event.type != 11 || event.number != item || !canReachEvent(event,_playerPosition,_playerYaw)) continue;
		const GameMessage *name = itemMessage(item);
		if (!name || !showMessage("Place the "+name->text+"?")) return;
		_inventoryOpen = false; _pendingPickup = false; _pendingWorldPickup = -1; _pendingUseItem = item; return;
	}
}

void ProbeEngine::closeDialog(bool accept) {
 const bool kitchenAnswer=_kitchen.question;
 if(crestTombsDialog(accept) || windGateDialog(accept) || specimenDialog(accept) || fuelRefillDialog(accept) || jewelryDialog(accept) || armoryDialog(accept) || galleryDialog(accept) || cryptBossDialog(accept) || cryptMaskDialog(accept) || greenhouseDialog(accept) || cabinItemDialog(accept))return;
	if (accept && _dialogPage + 1 < _dialogPages.size()) { ++_dialogPage;_dialogRevealMs=0;_dialogRevealAll=(_bookRead==3); return; }
 if(residenceRoomsDialog(accept)){if(!_bookRead)_readingFileId=-1;return;}
 const uint tigerGem=accept ? _tiger.pendingGem:0;_tiger.pendingGem=0;
	const bool drainBath=accept && _pendingBathroomDrain;_pendingBathroomDrain=false;
 if(_residenceBath)_residenceBath->dialog(accept);
 residenceShelfDialog(accept);
	const bool readBook=_bookRead==1, finishBook=_bookRead==3;
	const bool lastBookNotice=_lastBookNotice;_lastBookNotice=false;
	const bool takeFilm=accept && _pendingKennethFilm;_pendingKennethFilm=false;
	const bool examination=_pendingExamineItem!=0;
	const bool takeFireplaceMap=accept && _pendingFireplaceMap,displayFireplaceMap=_showFireplaceMap;_pendingFireplaceMap=_showFireplaceMap=false;
	const bool openTypewriter = accept && _pendingTypewriter;
	const bool slotAction = accept && _pendingSlotAction;
	const int confirmDoor = accept ? _pendingDoor : -1;
	const int fragileDoor = accept ? _pendingFragileDoor : -1;
	const bool repairEastDoor = accept && _pendingEastDoorRepair;
	const uint discardKey = accept ? _pendingDiscardKey : 0, nextDiscard = _discardAfterMessage;
	const bool openTomb=accept && _pendingUseItem==28;
	const bool takeArmor=accept && _pendingArmorTake;
	const uint rackTake=accept ? _pendingRackTake : 0;_pendingRackTake=0;
	const uint rackPlace=accept && _stage==1 && _room==0x16 && (_pendingUseItem==6 || _pendingUseItem==75) ? _pendingUseItem : 0;
	const bool goldPlace=accept && _pendingUseItem==70;const uint goldSlot=_inventorySelection;
	const uint pianoTake=accept ? _pendingPianoEmblem : 0;_pendingPianoEmblem=0;
	const uint armorItem=accept && _stage==2 && _room==0x17 && (_pendingUseItem==29 || _pendingUseItem==46) ? _pendingUseItem : 0;
	_pendingArmorTake=false;
	bool whistleMemo=false;
	if (discardKey) for (uint i = 0; i < _progress.inventory.capacity; ++i) {
		const InventorySlot &slot = _progress.inventory.slots[i];
		if (slot.item == discardKey && slot.uses == 0) { _progress.inventory.remove(i); break; }
	}
	if (accept && _pendingPickup && !pianoTake) {
		if (_pendingWorldPickup >= 0 && uint(_pendingWorldPickup) < _pickups.size() && _pickups[_pendingWorldPickup].item != 69) {
			const RoomPickup &pickup = _pickups[_pendingWorldPickup];
			// Ink Ribbons share the original small-key/ribbon accumulation
			// branch at 0x55182b, including an existing stack in a full bag.
			// 999 is the native inventory's present bound, not a retail cap.
			// Item17/18 original self-combination records have capacity255.
			const uint stackLimit = ((pickup.item>=16 && pickup.item<=20) || pickup.item==25) ? 255 : pickup.item==68 || pickup.item==44 ? Inventory::kMaxQuantity : 1;
			const bool reachable=pickup.event<_events.size() && canReachWorldPickup(_stage,_room,_events[pickup.event],_playerPosition,_playerYaw);
			Common::String memo;
			const bool presentation=pickup.item!=96 || collectedFileText(4,memo);
			const bool validWorldItem = pickup.item >= 1 && pickup.item <= Inventory::kMaxItem && pickup.item != 69 &&
				(pickup.item != 22 || _graveyard.tomb.opened) && _itemRules.get(pickup.item) != nullptr;
			if (validWorldItem && (pickupAvailable(pickup,_progress) && corridorPickupVisible(pickup)) && reachable && presentation &&
			    _progress.collectPickup(pickup.item,pickup.quantity,pickup.collectedBit,stackLimit)) {
    if(_armory.loaded)configureArmoryEvents(_events,_armory.mask,_armory.solved,_progress.campaign.get(3,322),_armory.gas,_status);
    if(_graveyard.loaded)configureCryptMaskEvents(_events,_progress,_status);
				if(_stage==3&&_room==0x14)configureCabinWorldItemAreas(_events,_progress.campaign,_status);
				whistleMemo=pickup.item==96;
				if (_sound) _sound->pickup();
				const GameMessage *name = itemMessage(pickup.item);
				_notice = "Taken: "+(name ? name->text : Common::String("item"))+(firearmItem(pickup.item) ? Common::String::format(" (%u rounds). I: equip  Save at a typewriter",pickup.quantity) : (pickup.item==27 ? Common::String(" (empty). I: inventory") : Common::String::format(" x %u. I: inventory  Save at a typewriter",pickup.quantity)));
				debug("HD pickup: item %u x %u collected; bank 3 bit %u",pickup.item,pickup.quantity,pickup.collectedBit);
			} else _notice = presentation ? "There is no room in your inventory." : "The attached memo could not be read. The whistle is still here.";
		} else if (_progress.takeEmblem()) {
			if (_sound) _sound->pickup();
			const GameMessage *name = findMessage(_itemMessages,"item0690");
			_notice = "Taken: " + (name ? name->text : Common::String("Emblem")) + ". I: inventory  Save at a typewriter";
			debug("HD interaction: emblem collected; flags %u",_progress.flags);
		} else _notice = "There is no room in your inventory.";
		_noticeUntil = _system->getMillis()+5000;
	}
	if (accept && _pendingUseItem == 69) {
		if (_progress.placeEmblem()) {
			if (_sound) _sound->confirm();
			_notice = "The emblem is back in the indentation.";
			debug("HD interaction: emblem placed; flags %u",_progress.flags);
		} else _notice = "The item could not be used.";
		_noticeUntil = _system->getMillis()+5000;
	}
	if(_pendingArtMap){if(accept)collectArtMap();_pendingArtMap=false;}
	_dialogPages.clear();if(kitchenAnswer)confirmKitchen(accept); _dialogPage = 0; _pendingPickup = false; _pendingUseItem = 0; _pendingWorldPickup = -1;
	if (_searchedPickup>=0 && !finishSearchedPickup()) { _notice=_status; _noticeUntil=_system->getMillis()+4000; }
	if (_bookPickupReturnCut>=0) {
		const uint previous=_bookPickupReturnCut; _bookPickupReturnCut=-1; loadBackground(previous);
	}
 if(_tiger.inspect){_tiger.inspect=false;loadBackground(_tiger.returnCut);}
 if(tigerGem && !confirmTigerGem(tigerGem)){_notice="The gemstone could not be placed.";_noticeUntil=_system->getMillis()+4000;}
	if(drainBath && !drainBathroom(ConfMan.getBool("hd_probe_headless"),ConfMan.getBool("hd_probe_headless"))){_notice="The bathtub could not be drained: "+_status;_noticeUntil=_system->getMillis()+5000;}
	if(goldPlace && !beginDiningGold(goldSlot)){_notice="The Gold Emblem could not be placed: "+_status;_noticeUntil=_system->getMillis()+5000;}
	if(pianoTake && !confirmPianoEmblem(pianoTake)){_notice="The emblem could not be taken: "+_status;_noticeUntil=_system->getMillis()+5000;}
	if (takeArmor && !confirmArmorTake()) { _notice=_status; _noticeUntil=_system->getMillis()+5000; }
	if(rackTake && !confirmRackTake(rackTake)){_notice="The gun could not be taken. Check your inventory space.";_noticeUntil=_system->getMillis()+4000;}
	if(rackPlace && !confirmRackPlace(rackPlace)){_notice="The gun could not be placed.";_noticeUntil=_system->getMillis()+4000;}
	if (armorItem && !confirmArmorReturn(armorItem)) { _notice="The item could not be placed."; _noticeUntil=_system->getMillis()+4000; }
	if (_armorInspectCut>=0) { const uint previous=_armorInspectCut; _armorInspectCut=-1; loadBackground(previous); }
	if (openTomb && !beginGraveyardOpening()) { _notice="The Arrowhead could not be placed: "+_status; _noticeUntil=_system->getMillis()+5000; }
	_pendingTypewriter = false; _pendingSlotAction = false;
	_pendingDoor = _pendingFragileDoor = -1; _pendingEastDoorRepair = false; _pendingDiscardKey = 0; _discardAfterMessage = 0;
	memset(_keys,0,sizeof(_keys)); _knifeInput=KnifeInput(); _running = false;
	if (examination) completeExamination(accept);
	if (openTypewriter) openSaveMenu(kSaveMenuWrite);
	if (slotAction) completeSaveSlot();
	if (confirmDoor >= 0) unlockDoor(confirmDoor);
	if (repairEastDoor && _stage == 2 && _room == 7) acknowledgeEastDoorRepair(_progress);
	if (fragileDoor >= 0) useDoor(fragileDoor);
	if (nextDiscard && showDoorMessage(38,true)) _pendingDiscardKey = nextDiscard;
	if (readBook && !openBookFile()) { _bookRead=0; _readingFileId=-1; _examineOpen=false; _inventoryOpen=true; _inventoryNotice=_status; }
	if (finishBook) { _bookRead=0; _readingFileId=-1; _examineOpen=false; _inventoryOpen=_fileReturnMode!=0; _filesOpen=_fileReturnMode==2; }
	if(lastBookNotice){_inventoryOpen=true;_examineOpen=true;}
	if(takeFilm && !completeKennethFilm()){_notice="The film could not be collected.";_noticeUntil=_system->getMillis()+5000;}
	if(takeFireplaceMap && collectFireplaceMap()){const GameMessage *message=findMessageById(_roomMessages,4);if(message && showMessage(message->text))_showFireplaceMap=true;}
	if(displayFireplaceMap)openMap();
	if (whistleMemo && !showCollectedFile(4,0)) { _notice=_status; _noticeUntil=_system->getMillis()+5000; }
}

bool ProbeEngine::dialogRevealing() const {
	return _bookRead!=3 && !_dialogPages.empty() && !_dialogRevealAll && uint64(_dialogRevealMs)*30/1000<Common::U32String(_dialogPages[_dialogPage],Common::kUtf8).size();
}
bool ProbeEngine::updateDialogPresentation(uint32 elapsed){
	if(_focusPaused || _gameMenuOpen || !dialogRevealing() || !elapsed)return false;
	_dialogRevealMs=MIN<uint32>(600000,_dialogRevealMs+MIN<uint32>(elapsed,100));return true;
}
void ProbeEngine::drawDialog(Graphics::Surface &screen) {
	if (_mapOpen) { drawMap(screen); return; }
	if (_filesOpen) { drawFiles(screen); return; }
	drawSaveMenu(screen);
	drawItemBox(screen);
	if (_examineOpen) {
		drawItemExamination(screen);
		if (_dialogPages.empty()) return;
	}
	if (_dialogPages.empty() && !_inventoryOpen) return;
	const Graphics::Font *font = &_dialogFont;
	const uint32 white = screen.format.RGBToColor(210,216,220), green = screen.format.RGBToColor(115,218,170);
	if (_inventoryOpen) { drawInventory(screen); return; }
	if (_bookRead == 3 && !_dialogPages.empty()) { drawFileDocument(screen); return; }

	// Bottom-anchor the complete page, keeping its position stable while
	// letters appear. Short inspections should not leave a seven-line gap.
	const float uiScale = screen.w / 800.0f;
	const auto sc = [&](int v) { return int(roundf(v * uiScale)); };
	const int wrapW = sc(690), lineStep = sc(22);
	Common::Array<Common::U32String> pageLines;
	font->wordWrapText(Common::U32String(_dialogPages[_dialogPage],Common::kUtf8),wrapW,pageLines,0,Graphics::kWordWrapOnExplicitNewLines);
	const int textTop=screen.h-sc(72)-int(MIN<uint>(7,pageLines.size()))*lineStep;
	// Blend only the space the page needs over the room.
	for(int y=MAX(0,textTop-sc(12));y<screen.h-sc(35);++y)for(int x=sc(35);x<screen.w-sc(35);++x){byte r,g,b;screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x,y)),r,g,b);WRITE_UINT32(screen.getBasePtr(x,y),screen.format.RGBToColor(r*107/255,g*107/255,b*107/255));}
	Common::U32String visible(_dialogPages[_dialogPage],Common::kUtf8);
	if(!_dialogRevealAll)visible=visible.substr(0,MIN<uint64>(visible.size(),uint64(_dialogRevealMs)*30/1000));
	Common::Array<Common::U32String> lines; font->wordWrapText(visible,wrapW,lines,0,Graphics::kWordWrapOnExplicitNewLines);
	for (uint i = 0; i < MIN<uint>(7,lines.size()); ++i) font->drawString(&screen,lines[i],sc(55),textTop+int(i)*lineStep,wrapW,white);
	if(dialogRevealing())return;
	const bool lastPage = _dialogPage+1 == _dialogPages.size();
	const Common::String controls = _gamepad.used() ? (!lastPage || !dialogChoice() ? Common::String::format("A: %s   B: close   %u/%u",lastPage?"close":"next",_dialogPage+1,_dialogPages.size()) : "A: yes   B: no") : !lastPage || !dialogChoice() ? Common::String::format("Enter: %s   Esc: close   %u/%u",lastPage?"close":"next",_dialogPage+1,_dialogPages.size()) :
		(_pendingPickup || _pendingRackTake) ? "Enter / Y: take   Esc / N: leave" : _pendingUseItem ? "Enter / Y: place   Esc / N: cancel" : "Enter / Y: yes   Esc / N: no";
	font->drawString(&screen,_greenhouse.dialog==2 ? (_gamepad.used() ? "D-pad: choose   A: confirm   B: cancel" : "Up/Down: choose   Enter: confirm   Esc: cancel") : controls,sc(55),screen.h-sc(60),wrapW,green);
}

bool ProbeEngine::writeProgress(const ProgressState &source, const char *prefix, ProgressState &saved) {
 if(_graveyard.loaded && _graveyard.gateClosed && !_progress.campaign.get(2,166)){_status="Finish the crypt encounter before saving";return false;}
 if(_cabinMapPhase){_status="Finish reading the Cabin map before saving";return false;}
 if(cabinLedgeBusy()){_status="Finish climbing the Cabin ledge before saving";return false;}
 if(residenceBathBusy() || poolBusy() || (lisaModelsPresent() && !(_cabinEncounter && _cabinEncounter->live && _cabinEncounter->completed && !_cabinEncounter->active && !_cabinEncounter->failed)) || cabinRuntimeBusy() || playerScriptOwned()){_status="Wait for the player scene before saving";return false;}
 if(armoryBusy() || _armory.pushing.active() || _armory.gas){_status="Cannot save while the armory mechanism or gas is active";return false;}
 if(galleryBusy()){_status="Wait for the gallery wall before saving";return false;}
 if(kitchenBusy()){_status="Wait for the kitchen encounter or elevator before saving";return false;}
 if(roofedPassageBusy()){_status="Wait for the roofed-passage interaction before saving";return false;}
 if(yawnBusy()){_status="Wait for the attic encounter before saving";return false;}
 if(specimenBusy()){_status="Wait for the specimen-room mechanism before saving";return false;}
 if(crestTombsBusy()){_status="Wait for the tomb panel to finish moving before saving";return false;}
 if(windGateBusy()){_status="Wait for the guard statues to finish turning before saving";return false;}
 if(tigerBusy()){_status="Wait for the tiger to finish turning before saving";return false;}
	if(_corridor.pushing.active()){_status="Finish pushing the cabinet before saving";return false;}
	if(keeperUnsafe()){_status="Finish the Keeper encounter before saving";return false;}
	if(artRoomBusy() || (_stage==1 && _room==7 && (_artRoom.onLadder || _artRoom.pushing.active()))){_status="Climb down and finish moving the stepladder before saving";return false;}
	if(shotgunUnsafe() || shotgunBusy()){_status="Cannot save while the Shotgun mechanism is moving or the ceiling trap is active";return false;}
	if(fireplaceBusy()){_status="Wait for the fireplace lighting before saving";return false;}
	if (armorUnsafe()) { _status="Cannot save while the Armor Key trap is active"; return false; }
	if (_dogGraze.pending) { _status="Cannot save while a bite is being applied"; return false; }
	if (_capture.active()) { _status="Cannot save during a capture sequence"; return false; }
	if (shelfUnsafe()) { _status="Finish moving the shelf or return it before saving"; return false; }
 if(residenceShelfUnsafe()){_status="Finish the Residence bookcase puzzle or return the shelves before saving";return false;}
	if (corpseBurnBusy()) { _status="Cannot save while using the Fuel Canteen"; return false; }
 if(_bathroomAmbush.phase==1 || _bathroomAmbush.phase==2){_status="Cannot save during the bathroom doorway encounter";return false;}
	if (darkRoomBusy()) { _status="Cannot save during the room lighting sequence"; return false; }
	if(diningClockBusy()){_status="Wait for the dining-room clock before saving";return false;}
	if(pianoBusy()){_status="Wait for the piano-room event before saving";return false;}
	if(diningStatueUnsafe()){_status="Finish dropping the statue, return it, or leave the room before saving";return false;}
	if (pianoUnsafe()) { _status="Return the piano-room bookcase before saving, or leave the room";return false; }
	if (_stage==2 && _room==15 && (_darkRoom.cupboardPhase || _darkRoom.cupboardEmerging)) { _status="Cannot save during the cupboard encounter transition"; return false; }
	if (graveyardOpening()) { _status="Cannot save during the tomb opening sequence"; return false; }
	if (_customRoom) { _status = "Custom room progress is not saved in campaign slots. R: reset"; return false; }
	ProgressState positioned = source;
 auto mapContext=_mapRoomContext;_mapData.visit(positioned.campaign,_stage,_room,_playerPosition.y(),&mapContext);
	rememberRoomEnemies(positioned);
	positioned.stage = _stage; positioned.room = _room; positioned.camera = _cameraIndex;
	positioned.position = _playerPosition; positioned.yaw = _playerYaw;
	if (!writeProgressPair(*_system->getSavefileManager(),prefix,positioned,saved,_status)) return false;
	// Disk restore recreates the actor; writing a save does not.
	saved.poisonClock=source.poisonClock;
	debug("HD progress: saved sequence %u, flags %u, r%u%02x",saved.sequence,saved.flags,saved.stage,saved.room); return true;
}

bool ProbeEngine::saveProgress(const char *prefix) {
	ProgressState saved;
	if (!writeProgress(_progress,prefix,saved)) return false;
	_progress = saved; return true;
}

bool ProbeEngine::loadProgress(const char *prefix) {
	if (_customRoom) { _status = "Campaign saves cannot be loaded into this custom room. R: reset"; return false; }
	ProgressState save;
	if (!loadProgressPair(*_system->getSavefileManager(),prefix,save)) { _status = "No valid native save was found"; return false; }
	if(save.defensiveDaggers && !loadInventoryIcon(112))return false;
	if(save.defensiveBatteries && !loadInventoryIcon(121))return false;
	for (uint i = 0; i < save.inventory.capacity; ++i)
		if (!loadInventoryIcon(save.inventory.slots[i].item)) return false;
	restoreCorridorDoorSide(save);
	if (!loadRoom(save.stage,save.room,&save.position,save.camera,save.yaw,&save,true)) return false;
	_progress = save;_mapData.visit(_progress.campaign,_stage,_room,_playerPosition.y(),&_mapRoomContext,true); _dialogPages.clear(); _pendingPickup = false; _pendingUseItem = 0; _pendingWorldPickup = -1; _inventoryOpen = false; _inventorySelection = 0;
	debug("HD progress: loaded sequence %u, flags %u, r%u%02x",save.sequence,save.flags,save.stage,save.room); return true;
}

} // namespace HD
} // namespace Reevengi
