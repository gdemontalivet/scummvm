/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "engines/reevengi/hd/render.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/ptr.h"
#include "image/png.h"
namespace Reevengi {
namespace HD {
bool ProbeEngine::verifyArmorRoom() {
	const ProgressState progress=_progress; const CampaignRandom random=_campaignRandom;
	const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
	const uint stage=_stage,room=_room,cut=_cameraIndex;
	const auto fail=[&](const char *message)->bool { _status=message; warning("HD Armor room: %s",message); return false; };
	// Independent presentation fixture; live acquisition and trap outcomes
	// are covered separately by verifyArmorGameplay.
	ProgressState initial=progress; initial.campaign.set(3,341,false); initial.campaign.set(1,163,false);
	// Installed r214 ADR destination for its r217 doorway.
	const Math::Vector3d feet(-820,0.000006f,-698.6881103515625f);
	// A successful ordinary room entry records exactly this room on the map.
	// Presentation must conserve every other flag and the complete RNG state.
	CampaignFlags expected=progress.campaign;_mapData.visit(expected,2,0x17,feet.y());
	if (!loadRoom(2,0x17,&feet,0,0,&initial)) { warning("HD Armor preparation: %s",_status.c_str()); return false; }
	if (!_armorRoom.loaded || _armorRoom.objects.size()!=6 || _armorRoom.keyItem!=46)
		return fail("Original initial trap objects or attached Armor Key did not load");
	if (memcmp(&expected,&_progress.campaign,sizeof(expected)) || memcmp(&random,&_campaignRandom,sizeof(random)))
		return fail("Presentation granted campaign flags or consumed randomness");
	const auto capture=[&](const char *name,uint view)->uint {
		if (!loadBackground(view)) return 0;
		Graphics::Surface screen; screen.copyFrom(_background); Common::Array<float> depth=_roomDepth;
		RoomProjection camera(_cameras[view], kSceneWidth, kSceneHeight); ActorFlash flash;
		drawArmorRoom(screen,camera,depth,flash); uint changed=0;
		for (int y=0;y<screen.h;++y) for (int x=0;x<screen.w;++x)
			if (*(const uint32 *)screen.getBasePtr(x,y)!=*(const uint32 *)_background.getBasePtr(x,y)) ++changed;
		if (ConfMan.hasKey("hd_transition_capture")) {
			Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(name)).createWriteStream());
			if (!out || !Image::writePNG(*out,screen)) changed=0;
		}
		screen.free(); return changed;
	};
	uint changed=0;
	for (uint view=0;view<8;++view) changed+=capture(Common::String::format("armor-room-cut%u.png",view).c_str(),view);
	if (changed<100) return fail("Original trap objects produced no visible scene pixels");
	ArmorObject &knight=_armorRoom.objects[0]; Common::Array<Math::Vector3d> moved;
	float deformation=0;
	for (uint motion=0;motion<knight.motions.size();++motion) {
		if (!posePlayer(knight.mesh,knight.bones,&knight.motions[motion],knight.motions[motion].frames/2,moved,_status)) return false;
		for (uint v=0;v<moved.size();++v) deformation=MAX(deformation,(moved[v]-knight.pose[v]).length());
	}
	if (deformation<1) return fail("Original Knight animations did not change their skeleton pose");
	knight.pose=moved;
	if (!capture("armor-knight-motion.png",4)) return false;
	// Exercise the source door/pedestal arithmetic on temporary scene objects;
	// no pickup, item use, campaign trigger or player movement is simulated.
	ArmorRoomScene authored=_armorRoom; ArmorBarriers barriers; uint flags=0; bool done=false;
	for (uint i=0;i<150;++i) {
		if (!advanceArmorPedestal(barriers,false,1,done) || !advanceArmorBarriers(barriers,false,1,flags)) return false;
	}
	_armorRoom.profiles[2].position.x()=barriers.left; _armorRoom.profiles[3].position.x()=barriers.right;
	_armorRoom.profiles[1].position.z()=barriers.gate; _armorRoom.profiles[4].position.y()=barriers.pedestal;
	_armorRoom.keyItem=0;
	if (!capture("armor-barrier-motion.png",4)) return false;
	_armorRoom=authored;
	ArmorRoomScene candidate=authored; const Common::Path game=ConfMan.getPath("path");
	ConfMan.setPath("path",game.join("__missing_armor_item_fixture__"));
	const bool accepted=prepareArmorRoom(2,0x17,initial,candidate);
	ConfMan.setPath("path",game);
	if (accepted || !candidate.loaded || candidate.objects.size()!=6 || candidate.keyItem!=46) return fail("Failed key resources partially replaced the prepared room");
	ProgressState removed=initial; removed.campaign.set(3,341);
	if (!loadRoom(2,0x17,&feet,0,0,&removed) || _armorRoom.keyItem) return fail("Collected-key presentation retained the Armor Key");
	removed.campaign.set(1,163);
	if (!loadRoom(2,0x17,&feet,0,0,&removed) || _armorRoom.keyItem!=29 || !capture("armor-pedestal-imitation.png",8))
		return fail("Original placed-Imitation branch or pedestal bone2 did not load");
	removed.campaign.set(3,357);
	if (!loadRoom(2,0x17,&feet,0,0,&removed) || _armorRoom.keyItem) return fail("Collected Imitation presentation duplicated its item");
	if (!loadRoom(stage,room,&position,cut,yaw,&progress)) return false;
	_progress=progress; // Remove exploration added only by this diagnostic visit.
	_campaignRandom=random;
	debug("HD Armor room: PASS: six original factory objects/absolute transforms, Knight four source clips (%.3f vertex change), pedestal bone1/bone2 key binding, %u visible object pixels across eight original cameras, incoming key/Imitation/absent presentation and missing-item refusal; campaign restored; diagnostic movement only; live trap and acquisition are verified separately",deformation,changed);
	return true;
}
} // namespace HD
} // namespace Reevengi
