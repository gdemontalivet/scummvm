/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/engine.h"
namespace Reevengi { namespace HD {
void ProbeEngine::drawHallReflection(Graphics::Surface &world,const ActorFlash &flash) {
	if(!_hallFloor.active || !_showPlayer || _bookPickupReturnCut>=0)return;
	// Keep the secondary floor image at native 1920x1440 scene resolution even
	// when the main actor render uses 2x antialiasing.
	if(!_hallReflection.getPixels() || _hallReflection.w!=int(kSceneWidth) || _hallReflection.h!=int(kSceneHeight) || _hallReflection.format!=world.format) {
		_hallReflection.free();_hallReflection.create(kSceneWidth,kSceneHeight,world.format);
	}
	_hallReflection.fillRect(_hallReflection.getRect(),0);_hallReflectionDepth.resize(kScenePixels);
	// Reject outside the original receiver before texture/shading work. This
	// scratch depth never replaces the live room/actor depth buffer.
	for(uint i=0;i<kScenePixels;++i)_hallReflectionDepth[i]=_hallFloor.coverage[i] ? 1 : 0;
	RoomProjection mirror(_cameras[_cameraIndex],kSceneWidth,kSceneHeight);mirror.setLinearSampling(true);
	if(!mirror.setReflection(_hallFloor.point,_hallFloor.normal))return;
	Common::Array<Math::Vector3d> normals;
	if(_animate)poseNormals(_playerMesh,_bones,_playerBonePose,normals);else normals=_playerMesh.normals;
	drawPlayer(_hallReflection,_playerMesh,mirror,_playerPosition,_playerYaw,_hallReflectionDepth,
		_showTextures ? &_playerMaterials : nullptr,_showTextures ? &_playerTextures : nullptr,_animate ? &_pose : nullptr,&flash,&normals);
	drawKnife(_hallReflection,mirror,_hallReflectionDepth,flash);
	drawHandgun(_hallReflection,mirror,_hallReflectionDepth,flash);
	compositeHallReflection(_hallReflection,_hallReflectionDepth,_hallFloor,world);
}
} }
