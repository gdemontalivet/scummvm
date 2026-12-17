/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#ifndef REEVENGI_HD_HALLFLOOR_H
#define REEVENGI_HD_HALLFLOOR_H
#include "engines/reevengi/hd/render.h"
namespace Reevengi { namespace HD {
struct HallFloor {
	Math::Vector3d point,normal;
	Common::Array<byte> coverage,support;
	float alpha=0,depthScale=1,depthOffset=0;
	uint corrected=0;
	bool active=false,maskEnabled=false;
};
bool decodeMirrorPlane(const Common::Array<byte> &data,Math::Vector3d &point,Math::Vector3d &normal,Common::String &error);
// Native alignment of a baked floor's depth encoding to the authored support
// plane. Only agreeing receiver samples change; foreground depths stay intact.
bool alignHallFloorDepth(const Common::Array<float> &receiver,const Common::Array<float> &mask,
	Common::Array<float> &baked,HallFloor &floor,Common::String &error,const Common::Array<float> *support=nullptr);
bool prepareHallFloor(Common::SeekableReadStream &roomFile,const ArcIndex &roomArchive,
	Common::SeekableReadStream &cutFile,const ArcIndex &cutArchive,uint cut,const RoomCamera &camera,
	Common::Array<float> &depth,HallFloor &floor,Common::String &error);
bool compositeHallReflection(const Graphics::Surface &reflection,const Common::Array<float> &depth,
	const HallFloor &floor,Graphics::Surface &world);
} }
#endif
