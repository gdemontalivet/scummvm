/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "common/fs.h"
#include "common/file.h"
#include "common/ptr.h"
#include "image/png.h"
#include "engines/reevengi/hd/render.h"
#include "engines/util.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyRoomRendering() {
	const ProgressState progress=_progress; const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;
	const Math::Vector3d position=_playerPosition; const float yaw=_playerYaw;
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();
	initGraphics(kSceneWidth, screenHeight(_wide),&format);
	const uint profiles[][2]={{1,6},{1,5},{1,3},{1,0x12},{1,0x0b},{1,0x0f},{2,0x0e},{2,0x0f}};
	uint views=0,realtime=0;
	// Rendering fixtures do not claim campaign reachability or visual parity.
	// Exercise native loaders, real source views and the backdrop cache.
	for(const auto &profile:profiles) {
		// A rendering fixture needs its own supported floor point; the live
		// default (entrance spawn) is not a valid arrival in every room.
		const Common::String name=Common::String::format("r%u%02x",profile[0],profile[1]);
		Common::File file; ArcIndex archive; SceneMesh collision;
		if(!file.open(Common::FSNode(ConfMan.getPath("path").join(Common::String::format("nativePC/arc/room/st%02u/%s.arc",profile[0],name.c_str())))) || !archive.load(file,_status))return false;
		for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==Common::String::format("room\\sbc\\st%02u\\%s\\%s",profile[0],name.c_str(),name.c_str())) {
			Common::Array<byte> data;if(!archive.readEntry(file,i,data,_status) || !decodeCollisionMesh(data,collision,_status))return false;break;
		}
		Math::Vector3d spawn; bool supported=false;
		for(const SceneTriangle &triangle:collision.triangles) {
			const Math::Vector3d center=(collision.vertices[triangle.vertex[0]]+collision.vertices[triangle.vertex[1]]+collision.vertices[triangle.vertex[2]])/3;
			float floor;if(!floorHeight(collision,center.x(),center.z(),center.y(),40,40,floor))continue;
			spawn=Math::Vector3d(center.x(),floor,center.z());supported=true;break;
		}
		if(!supported){_status="Rendering fixture has no supported original floor";return false;}
		if(!loadRoom(profile[0],profile[1],&spawn)) return false;
		bool used[256]={};
		for(const CameraRegion &region:_cameraRegions)if(region.enabled)used[region.cut]=true;
		if(_roomGeometry.loaded && !_roomGeometry.bakedObjects)for(uint i=0;i<_cameras.size();++i)used[i]=true;
		if(_stage==1 && _room==0x0b)for(uint i=9;i<=23;++i)if(i!=13 && i!=14)used[i]=true;
		uint roomViews=0;
		for(uint view=0;view<_cameras.size();++view) {
			if(!used[view])continue;
			if(!loadBackground(view))return false;
			if(_background.w != int(kSceneWidth) || _background.h != int(kSceneHeight) || _roomDepth.size()!=kScenePixels) {
				_status="Room rendering audit has invalid backdrop/depth dimensions";return false;
			}
			uint visible=0,covered=0; const uint32 black=_background.format.RGBToColor(0,0,0);
			Common::Array<uint32> pixels; pixels.resize(kScenePixels); const Common::Array<float> depth=_roomDepth;
			for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x) {
				const uint at=y * kSceneWidth + x; pixels[at]=READ_UINT32(_background.getBasePtr(x,y));
				visible+=pixels[at]!=black; covered+=depth[at]<1;
				if(!(depth[at]>=0 && depth[at]<=100000000.0f)){_status="Room rendering audit found non-finite/negative depth";return false;}
			}
			if(visible<1000 || covered<1000){_status="Room rendering audit found empty scenery/depth";return false;}
			if(ConfMan.hasKey("hd_transition_capture")) {
				Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(
					Common::String::format("room-audit-r%u%02x-%02u.png",_stage,_room,view))).createWriteStream());
				if(!out || !Image::writePNG(*out,_background)){_status="Cannot capture room rendering audit";return false;}
			}
			// Zero-layer crypt/stair-hall views also need their animated BO
			// bindings. A nonblack static shell alone cannot establish this.
			if(_roomGeometry.loaded && !_cutScreen.layers) {
				const float savedFrame=_roomGeometry.frame;
				uint animatedPixels=0;
				for(uint tick:{0U,45U}) {
					Graphics::Surface composed;composed.copyFrom(_background);auto composedDepth=_roomDepth;
					_roomGeometry.frame=float(tick);
					if(!renderRoomGeometry(_roomGeometry,view,true,composed,RoomProjection(_cameras[view], kSceneWidth, kSceneHeight),composedDepth,_status)){composed.free();_roomGeometry.frame=savedFrame;return false;}
					for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)animatedPixels+=READ_UINT32(composed.getBasePtr(x,y))!=pixels[y * kSceneWidth + x];
					if(ConfMan.hasKey("hd_transition_capture")) {
						Common::ScopedPtr<Common::WriteStream> out(Common::FSNode(ConfMan.getPath("hd_transition_capture").join(
							Common::String::format("room-live-r%u%02x-%02u-%02u.png",_stage,_room,view,tick))).createWriteStream());
						if(!out || !Image::writePNG(*out,composed)){composed.free();_roomGeometry.frame=savedFrame;_status="Cannot capture live scenery audit";return false;}
					}
					composed.free();
				}
				_roomGeometry.frame=savedFrame;
				debug("HD room live scenery: r%u%02x cut%02u, %u animated overlay samples at source frames0/45",_stage,_room,view,animatedPixels);
			}
			if(!loadBackground(view) || _roomDepth!=depth)return false;
			for (uint y = 0; y < kSceneHeight; ++y)for (uint x = 0; x < kSceneWidth; ++x)if(pixels[y * kSceneWidth + x]!=READ_UINT32(_background.getBasePtr(x,y))) {
				_status="Room rendering cache changed original pixels";return false;
			}
			debug("HD room rendering: r%u%02x cut%02u layers%u, %u nonblack pixels, %u covered depth samples; cache agrees",_stage,_room,view,_cutScreen.layers,visible,covered);
			++views; ++roomViews; realtime+=!_cutScreen.layers;
		}
		debug("HD room rendering: checked %u native views in r%u%02x",roomViews,_stage,_room);
	}
	// Target the changed crypt depth at actual actor/door/save boundaries.
	// The Arrowhead here is an explicit owned-item fixture. Acquisition is
	// covered separately by the complete campaign regression.
	if(!ConfMan.getBool("hd_verify_room_views_only")){
	_progress.startChris(); _progress.inventory.add(28); _progress.campaign.set(3,105);
	debug("HD room rendering: owned-Arrowhead fixture for crypt traversal/visibility; acquisition is not under test");
	if(!loadRoom() || !verifyGraveyard())return false;
	}
	_progress=progress;
	if(!loadRoom(stage,room,&position,cut,yaw,&progress))return false;
	_campaignRandom=random;
	debug("HD room rendering: PASS: %u views across %u room profiles, including %u realtime views; background/depth decode, nonempty scenery and exact cache replay. This is not original-renderer parity.",views,uint(ARRAYSIZE(profiles)),realtime);
	return true;
}
} }
