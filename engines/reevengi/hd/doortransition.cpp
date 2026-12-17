/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/doortransition.h"
#include "engines/reevengi/hd/camera.h"
#include "common/endian.h"

namespace Reevengi {
namespace HD {
static float unit(float value) { return CLIP(value,0.0f,1.0f); }
static float smooth(float value) { const float t = unit(value); return t*t*(3-2*t); }

bool DoorPlaybackClock::start(uint frames){
	if(!frames || frames>1000000)return false;
	_lastFrame=frames-1;_elapsed=0;_duration=(uint64(frames-1)*1000+29)/30;return true;
}
bool DoorPlaybackClock::advance(uint32 elapsed,bool paused){
	if(paused || finished() || !elapsed)return false;
	_elapsed=uint32(MIN<uint64>(_duration,uint64(_elapsed)+elapsed));return true;
}
bool DoorTransition::start() {
	if (_active) return false;
	_time = 0; _committed = false; _active = true; return true;
}
bool DoorTransition::advance(uint32 elapsed, bool paused) {
	if (!_active || paused || !elapsed) return false;
	_time += MIN<uint32>(elapsed,kDuration-_time);
	if (_committed && _time >= kDuration) _active = false;
	return true;
}
DoorTransitionFrame DoorTransition::frame(uint32 time) {
	DoorTransitionFrame result;
	result.doorView = time >= 180 && time < kCommitTime;
	result.rightAngle = smooth((float(time)-kSwingStart)/(kSwingEnd-kSwingStart))*float(100*M_PI/180.0);
	// Slow the threshold crossing and decelerate in world space before the
	// near-door perspective magnification can turn it into a final lunge.
	const float remaining = 1-unit((float(time)-kApproachStart)/(kApproachEnd-kApproachStart));
	result.approach = 1-remaining*remaining*remaining;
	if (time < 180) result.brightness = 1-time/180.0f;
	else if (time < 360) result.brightness = (time-180)/180.0f;
	else if (time < kFadeStart) result.brightness = 1;
	else if (time < kCommitTime) result.brightness = 1-float(time-kFadeStart)/(kCommitTime-kFadeStart);
	else result.brightness = unit((float(time)-kCommitTime)/(kDuration-kCommitTime));
	return result;
}

static void quad(SceneMesh &mesh, const Math::Vector3d &a, const Math::Vector3d &b,
		const Math::Vector3d &c, const Math::Vector3d &d, int material) {
	const uint first = mesh.vertices.size();
	const Math::Vector3d points[] = {a,b,c,d};
	const float uv[4][2] = {{0,1},{0,0},{1,0},{1,1}};
	for (uint i = 0; i < 4; ++i) {
		mesh.vertices.push_back(points[i]); SceneUV tex; tex.u = uv[i][0]*0.999999f; tex.v = uv[i][1]*0.999999f;
		tex.valid = true; mesh.uv.push_back(tex);
	}
	for (uint i = 0; i < 2; ++i) {
		SceneTriangle t; t.vertex[0] = first; t.vertex[1] = first+(i ? 2 : 1); t.vertex[2] = first+(i ? 3 : 2);
		t.material = material; t.color[0] = 55; t.color[1] = 39; t.color[2] = 24; mesh.triangles.push_back(t);
	}
}

bool DoorTransitionArt::initialize(const Graphics::Surface &hall, const Common::Rect &leaf) {
	_left = SceneMesh(); _right = SceneMesh(); _textures.clear(); _materials.clear();
	if (!hall.getPixels() || hall.w != 800 || hall.h != 600 || hall.format.bytesPerPixel != 4) return false;
	if (leaf.isEmpty() || !hall.getRect().contains(leaf)) return false;
	// Texture coordinates refer to the existing generated hall's door leaves.
	// The hall table obscures part of the left leaf. Reconstruct it from the
	// unobstructed right leaf. Inset the crop past the baked-in lintel and
	// vertical jamb strips as well as omitting the separate architectural frame.
	const Common::Rect crops[] = {leaf,leaf};
	for (uint i = 0; i < ARRAYSIZE(crops); ++i) {
		SceneTexture texture; texture.width = crops[i].width(); texture.height = crops[i].height();
		texture.pixels.resize(texture.width*texture.height);
		for (uint y = 0; y < texture.height; ++y) for (uint x = 0; x < texture.width; ++x) {
			const int sy = y+crops[i].top;
			const int sampleX = i == 0 ? crops[i].right-1-x : x+crops[i].left;
			byte r,g,b; hall.format.colorToRGB(READ_UINT32(hall.getBasePtr(sampleX,sy)),r,g,b);
			texture.pixels[y*texture.width+x] = 0xff000000U|(uint32(r)<<16)|(uint32(g)<<8)|b;
		}
		_textures.push_back(texture); SceneMaterial material; material.texture = i;
		_materials.push_back(material);
	}
	// The left leaf is stationary. The right mesh is hinge-local:
	// x=-80 is the free edge; x=0 is the fixed outer hinge, world x=+80.
	quad(_left,Math::Vector3d(-80,0,0),Math::Vector3d(-80,260,0),Math::Vector3d(0,260,0),Math::Vector3d(0,0,0),0);
	quad(_right,Math::Vector3d(-80,0,1),Math::Vector3d(-80,260,1),Math::Vector3d(0,260,1),Math::Vector3d(0,0,1),1);
	// Untextured thickness makes the open leaf a solid panel rather than paper.
	quad(_right,Math::Vector3d(-80,0,-3),Math::Vector3d(-80,260,-3),Math::Vector3d(-80,260,1),Math::Vector3d(-80,0,1),-1);
	quad(_right,Math::Vector3d(-80,260,1),Math::Vector3d(-80,260,-3),Math::Vector3d(0,260,-3),Math::Vector3d(0,260,1),-1);
	return true;
}

void fadeDoorSurface(Graphics::Surface &surface, float brightness) {
	const float value = unit(brightness);
	if (value == 1 || surface.format.bytesPerPixel != 4) return;
	byte scaleLut[256];
	for (uint i = 0; i < 256; ++i) scaleLut[i] = byte(i * value);
	const uint32 alphaMask = uint32(surface.format.aMax()) << surface.format.aShift;
	const byte rShift = surface.format.rShift, gShift = surface.format.gShift, bShift = surface.format.bShift;
	for (uint y = 0; y < uint(surface.h); ++y) {
		uint32 *row = (uint32 *)surface.getBasePtr(0, y);
		for (uint x = 0; x < uint(surface.w); ++x) {
			const uint32 p = READ_UINT32(row + x);
			const uint32 r = scaleLut[(p >> rShift) & 0xff];
			const uint32 g = scaleLut[(p >> gShift) & 0xff];
			const uint32 b = scaleLut[(p >> bShift) & 0xff];
			WRITE_UINT32(row + x, (p & alphaMask) | (r << rShift) | (g << gShift) | (b << bShift));
		}
	}
}

bool DoorTransitionArt::draw(Graphics::Surface &screen, const DoorTransitionFrame &frame) const {
	if (!ready() || !screen.getPixels() || screen.format.bytesPerPixel != 4 ||
	    !((screen.w == 800 && screen.h == 600) || (screen.w == int(kSceneWidth) && screen.h == int(kSceneHeight))))
		return false;
	screen.fillRect(screen.getRect(),screen.format.RGBToColor(0,0,0));
	RoomCamera camera = {};
	camera.position[0] = 44*frame.approach; camera.position[1] = 130; camera.position[2] = 520-485*frame.approach;
	camera.target[0] = camera.position[0]; camera.target[1] = 130; camera.target[2] = -200; camera.fovY = 42;
	RoomProjection projection(camera,screen.w,screen.h);
	if (screen.w == int(kSceneWidth)) projection.setLinearSampling(true);
	Common::Array<float> depth; depth.resize(uint(screen.w)*screen.h); for (uint i = 0; i < depth.size(); ++i) depth[i] = 1;
	ActorFlash light; light.baseColor = Math::Vector3d(1.5f,1.5f,1.5f);
	drawPlayer(screen,_left,projection,Math::Vector3d(),0,depth,&_materials,&_textures,nullptr,&light);
	drawPlayer(screen,_right,projection,Math::Vector3d(80,0,0),-frame.rightAngle,depth,&_materials,&_textures,nullptr,&light);
	fadeDoorSurface(screen,frame.brightness); return true;
}
} // namespace HD
} // namespace Reevengi
