/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
#include "common/config-manager.h"
#include "common/debug.h"
#include "engines/util.h"
#include "image/png.h"
namespace Reevengi { namespace HD {
bool ProbeEngine::verifyHallFloor() {
	const ProgressState progress=_progress;const CampaignRandom random=_campaignRandom;
	const uint stage=_stage,room=_room,cut=_cameraIndex;const Math::Vector3d position=_playerPosition;const float yaw=_playerYaw;
	const bool automatic=_automaticCamera,info=_showInfo;_automaticCamera=false;_showInfo=false;
	const Graphics::PixelFormat format=Graphics::PixelFormat::createFormatRGBA32();initGraphics(kSceneWidth,screenHeight(_wide),&format);
	_progress.startChris();if(!selectWeaponBank(2))return false;
	const auto capture=[&](const Common::String &name)->bool {
		if(!ConfMan.hasKey("hd_transition_capture"))return true;
		Common::DumpFile file;return file.open(ConfMan.getPath("hd_transition_capture").join(name)) && Image::writePNG(file,_scene);
	};
	uint floorViews=0;
	for(uint view=0;view<15;++view){
		if(!loadBackground(view))return false;
		const bool floor=view==0 || view==1 || view==5 || view==6 || view==7;
		if(_hallFloor.active!=floor){_status="Hall reflection profile leaked to stairs or a different mirror";return false;}
		if(!floor)continue;
		if(_hallFloor.point.y()!=203 || fabsf(_hallFloor.alpha-.35f)>.00001f || _hallFloor.corrected<1000){_status="Original hall floor plane/blend/receiver is absent";return false;}
		const HallFloor cached=_hallFloor;const Common::Array<float> depth=_roomDepth;
		if(!loadBackground(view) || _hallFloor.coverage!=cached.coverage || _hallFloor.support!=cached.support || _roomDepth!=depth){_status="Hall floor cache lost mask or calibrated depth";return false;}
		RoomProjection projection(_cameras[view],kSceneWidth,kSceneHeight);float best=1e20f;bool found=false;
		for(float x=-550;x<=550;x+=25)for(float z=-250;z<=750;z+=25){
			float y;if(!floorHeight(_collisionMesh,x,z,203,5,5,y))continue;
			const Math::Vector3d feet(x,y,z);ProjectedPoint p,head;
			if(!projection.project(feet,p) || !projection.project(feet+Math::Vector3d(0,180,0),head) || p.x<240 || p.x>1680 || p.y<600 || p.y>1320 || head.y<72 || !cached.coverage[uint(p.y)*kSceneWidth+uint(p.x)])continue;
			if(selectCamera(_cameraRegions,feet,view)!=view)continue;
			const float score=(p.x-960)*(p.x-960)+(p.y-1104)*(p.y-1104);
			if(score<best){best=score;_playerPosition=feet;found=true;}
		}
		if(!found){_status="No visible original hall floor stance found";return false;}
		// Match the reported low view near the entry doors, away from pillars.
		if(view==6)_playerPosition=Math::Vector3d(-450,203,400);
		_playerYaw=float(M_PI);_motionIndex=0x201;_motionFrame=15;if(!updatePose())return false;
		SceneMesh feet=_playerMesh;feet.triangles.clear();
		for(const auto &triangle:_playerMesh.triangles){bool low=true;for(uint i:triangle.vertex)low &= _pose[i].y()<30;if(low)feet.triangles.push_back(triangle);}
		Graphics::Surface clipped,whole;clipped.create(kSceneWidth,kSceneHeight,format);whole.create(kSceneWidth,kSceneHeight,format);clipped.fillRect(clipped.getRect(),0);whole.fillRect(whole.getRect(),0);
		Common::Array<float> clippedDepth=_roomDepth,wholeDepth;wholeDepth.resize(kScenePixels);for(float &value:wholeDepth)value=1;
		drawPlayer(clipped,feet,projection,_playerPosition,_playerYaw,clippedDepth,nullptr,nullptr,&_pose);
		drawPlayer(whole,feet,projection,_playerPosition,_playerYaw,wholeDepth,nullptr,nullptr,&_pose);
		// Foreground props must still occlude the boots. Measure only pixels
		// whose reference boot fragment lies on visible authored floor.
		uint visible=0,total=0;for(uint i=0;i<wholeDepth.size();++i)if(wholeDepth[i]<1 && cached.support[i]){++total;visible+=clippedDepth[i]!=_roomDepth[i];}
		clipped.free();whole.free();if(total<10 || visible*100<total*90){_status=Common::String::format("Hall boot visibility %u/%u in cut%u",visible,total,view);return false;}
		_hallFloor.alpha=0;draw();Graphics::Surface without;without.copyFrom(_scene);
		if(!capture(Common::String::format("hall-floor-%02u-before-reflection.png",view))){without.free();return false;}
		_hallFloor.alpha=cached.alpha;draw();uint reflected=0,escaped=0;
		for(uint y=0;y<kSceneHeight;++y)for(uint x=0;x<kSceneWidth;++x)if(READ_UINT32(without.getBasePtr(x,y))!=READ_UINT32(_scene.getBasePtr(x,y))){++reflected;escaped+=!cached.coverage[y*kSceneWidth+x];}
		without.free();if(reflected<20 || escaped || !capture(Common::String::format("hall-floor-%02u-after-reflection.png",view))){_status="Floor reflection is invisible or escaped the original receiver";return false;}
		Graphics::Surface previous;previous.copyFrom(_hallReflection);_motionFrame=0;if(!updatePose()){previous.free();return false;}draw();uint changed=0;
		for(int y=0;y<previous.h;++y)for(int x=0;x<previous.w;++x)changed+=READ_UINT32(previous.getBasePtr(x,y))!=READ_UINT32(_hallReflection.getBasePtr(x,y));previous.free();
		if(!changed){_status="Reflected pose did not animate with Chris";return false;}
		debug("HD hall floor: cut%u feet %.2f %.2f %.2f, %u/%u boot pixels, %u reflected pixels, %u animated reflection pixels, no receiver escapes",view,_playerPosition.x(),_playerPosition.y(),_playerPosition.z(),visible,total,reflected,changed);++floorViews;
	}
	_progress=progress;if(!loadRoom(stage,room,&position,cut,yaw,&progress))return false;
	_campaignRandom=random;_automaticCamera=automatic;_showInfo=info;
	debug("HD hall floor: PASS: %u original floor views; plane203, alpha.35, boot visibility, floor-only animated reflection, cache and ten unaffected stair/nonfloor views",floorViews);return true;
}
} }
