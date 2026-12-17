/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/hallfloor.h"
#include "engines/reevengi/hd/scene.h"
#include "common/endian.h"
namespace Reevengi { namespace HD {
bool decodeMirrorPlane(const Common::Array<byte> &data,Math::Vector3d &point,Math::Vector3d &normal,Common::String &error) {
	error="Unsupported original mirror plane";
	if(data.size()!=244 || memcmp(data.data(),"XFS\0",4) || READ_LE_UINT16(data.data()+4)!=15 || READ_LE_UINT32(data.data()+8)!=2 || READ_LE_UINT32(data.data()+16)!=2 || READ_LE_UINT32(data.data()+20)!=152)return false;
	static const char *const names[]={"mQuality","mSetData","mPos","mNormal"};
	static const uint types[]={0x9106,1,20,20},sizes[]={4,4,16,16};
	uint field=0;
	for(uint c=0;c<2;++c){const uint64 at=uint64(READ_LE_UINT32(data.data()+24+c*4))+24;
		if(at<32 || at+56>176 || READ_LE_UINT32(data.data()+at+4)!=2)return false;
		for(uint p=0;p<2;++p,++field){const byte *record=data.data()+at+8+p*24;const uint64 name=uint64(READ_LE_UINT32(record))+24;
			if(name+strlen(names[field])+1>176 || strcmp((const char *)data.data()+name,names[field]) || READ_LE_UINT16(record+4)!=types[field] || READ_LE_UINT16(record+6)!=sizes[field])return false;
		}
	}
	const byte *root=data.data()+176;
	if(READ_LE_UINT32(root)!=1 || READ_LE_UINT32(root+4)!=64 || READ_LE_UINT32(root+8)!=1 || READ_LE_UINT32(root+16)!=1 || READ_LE_UINT32(root+20)!=0x10003 || READ_LE_UINT32(root+24)!=44 || READ_LE_UINT32(root+28)!=1 || READ_LE_UINT32(root+48)!=1)return false;
	float pos[4],dir[4];for(uint i=0;i<4;++i){pos[i]=READ_LE_FLOAT32(root+32+i*4);dir[i]=READ_LE_FLOAT32(root+52+i*4);if(!(fabsf(pos[i])<=100000 && fabsf(dir[i])<=1))return false;}
	Math::Vector3d n(dir);if(fabsf(n.length()-1)>.0001f)return false;
	point=Math::Vector3d(pos);normal=n;error.clear();return true;
}
bool alignHallFloorDepth(const Common::Array<float> &receiver,const Common::Array<float> &mask,
		Common::Array<float> &baked,HallFloor &floor,Common::String &error,const Common::Array<float> *support) {
	error="Original hall floor depth cannot be aligned";
	if((receiver.size()!=kScenePixels && receiver.size()!=800*600) || mask.size()!=receiver.size() || baked.size()!=receiver.size() || (support && support->size()!=receiver.size()))return false;
	Common::Array<uint> samples;
	const uint stride=MAX(97U,uint(receiver.size()/4948));
	for(uint i=0;i<receiver.size();i+=stride)if(receiver[i]>0 && receiver[i]<1 && mask[i]+.00001f>=receiver[i] && baked[i]>.9f && baked[i]<1)samples.push_back(i);
	if(samples.size()<64)return false;
	double bestScale=1,bestOffset=0;uint best=0;
	// Deterministic bounded robust fit: props/walls within the receiver's
	// projection must not determine, or be rewritten by, the floor mapping.
	for(uint a=0;a<samples.size();a+=MAX(1U,uint(samples.size()/24)))for(uint b=a+1;b<samples.size();b+=MAX(1U,uint(samples.size()/24))) {
		const uint x=samples[a],y=samples[b];const double delta=receiver[y]-receiver[x];if(fabs(delta)<.0002)continue;
		const double scale=(baked[y]-baked[x])/delta,offset=baked[x]-scale*receiver[x];
		if(!(scale>.8 && scale<1.2 && fabs(offset)<.2))continue;
		uint count=0;for(uint i:samples)count+=fabs(baked[i]-(offset+scale*receiver[i]))<.000025;
		if(count>best){best=count;bestScale=scale;bestOffset=offset;}
	}
	if(best<MAX(32U,uint(samples.size()/4)))return false;
	// Centered least squares avoids cancellation for normalized Z near one.
	double mx=0,my=0;uint count=0;for(uint i:samples)if(fabs(baked[i]-(bestOffset+bestScale*receiver[i]))<.000025){mx+=receiver[i];my+=baked[i];++count;}
	mx/=count;my/=count;double xx=0,xy=0;
	for(uint i:samples)if(fabs(baked[i]-(bestOffset+bestScale*receiver[i]))<.000025){const double x=receiver[i]-mx;xx+=x*x;xy+=x*(baked[i]-my);}
	if(!(xx>1e-12))return false;bestScale=xy/xx;bestOffset=my-bestScale*mx;
	HallFloor result=floor;result.coverage.resize(receiver.size());result.support.resize(receiver.size());result.corrected=0;
	Common::Array<float> next=baked;
	for(uint i=0;i<receiver.size();++i){const bool visible=receiver[i]>0 && receiver[i]<1 && mask[i]+.00001f>=receiver[i] && fabs(baked[i]-(bestOffset+bestScale*receiver[i]))<.000025;
		const float plane=support ? (*support)[i] : receiver[i];
		const bool supported=plane>0 && plane<1 && mask[i]+.00001f>=plane && fabs(baked[i]-(bestOffset+bestScale*plane))<.000025;
		result.coverage[i]=visible;result.support[i]=supported;if(supported){next[i]=plane;++result.corrected;}
	}
	if(result.corrected<1000)return false;
	result.depthScale=bestScale;result.depthOffset=bestOffset;result.active=true;floor=result;baked=next;error.clear();return true;
}
static bool readFloorResource(Common::SeekableReadStream &file,const ArcIndex &archive,const Common::String &name,uint32 type,Common::Array<byte> &bytes,Common::String &error) {
	for(uint i=0;i<archive.entries().size();++i)if(archive.entries()[i].path==name && archive.entries()[i].type==type)return archive.readEntry(file,i,bytes,error);
	error="Original floor reflection resource absent: "+name;return false;
}
bool prepareHallFloor(Common::SeekableReadStream &roomFile,const ArcIndex &roomArchive,
		Common::SeekableReadStream &cutFile,const ArcIndex &cutArchive,uint cut,const RoomCamera &camera,
		Common::Array<float> &depth,HallFloor &floor,Common::String &error) {
	HallFloor next;
	// The upper wall mirror and other rooms need their own material/pass
	// validation. This profile is the hall's five original marble-floor views.
	if(cut!=0 && cut!=1 && cut!=5 && cut!=6 && cut!=7){floor=next;return true;}
	Common::Array<byte> bytes;SceneTimeline timeline;
	if(!readFloorResource(roomFile,roomArchive,"scheduler\\filter\\r106",0x4c0db839,bytes,error) || !decodeSceneTimeline(bytes,timeline,error))return false;
	bool alpha=false;for(const auto &track:timeline.tracks)if(track.name=="mMirrorBlendAlpha"){
		bool applied=false;if(alpha || !sceneTimelineFloat(track,0,-1,next.alpha,applied) || !applied || !(next.alpha>=0 && next.alpha<=1))return false;alpha=true;
	}
	if(!alpha){error="Hall mirror blend control absent";return false;}
	if(!readFloorResource(cutFile,cutArchive,Common::String::format("scr\\st01\\r106\\r106%02u",cut),0x3ada2f17,bytes,error))return false;
	CutScreenParams screen;if(!decodeCutScreenParams(bytes,screen,error) || !screen.mirrorModel)return false;
	next.maskEnabled=READ_LE_UINT32(bytes.data()+20)!=0;
	const Common::String name=Common::String::format("room\\shd\\st01\\r106\\r106%02um",cut);
	SceneMesh receiver,mask,collision;
	if(!readFloorResource(cutFile,cutArchive,Common::String::format("room\\msd\\st01\\r106\\r106%02u",cut),0x3991981e,bytes,error) || !decodeMirrorPlane(bytes,next.point,next.normal,error) ||
	   !readFloorResource(cutFile,cutArchive,name,0x58a15856,bytes,error) || !decodePlayerMesh(bytes,receiver,error))return false;
	if(next.maskEnabled && (!readFloorResource(cutFile,cutArchive,name+"ask",0x58a15856,bytes,error) || !decodePlayerMesh(bytes,mask,error)))return false;
	if(fabsf(next.normal.x())>.000001f || fabsf(next.normal.y()-1)>.000001f || fabsf(next.normal.z())>.000001f){error="Unsupported hall floor mirror orientation";return false;}
	if(!readFloorResource(roomFile,roomArchive,"room\\sbc\\st01\\r106\\r106",0x51fc779f,bytes,error) || !decodeCollisionMesh(bytes,collision,error))return false;
	SceneMesh support=collision;support.triangles.clear();
	for(const auto &triangle:collision.triangles){bool level=true;for(uint i:triangle.vertex)level &= fabsf(collision.vertices[i].y()-next.point.y())<.01f;if(level && triangle.surfaceNormal.y()>.9f)support.triangles.push_back(triangle);}
	if(support.triangles.empty()){error="Original hall ground support absent";return false;}
	// The receiver's authored 1.49-unit depth bias is for the original mirror
	// pass. Use its X/Z footprint at the explicit MSD support plane for native Z.
	const uint width=depth.size()==kScenePixels ? kSceneWidth : (depth.size()==800*600 ? 800U : 0U);
	const uint height=depth.size()==kScenePixels ? kSceneHeight : (depth.size()==800*600 ? 600U : 0U);
	if(!width){error="Invalid hall floor depth dimensions";return false;}
	for(auto &vertex:receiver.vertices)vertex.y()=next.point.y();
	Graphics::Surface scratch;scratch.create(width,height,Graphics::PixelFormat::createFormatRGBA32());
	Common::Array<float> receiverDepth,maskDepth,supportDepth;receiverDepth.resize(width*height);maskDepth.resize(width*height);supportDepth.resize(width*height);
	for(float &z:receiverDepth)z=1;for(float &z:maskDepth)z=1;for(float &z:supportDepth)z=1;
	RoomProjection projection(camera,width,height);
	drawPlayer(scratch,receiver,projection,Math::Vector3d(),0,receiverDepth);
	if(next.maskEnabled)drawPlayer(scratch,mask,projection,Math::Vector3d(),0,maskDepth);
	drawPlayer(scratch,support,projection,Math::Vector3d(),0,supportDepth);scratch.free();
	if(!alignHallFloorDepth(receiverDepth,maskDepth,depth,next,error,&supportDepth))return false;
	floor=next;return true;
}
bool compositeHallReflection(const Graphics::Surface &reflection,const Common::Array<float> &depth,const HallFloor &floor,Graphics::Surface &world) {
	const uint rw=uint(MAX<int16>(0,reflection.w)),rh=uint(MAX<int16>(0,reflection.h));
	if(!reflection.getPixels() || !world.getPixels() || !floor.active || !rw || !rh || floor.coverage.size()!=rw*rh || world.w%rw || world.h%rh || uint(world.w)/rw!=uint(world.h)/rh || reflection.format!=world.format || world.format.bytesPerPixel!=4 || depth.size()!=rw*rh)return false;
	const uint scale=uint(world.w)/rw;if(!scale || scale>2 || !(floor.alpha>=0 && floor.alpha<=1))return false;
	const uint alpha=uint(floor.alpha*255+.5f);
	for(uint y=0;y<rh;++y)for(uint x=0;x<rw;++x)if(floor.coverage[y*rw+x] && depth[y*rw+x]<1) {
		byte r,g,b;reflection.format.colorToRGB(READ_UINT32(reflection.getBasePtr(x,y)),r,g,b);
		for(uint dy=0;dy<scale;++dy)for(uint dx=0;dx<scale;++dx){const uint px=x*scale+dx,py=y*scale+dy;byte br,bg,bb;
			world.format.colorToRGB(READ_UINT32(world.getBasePtr(px,py)),br,bg,bb);
			WRITE_UINT32(world.getBasePtr(px,py),world.format.RGBToColor((r*alpha+br*(255-alpha)+127)/255,(g*alpha+bg*(255-alpha)+127)/255,(b*alpha+bb*(255-alpha)+127)/255));
		}
	}
	return true;
}
} }
