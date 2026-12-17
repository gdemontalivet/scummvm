/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/cabinlegresource.h"
#include "engines/reevengi/hd/room.h"
#include "engines/reevengi/hd/cabinitems.h"
#include "engines/reevengi/hd/sound.h"
#include "engines/reevengi/hd/enemy.h"
#include "common/endian.h"

namespace Reevengi {
namespace HD {

Math::Vector3d rotatePickupLocal(const RoomPickup &pickup,const Math::Vector3d &point) {
	const float x=point.x()*cosf(pickup.roll)-point.y()*sinf(pickup.roll);
	const float y=point.x()*sinf(pickup.roll)+point.y()*cosf(pickup.roll);
	return Math::Vector3d(x,y*cosf(pickup.pitch)-point.z()*sinf(pickup.pitch),y*sinf(pickup.pitch)+point.z()*cosf(pickup.pitch));
}

namespace {

struct FieldSchema { Common::String name; uint type, size; };
struct Property {
	Common::String name;
	uint type = 0;
	Common::Array<byte> bytes;
	Common::Array<uint> children;
};
struct Object { Common::Array<Property> properties; };

// A bounded reader for the inline XFS v15 object subset used by CCH/ADR.
// References, inheritance and arbitrary executable properties are unsupported.
class Xfs {
public:
	Common::Array<Object> objects;
	bool load(const Common::Array<byte> &data,bool flamesOnly=false,bool studyFlames=false) {
		_flamesOnly=flamesOnly;
		_studyFlames=studyFlames;
		_data = &data;
		if (data.size() < 28 || READ_BE_UINT32(data.data()) != MKTAG('X', 'F', 'S', 0) || READ_LE_UINT16(data.data() + 4) != 15)
			return false;
		const uint classes = READ_LE_UINT32(data.data() + 16), count = READ_LE_UINT32(data.data() + 8);
		const uint64 start = uint64(READ_LE_UINT32(data.data() + 20)) + 24;
		if (!classes || classes > 64 || !count || count > 4096 || 24 + classes * 4 > start || start >= data.size()) return false;
		for (uint c = 0; c < classes; ++c) {
			const uint64 offset = uint64(READ_LE_UINT32(data.data() + 24 + c * 4)) + 24;
			if (offset < 24 + classes * 4 || offset + 8 > start) return false;
			const uint fields = READ_LE_UINT32(data.data() + offset + 4);
			if (fields > 64 || offset + 8 + fields * 24 > start) return false;
			Common::Array<FieldSchema> schema;
			for (uint f = 0; f < fields; ++f) {
				const byte *record = data.data() + offset + 8 + f * 24;
				const uint64 name = uint64(READ_LE_UINT32(record)) + 24;
				if (name >= start) return false;
				const void *end = memchr(data.data() + name, 0, MIN<uint64>(64, start - name));
				if (!end) return false;
				FieldSchema field;
				field.name = Common::String((const char *)data.data() + name);
				field.type = READ_LE_UINT16(record + 4); field.size = READ_LE_UINT16(record + 6);
				uint expected = 0;
				switch (field.type) {
				case 3: case 4: case 8: case 0xa004: expected = 1; break;
				case 5: case 9: expected = 2; break;
				case 1: case 2: case 6: case 10: case 12: case 14: case 15: case 0x2001: case 0x8006: case 0x800c: case 0x810e: case 0x9106: case 0xa002: expected = 4; break;
				case 7: case 0x2040: expected = 8; break;
				case 20: expected = 16; break;
				case 19: expected = 64; break;
				case 35: expected = 12; break;
				default: return false;
				}
				if (field.size != expected) return false;
				schema.push_back(field);
			}
			_classes.push_back(schema);
		}
		_at = start;
		uint root;
		return readObject(root, 0, data.size()) && root == 0 && _at == data.size() && objects.size() == count;
	}

private:
	const Common::Array<byte> *_data = nullptr;
	bool _flamesOnly=false;
	bool _studyFlames=false;
	Common::Array<Common::Array<FieldSchema> > _classes;
	uint64 _at = 0;
	bool readObject(uint &index, uint depth, uint64 parentEnd) {
		if (depth > 16 || objects.size() >= 4096 || _at + 8 > parentEnd) return false;
		const byte *data = _data->data();
		const uint tag = READ_LE_UINT16(data + _at), id = READ_LE_UINT16(data + _at + 2);
		const uint32 length = READ_LE_UINT32(data + _at + 4);
		const uint64 end = _at + 4 + length;
		if (!(tag & 1) || (tag >> 1) >= _classes.size() || id != objects.size() || length < 4 || end > parentEnd) return false;
		_at += 8;
		index = objects.size();
		objects.push_back(Object());
		Object object;
		const Common::Array<FieldSchema> &schema = _classes[tag >> 1];
		for (uint f = 0; f < schema.size(); ++f) {
			if (_at + 4 > end) return false;
			const uint32 count = READ_LE_UINT32(data + _at);
			_at += 4;
			if (count > 4096) return false;
			Property property;
			property.name = schema[f].name; property.type = schema[f].type;
			if (property.type == 1 || property.type == 2 || property.type == 0xa002 || property.type == 0x2001) {
				for (uint c = 0; c < count; ++c) {
					uint child;
					if (!readObject(child, depth + 1, end)) return false;
					property.children.push_back(child);
				}
			} else if (property.type == 0x810e) {
				for (uint c = 0; c < count; ++c) {
					if (_at >= end) return false;
					const byte *nul = (const byte *)memchr(data+_at,0,MIN<uint64>(129,end-_at));
					if (!nul) return false;
					for (const byte *p=data+_at;p<=nul;++p) property.bytes.push_back(*p);
					_at = nul-data+1;
				}
			} else {
				const uint size = count * schema[f].size;
				if (_at + size > end) return false;
				property.bytes.resize(size);
				if (size) memcpy(property.bytes.data(), data + _at, size);
				_at += size;
			}
			object.properties.push_back(property);
			if(_flamesOnly && property.name=="mMainEffId" && property.type==14 && property.bytes.size()==4){
				const uint32 id=READ_LE_UINT32(property.bytes.data());
				if(id!=0x1003038 && id!=0x1003138 && id!=0x1003632 && id!=0x1003832 && !(_studyFlames && id==0x1003238)){
					for(const auto &field:schema)if(field.type==1 || field.type==2 || field.type==0xa002)return false;
					_at=end;objects[index]=object;return true;
				}
			}
		}
		if (_at != end) return false;
		objects[index] = object;
		return true;
	}
};

static const Property *field(const Object &object, const char *name, uint type) {
	for (uint i = 0; i < object.properties.size(); ++i)
		if (object.properties[i].name == name && object.properties[i].type == type) return &object.properties[i];
	return nullptr;
}

static bool scalar(const Object &object, const char *name, uint type, uint64 &value) {
	const Property *p = field(object, name, type);
	const uint size = type == 7 ? 8 : (type == 5 || type == 9) ? 2 : (type == 3 || type == 4 || type == 8) ? 1 : 4;
	if (!p || p->bytes.size() != size) return false;
	value = 0;
	for (uint i = 0; i < size; ++i) value |= uint64(p->bytes[i]) << (i * 8);
	return true;
}

static const Object *child(const Xfs &xfs, const Object &object, const char *name, uint type = 1) {
	const Property *p = field(object, name, type);
	return p && p->children.size() == 1 ? &xfs.objects[p->children[0]] : nullptr;
}

static bool polygon(const Object &object, Common::Array<Math::Vector2d> &points, float maximum=100000) {
	const Property *p = field(object, "mPointTbl", 0x2040);
	if (!p || p->bytes.size() < 24 || p->bytes.size() > 256 * 8 || p->bytes.size() % 8) return false;
	for (uint i = 0; i < p->bytes.size(); i += 8) {
		const float x = READ_LE_FLOAT32(p->bytes.data() + i), z = READ_LE_FLOAT32(p->bytes.data() + i + 4);
		if (!(x >= -maximum && x <= maximum && z >= -maximum && z <= maximum)) return false;
		points.push_back(Math::Vector2d(x, z));
	}
	return true;
}

} // namespace

bool decodeCabinLegDefinition(const Common::Array<byte>&data,CabinLegDefinition&out,Common::String&error){
 error="Malformed/unsupported original three-joint IK definition";Xfs x;if(!x.load(data)||x.objects.size()!=17)return false;
 const uint64 schema=uint64(READ_LE_UINT32(data.data()+24))+24;
 if(READ_LE_UINT32(data.data()+schema)!=0x5a7fea62)return false;
 const auto&o=x.objects[0];if(o.properties.size()!=43)return false;CabinLegDefinition s;uint64 v;
 const auto integer=[&](const char*n,uint type,uint64 expected){return scalar(o,n,type,v)&&v==expected;};
 const auto number=[&](const Object&obj,const char*n,float&f){uint64 bits;if(!scalar(obj,n,12,bits))return false;const uint32 b=bits;memcpy(&f,&b,4);return f>=-1e9f&&f<=1e9f;};
 if(!integer("mQuality",0x9106,2)||!integer("mPri",6,1000)||!integer("mID",6,0)||!integer("mUseScale",3,1)||!integer("mJointNum",10,3)||!integer("mDir",10,4)||!integer("mUp",10,2)||!integer("mFitDir",10,1)||!integer("mFitUp",10,2))return false;
 s.quality=2;s.priority=1000;
 for(const char*n:{"mEffectorLimitEnable","mEffectorTargetModel","mEffectorTargetModelEnable","mUpVectorTargetModel","mUpVectorTargetModelEnable"})if(!integer(n,3,0))return false;
 for(const char*n:{"mEffLimitMode","mCollisionMode","mEffectorBehavior","mLimitCoord"})if(!integer(n,10,0))return false;
 if(!integer("mJointLimitMode",10,1)||!integer("mCenterRefJntNo",10,0xffffffffU)||!integer("mEffectorControl",6,0)||!integer("mEffectorTargetJointNo",6,0)||!integer("mUpVectorTargetJointNo",6,0))return false;
 for(const char*n:{"mEffPitchMin","mEffPitchMax","mEffRotMin","mEffRotMax","mEffDistMin","mEffDistMax"}){float f;if(!number(o,n,f))return false;}
 for(const char*n:{"mJointLimitEnable","mCollisionEnable","mFit","mGroundDistAdapt"}){
  if(!scalar(o,n,3,v)||v>1)return false;
  if(!strcmp(n,"mJointLimitEnable"))s.jointLimits=v;else if(!strcmp(n,"mCollisionEnable"))s.collision=v;else if(!strcmp(n,"mFit"))s.profile.fit=v;else s.ground.adaptDistance=v;
 }
 if(!number(o,"mHeelOffset",s.ground.heelOffset)||!number(o,"mHeelHeight",s.ground.height)||!number(o,"mCheckGroundLengthUpper",s.ground.upper)||!number(o,"mCheckGroundLengthLower",s.ground.lower)||!number(o,"mGroundLevel",s.ground.groundLevel))return false;
 if(s.ground.height<0)s.ground.height=0;
 for(const char*n:{"mLimitCoordOffset","mCenterPosOffset","mTransScale","mOffsetMat"}){
  const uint type=!strcmp(n,"mLimitCoordOffset")?20:!strcmp(n,"mOffsetMat")?19:35;const auto*p=field(o,n,type);const uint count=type==20?4:type==19?16:3;if(!p||p->bytes.size()!=count*4)return false;
  for(uint k=0;k<count;++k){const float value=READ_LE_FLOAT32(p->bytes.data()+4*k),expected=type==19?(k%5==0?1.f:0.f):!strcmp(n,"mTransScale")?1.f:0.f;if(value!=expected)return false;}
 }
 const auto*j=field(o,"mJoint",0x2001);if(!j||j->children.size()!=16)return false;
 for(uint k=0;k<16;++k){const auto&obj=x.objects[j->children[k]];if(obj.properties.size()!=6||!scalar(obj,"mJntNo",10,v))return false;CabinLegJointDefinition d;d.selector=v;
  if(!number(obj,"mRotMin",d.minimum)||!number(obj,"mRotMax",d.maximum)||!number(obj,"mOffset",d.offset)||!number(obj,"mScaleOffset",d.scale)||!scalar(obj,"mReverse",3,v)||v>1)return false;d.reverse=v;
  if(k<3){if(d.selector>255||d.minimum>d.maximum)return false;s.joints[k]=d;}
  else if(d.selector!=0xffffffffU||d.minimum||d.maximum||d.offset||d.scale!=1||d.reverse)return false;
 }
 if(s.joints[0].selector==s.joints[1].selector||s.joints[0].selector==s.joints[2].selector||s.joints[1].selector==s.joints[2].selector)return false;
 s.bound=s.profile.definitionBound=true;out=s;error.clear();return true;
}

bool decodeRoomReverb(const Common::Array<byte>&data,Common::Array<RoomReverbEntry>&out,Common::String&error){
 error="Malformed original room reverb table";Xfs xfs;if(!xfs.load(data))return false;
 const auto*list=field(xfs.objects[0],"mParam.mData",0x2001);if(!list||list->children.size()!=126)return false;
 Common::Array<RoomReverbEntry> next;
 for(uint id:list->children){const auto&o=xfs.objects[id];uint64 preset;const auto*level=field(o,"OutputLevel",0x800c);
  if(!scalar(o,"mReverbID",6,preset)||!level||level->bytes.size()!=4)return false;
  RoomReverbEntry entry;entry.preset=uint32(preset);
  if(!roomReverbGain4CE770(READ_LE_FLOAT32(level->bytes.data()),entry.outputGain))return false;
  next.push_back(entry);
 }
 out=next;error.clear();return true;
}
bool decodeRoomSoundMaps(const Common::Array<byte> &data,Common::Array<RoomSoundMap> &maps,Common::String &error){
 error="Malformed room RMS sound map";Xfs xfs;if(!xfs.load(data))return false;
 const Property *entries=field(xfs.objects[0],"mpArray",0xa002);if(!entries || entries->children.size()>64)return false;
 Common::Array<RoomSoundMap> next;
 for(uint id:entries->children){const Object &object=xfs.objects[id];uint64 type,cue;
  const Object *list=child(xfs,object,"mMapParam");
  if(!list || !scalar(object,"mSeType",6,type) || !scalar(object,"mReqNo",6,cue) || type>3 || cue>65535)return false;
  const Property *values=field(*list,"mpArray",0xa002);if(!values || values->children.empty() || values->children.size()>257)return false;
  RoomSoundMap map;map.type=type;map.cue=cue;
  for(uint settingId:values->children){const Object &value=xfs.objects[settingId];uint64 cut,pan;
   const Property *gain=field(value,"Volume",0x800c);
   if(!scalar(value,"mCutNo",10,cut) || !scalar(value,"mPan",6,pan) || pan>127 || !gain || gain->bytes.size()!=4)return false;
   RoomSoundSetting setting;setting.cut=int32(cut);setting.pan=pan;setting.gainDb=READ_LE_FLOAT32(gain->bytes.data());
   if(setting.cut< -1 || setting.cut>255 || !(setting.gainDb>=-96 && setting.gainDb<=0))return false;
   for(const auto &prior:map.settings)if(prior.cut==setting.cut)return false;
   map.settings.push_back(setting);
  }
  for(const auto &prior:next)if(prior.type==map.type && prior.cue==map.cue)return false;
  next.push_back(map);
 }
 maps=next;error.clear();return true;
}

bool decodeRoomFlames(const Common::Array<byte> &data,Common::Array<RoomFlame> &flames,Common::String &error,bool study){
	error="Malformed room flame placement table";Xfs xfs;if(!xfs.load(data,true,study))return false;
	const Object *header=child(xfs,xfs.objects[0],"mHeader"),*list=child(xfs,xfs.objects[0],"mDataList");uint64 count;
	if(!header || !list || !scalar(*header,"mDatas",5,count))return false;
	const Property *entries=field(*list,"mpArray",0xa002);if(!entries || count!=entries->children.size())return false;
	Common::Array<RoomFlame> next;
	for(uint index:entries->children){const Object &object=xfs.objects[index];uint64 id,cut,color,blend,loop,flipX,flipY;
		if(!scalar(object,"mMainEffId",14,id))return false;
		if(id!=0x1003038 && id!=0x1003138 && id!=0x1003632 && id!=0x1003832 && !(study && id==0x1003238))continue;
		if(!scalar(object,"mCutNo",10,cut) || !scalar(object,"mColor",15,color) || !scalar(object,"mBlendState",6,blend) ||
		   !scalar(object,"mLoopFrame",6,loop) || !scalar(object,"mIsFlipLR",3,flipX) || !scalar(object,"mIsFlipUD",3,flipY))return false;
		RoomFlame flame;flame.effect=id;flame.cut=int32(cut);flame.color=color;flame.blend=blend;flame.loop=loop;flame.flipX=flipX;flame.flipY=flipY;
		const auto vector=[&](const char *name,Math::Vector3d &out)->bool{const Property *p=field(object,name,20);if(!p || p->bytes.size()!=16)return false;
			out=Math::Vector3d(READ_LE_FLOAT32(p->bytes.data()),READ_LE_FLOAT32(p->bytes.data()+4),READ_LE_FLOAT32(p->bytes.data()+8));return out.length()<100000;};
		const Property *speed=field(object,"mDeltaTimeCoef",12),*alpha=field(object,"mAlphaRate",12);
		if(!vector("mPos",flame.position) || !vector("mScale",flame.scale) || !vector("mAngle",flame.angle) || !speed || speed->bytes.size()!=4 || !alpha || alpha->bytes.size()!=4)return false;
		flame.speed=READ_LE_FLOAT32(speed->bytes.data());flame.alpha=READ_LE_FLOAT32(alpha->bytes.data());
		if(flame.cut<-1 || flame.cut>255 || !(flame.speed>=0 && flame.speed<=10 && flame.alpha>=0 && flame.alpha<=1 && flame.scale.x()!=0 && flame.scale.y()>0))return false;
		next.push_back(flame);
	}
	flames=next;error.clear();return true;
}

bool decodeEventMessageCues(const Common::Array<byte> &data,Common::Array<EventMessageCue> &cues,Common::String &error) {
	error="Unsupported or malformed event message cues";
	Xfs xfs; if (!xfs.load(data)) return false;
	const Object &root=xfs.objects[0];
	const Object *header=child(xfs,root,"mHeader"),*list=child(xfs,root,"mDataList");
	uint64 quality,version,count,autoDelete;
	if (!header || !list || !scalar(root,"mQuality",0x9106,quality) || !scalar(*header,"mVersion",6,version) || version ||
		!scalar(*header,"mDatas",5,count) || count>1024 || !scalar(*list,"mAutoDelete",3,autoDelete) || autoDelete>1) return false;
	const Property *entries=field(*list,"mpArray",0xa002);
	if (!entries || entries->children.size()!=count) return false;
	Common::Array<EventMessageCue> result;
	for (uint index:entries->children) {
		const Object &entry=xfs.objects[index]; uint64 frame,message,cut,force;
		if (!scalar(entry,"mOfsFrame",10,frame) || !scalar(entry,"mMessageNo",10,message) ||
			!scalar(entry,"mCutNo",6,cut) || !scalar(entry,"mIsForce",3,force) || force>1) return false;
		EventMessageCue cue; cue.frame=int32(uint32(frame)); cue.message=int32(uint32(message)); cue.cut=uint32(cut); cue.force=force!=0;
		result.push_back(cue);
	}
	cues=result; error.clear(); return true;
}

bool beginEventMessages(const Common::Array<EventMessageCue> &cues,EventMessageClock &clock) {
	if (cues.empty() || cues.size()>1024) return false;
	EventMessageClock next; next.execute=true; clock=next; return true;
}

bool advanceEventMessages(const Common::Array<EventMessageCue> &cues,uint32 eventCut,
	float frameStep,uint32 messageMode,EventMessageClock &clock,EventMessageAction &action) {
	if (cues.size()>1024 || !(frameStep>=0 && frameStep<=10000) || !(clock.timer>=0 && clock.timer<=1.0e12f)) return false;
	EventMessageClock next=clock; EventMessageAction result;
	if (next.execute && next.focus<cues.size()) {
		const EventMessageCue &cue=cues[next.focus];
		if (next.previousCut!=eventCut) {
			next.timer=0; ++next.cutChanges; next.previousCut=eventCut;
		}
		volatile float timer=next.timer+frameStep;
		if (!(timer<=1.0e12f)) return false;
		next.timer=timer;
		if (float(cue.frame)<=next.timer && next.cutChanges==cue.cut) {
			result.consumed=true;
			result.requested=messageMode==0 || (messageMode==1 && cue.force);
			result.message=cue.message;
			++next.focus;
		}
	}
	clock=next; action=result; return true;
}

bool decodeRouteGraph(const Common::Array<byte> &data, RouteGraph &graph, Common::String &error) {
	error="Unsupported or malformed RTP route graph";
	Xfs xfs; if (!xfs.load(data)) return false;
	const Object &root=xfs.objects[0];
	const Object *header=child(xfs,root,"mHeader"), *points=child(xfs,root,"mPointDataList"),
		*lines=child(xfs,root,"mLineDataList"), *next=child(xfs,root,"mNextDataList");
	uint64 magic,version,mapped,pointCount,lineCount,nextCount;
	if (!header || !points || !lines || !next || !scalar(*header,"mMagic",6,magic) || magic!=0x00525450 ||
	    !scalar(*header,"mVersion",6,version) || version || !scalar(*header,"mMapped",5,mapped) || mapped ||
	    !scalar(*header,"mPointNum",5,pointCount) || pointCount>32 || !scalar(*header,"mLineNum",5,lineCount) || lineCount>1024 ||
	    !scalar(*header,"mNextNum",5,nextCount) || nextCount!=pointCount*pointCount) return false;
	const Property *pp=field(*points,"mpArray",0xa002), *lp=field(*lines,"mpArray",0xa002), *np=field(*next,"mpArray",0xa002);
	if (!pp || !lp || !np || pp->children.size()!=pointCount || lp->children.size()!=lineCount || np->children.size()!=nextCount) return false;
	RouteGraph parsed;
	for (uint i=0;i<pointCount;++i) {
		const Object &object=xfs.objects[pp->children[i]]; RoutePoint point; uint64 flags,floor,first,count;
		const Property *pos=field(object,"mPos",20), *radius=field(object,"mRadius2",12);
		if (!scalar(object,"mFlag",5,flags) || !scalar(object,"mFloor",9,floor) || !scalar(object,"mOffLine",5,first) ||
		    !scalar(object,"mLineNum",5,count) || first+count>lineCount || !pos || pos->bytes.size()!=16 || !radius || radius->bytes.size()!=4) return false;
		float values[4];
		for (uint j=0;j<4;++j) { values[j]=READ_LE_FLOAT32(pos->bytes.data()+j*4); if (!(fabsf(values[j])<=100000)) return false; }
		point.radiusSquared=READ_LE_FLOAT32(radius->bytes.data());
		if (!(point.radiusSquared>=0 && point.radiusSquared<=1e10f)) return false;
		point.flags=flags; point.floor=int16(floor); point.firstLine=first; point.lineCount=count;
		point.position=Math::Vector3d(values[0],values[1],values[2]); parsed.points.push_back(point);
	}
	bool adjacent[32][32]={};
	for (uint i=0;i<lineCount;++i) {
		const Object &object=xfs.objects[lp->children[i]]; RouteLine line; uint64 flags,start,end;
		const Property *distance=field(object,"mDist",12);
		if (!scalar(object,"mFlag",5,flags) || !scalar(object,"mStart",8,start) || !scalar(object,"mEnd",8,end) ||
		    start>=pointCount || end>=pointCount || start==end || !distance || distance->bytes.size()!=4) return false;
		line.flags=flags; line.start=start; line.end=end; line.distance=READ_LE_FLOAT32(distance->bytes.data());
		if (!(line.distance>=0 && line.distance<=1000000)) return false;
		adjacent[start][end]=true; parsed.lines.push_back(line);
	}
	for (uint i=0;i<pointCount;++i) {
		const RoutePoint &point=parsed.points[i];
		for (uint j=0;j<point.lineCount;++j) if (parsed.lines[point.firstLine+j].start!=i) return false;
	}
	for (uint i=0;i<nextCount;++i) {
		uint64 value;
		if (!scalar(xfs.objects[np->children[i]],"mNextNo",8,value) || (int8(value)!=-1 && value>=pointCount)) return false;
		parsed.next.push_back(int8(value));
	}
	// A declared path must reach its destination through actual directed
	// edges within the point count. This also bounds runtime hop following.
	for (uint from=0;from<pointCount;++from) for (uint to=0;to<pointCount;++to) {
		if (parsed.next[from*pointCount+to]<0) continue;
		uint at=from, steps=0;
		while (at!=to && steps++<pointCount) {
			const int hop=parsed.next[at*pointCount+to];
			if (hop<0 || !adjacent[at][hop]) return false;
			at=hop;
		}
		if (at!=to || parsed.next[to*pointCount+to]!=int(to)) return false;
	}
	graph=parsed; error.clear(); return true;
}

bool decodeEnemySpawns(const Common::Array<byte> &data, EnemySpawns &spawns, Common::String &error) {
	error="Unsupported or malformed EMS enemy patterns";
	Xfs xfs; if (!xfs.load(data)) return false;
	const Object &root=xfs.objects[0];
	const Object *header=child(xfs,root,"mHeader"), *patterns=child(xfs,root,"mPatternList"),
		*records=child(xfs,root,"mDataList"), *areas=child(xfs,root,"mAreaList");
	uint64 magic,version,patternCount,dataCount,areaCount;
	if (!header || !patterns || !records || !areas || !scalar(*header,"mMagic",6,magic) || magic!=MKTAG('E','M','S',0) ||
	    !scalar(*header,"mVersion",6,version) || version!=0 || !scalar(*header,"mPatterns",5,patternCount) || patternCount>64 ||
	    !scalar(*header,"mDatas",5,dataCount) || dataCount>256 || !scalar(*header,"mAreas",5,areaCount) || areaCount>128) return false;
	const Property *patternList=field(*patterns,"mpArray",0xa002), *dataList=field(*records,"mpArray",0xa002), *areaList=field(*areas,"mpArray",0xa002);
	if (!patternList || !dataList || !areaList || patternList->children.size()!=patternCount || dataList->children.size()!=dataCount || areaList->children.size()!=areaCount) return false;
	EnemySpawns parsed;
	for (uint i=0;i<patternCount;++i) {
		const Object &object=xfs.objects[patternList->children[i]];
		uint64 count,first,resources;
		const Property *ids=field(object,"mIdTbl.mData",0xa004);
		if (!scalar(object,"mIdNum",5,resources) || resources>4 || !scalar(object,"mTopDataNo",5,first) ||
		    !scalar(object,"mEmNum",5,count) || first+count>dataCount || !ids || ids->bytes.size()!=4) return false;
		EnemyPattern pattern; pattern.first=first; pattern.count=count; pattern.resourceCount=resources;
		memcpy(pattern.resources,ids->bytes.data(),4); parsed.patterns.push_back(pattern);
	}
	const auto vector=[&](const Object &object, const char *name, Math::Vector3d &out) {
		const Property *p=field(object,name,20); if (!p || p->bytes.size()!=16) return false;
		float values[4];
		for (uint j=0;j<4;++j) { values[j]=READ_LE_FLOAT32(p->bytes.data()+j*4); if (!(values[j]>=-100000 && values[j]<=100000)) return false; }
		out=Math::Vector3d(values[0],values[1],values[2]); return true;
	};
	for (uint i=0;i<dataCount;++i) {
		const Object &object=xfs.objects[dataList->children[i]];
		EnemySpawn spawn; uint64 index,type,number,setting,flags,first,count,hp;
		if (!vector(object,"mPos",spawn.position) || !vector(object,"mAng",spawn.angles) || !scalar(object,"mIdx",4,index) || index>=4 ||
		    !scalar(object,"mType",4,type) || !scalar(object,"mNumber",8,number) || !scalar(object,"mSet",4,setting) ||
		    !scalar(object,"mFlag",6,flags) || !scalar(object,"mAreas",5,count) || !scalar(object,"mTopAreaNo",5,first) ||
		    first+count>areaCount || !scalar(object,"mHp_set",4,hp)) return false;
		spawn.index=index; spawn.type=type; spawn.number=int8(number); spawn.setting=setting; spawn.flags=flags;
		spawn.firstArea=first; spawn.areaCount=count; spawn.hpSetting=hp; parsed.spawns.push_back(spawn);
	}
	for (uint i=0;i<areaCount;++i) {
		const Object &object=xfs.objects[areaList->children[i]]; EnemyArea area; uint64 enabled,type,floor,height,flags;
		const Property *points=field(object,"mXz.mData",0x2040);
		if (!scalar(object,"mBe_flag",4,enabled) || enabled>1 || !scalar(object,"mType",4,type) || !scalar(object,"mFloor",8,floor) ||
		    !scalar(object,"mHeight",4,height) || !scalar(object,"mFlag",6,flags) || !points || points->bytes.size()!=32) return false;
		for (uint j=0;j<4;++j) {
			const float x=READ_LE_FLOAT32(points->bytes.data()+j*8), z=READ_LE_FLOAT32(points->bytes.data()+j*8+4);
			if (!(x>=-100000 && x<=100000 && z>=-100000 && z<=100000)) return false;
			area.points.push_back(Math::Vector2d(x,z));
		}
		area.enabled=enabled; area.type=type; area.floor=int8(floor); area.height=height; area.flags=flags; parsed.areas.push_back(area);
	}
	spawns=parsed; error.clear(); return true;
}

bool decodeCameraRegions(const Common::Array<byte> &data, uint cameras, Common::Array<CameraRegion> &regions, Common::String &error) {
	regions.clear(); error = "Unsupported or malformed XFS camera regions";
	Xfs xfs;
	if (!xfs.load(data)) return false;
	const Object *header = child(xfs, xfs.objects[0], "mpHeader"), *array = child(xfs, xfs.objects[0], "mpData");
	uint64 magic, version, cuts;
	if (!header || !array || !scalar(*header, "mMagic", 6, magic) || magic != MKTAG('2', 'H', 'C', 'C') ||
	    !scalar(*header, "mVersion", 6, version) || version != 0 || !scalar(*header, "mCuts", 6, cuts)) return false;
	const Property *items = field(*array, "mpArray", 0xa002);
	// Script-driven later scenes (r50d/r515) legitimately have no automatic
	// switching regions. Their camera controller is separate from this table.
	if (!items || cuts > items->children.size()) return false;
	Common::Array<CameraRegion> result;
	// Later records belong to the separate mInses/mShds/mMils sections;
	// their polygons must not be used as fallback camera-switch regions.
	for (uint i = 0; i < cuts; ++i) {
		const Object &object = xfs.objects[items->children[i]];
		CameraRegion region;
		uint64 enabled, cut;
		if (!scalar(object, "mBe_flag", 5, enabled) || !scalar(object, "mCut_no", 5, cut) || cut >= cameras ||
		    !scalar(object, "mNFloor", 7, region.floors) || !scalar(object, "mNBFloor", 7, region.belowFloors) || !polygon(object, region.polygon)) return false;
		region.enabled = (enabled & 1) != 0; region.cut = cut;
		result.push_back(region);
	}
	regions = result; error.clear(); return true;
}

bool decodeDoors(const Common::Array<byte> &data, Common::Array<RoomDoor> &doors, Common::String &error) {
	doors.clear(); error = "Unsupported or malformed XFS door regions";
	Xfs xfs;
	if (!xfs.load(data)) return false;
	const Property *items = field(xfs.objects[0], "mpArray", 0xa002);
	if (!items) return false;
	Common::Array<RoomDoor> result;
	for (uint i = 0; i < items->children.size(); ++i) {
		const Object &object = xfs.objects[items->children[i]];
		const Object *area = child(xfs, object, "mAreaHitData");
		RoomDoor door;
		uint64 enabled, type, floor, height, stage, room, cut, key, page;
		const Property *pos = field(object, "mPos", 20), *yaw = field(object, "mAngY", 12);
		if (!area || !scalar(*area, "mBe_flag", 4, enabled) || !scalar(*area, "mType", 4, type) || type != 17 ||
		    !scalar(*area, "mFloor", 8, floor) || !scalar(*area, "mHeight", 4, height) || !polygon(*area, door.polygon) ||
		    !scalar(object, "mStage", 4, stage) || !scalar(object, "mRoom", 4, room) || !scalar(object, "mCut", 8, cut) || cut >= 128 ||
		    !scalar(object, "mKey", 4, key) || !scalar(object, "mPage", 6, page) || !pos || pos->bytes.size() != 16 || !yaw || yaw->bytes.size() != 4) return false;
		door.enabled = (enabled & 1) != 0; door.floor = int8(floor); door.height = height;
		door.stage = stage; door.room = room; door.cut = cut; door.key = key; door.page = page;
		door.destination.set(READ_LE_FLOAT32(pos->bytes.data()), READ_LE_FLOAT32(pos->bytes.data() + 4), READ_LE_FLOAT32(pos->bytes.data() + 8));
		door.yaw = READ_LE_FLOAT32(yaw->bytes.data());
		if (!(door.destination.x() >= -100000 && door.destination.x() <= 100000 && door.destination.y() >= -100000 && door.destination.y() <= 100000 &&
		      door.destination.z() >= -100000 && door.destination.z() <= 100000 && door.yaw >= -100 && door.yaw <= 100)) return false;
		result.push_back(door);
	}
	doors = result; error.clear(); return true;
}

bool decodeRoomEvents(const Common::Array<byte> &data, Common::Array<RoomEvent> &events, Common::String &error) {
	events.clear(); error = "Unsupported or malformed XFS room events";
	Xfs xfs;
	if (!xfs.load(data)) return false;
	const Property *items = field(xfs.objects[0], "mpArray", 0xa002);
	if (!items) return false;
	Common::Array<RoomEvent> result;
	for (uint i = 0; i < items->children.size(); ++i) {
		const Object &object = xfs.objects[items->children[i]];
		const Object *area = child(xfs, object, "mAreaHitData");
		RoomEvent event;
		uint64 enabled, type, floor, height, operation, number, value;
		if (!area || !scalar(*area,"mBe_flag",4,enabled) || !scalar(*area,"mType",4,type) ||
		    !scalar(*area,"mFloor",8,floor) || !scalar(*area,"mHeight",4,height) || !polygon(*area,event.polygon) ||
		    !scalar(object,"mType",4,operation) || !scalar(object,"mNo",5,number) || !scalar(object,"mVal",4,value)) return false;
		for (uint w = 0; w < 3; ++w) {
			uint64 v;
			if (!scalar(object,Common::String::format("mWork%u",w).c_str(),6,v)) return false;
			event.work[w] = v;
		}
		event.enabled = (enabled & 1) != 0; event.areaType = type; event.floor = int8(floor); event.height = height;
		event.type = operation; event.number = number; event.value = value;
		result.push_back(event);
	}
	events = result; error.clear(); return true;
}

bool pickupAvailable(const RoomPickup &pickup, const ProgressState &progress) {
 if((pickup.collectedBit==463 || (pickup.item==53 && pickup.collectedBit==107)) && !(progress.campaign.get(1,50) && progress.campaign.get(1,51) && progress.campaign.get(1,52) && progress.campaign.get(1,53)))return false;
	if(!originalPickupAllowed(pickup.sourceMask,progress.supplyDifficulty,progress.character))return false;
	if(pickup.item==44 && progress.character==1)return false;
	if(pickup.item==34 && pickup.collectedBit>=194 && pickup.collectedBit<=198 && progress.campaign.get(1,102))return false;
	if (pickup.item==78 && pickup.collectedBit==128 && (!progress.campaign.get(0,97) || progress.campaign.get(0,98) || progress.campaign.get(0,99))) return false;
 if(pickup.item==78&&pickup.collectedBit==129&&(!progress.campaign.get(1,41)||progress.campaign.get(1,42)||(progress.campaign.get(0,97)&&!progress.campaign.get(0,98)&&!progress.campaign.get(0,99))))return false;
	return !progress.campaign.get(3,pickup.collectedBit) &&
		(pickup.gateBank==~0U || progress.campaign.get(pickup.gateBank,pickup.gateBit));
}
bool bindRoomPickups(uint stage, uint room, const Common::Array<RoomEvent> &events,
		Common::Array<RoomPickup> &pickups, Common::String &error, uint difficulty, uint character) {
	pickups.clear(); error.clear();
	if(difficulty>3 || character>1){error="Unknown supply difficulty or character";return false;}
 if(stage==3&&room==0x14)return bindCabinWorldItems(events,pickups,error);
 if(stage==4&&room==7){
  if(events.size()!=7||!events[6].enabled||events[6].type!=4||events[6].number||events[6].areaType!=17||events[6].polygon.size()!=4){error="Original Residence001 Key pickup region differs";return false;}
  //4C1520 ->481CB0(49,C2B99C,1,366,6,18hex), relative to AEV6.
  RoomPickup key;key.item=49;key.quantity=1;key.collectedBit=366;key.event=6;key.sourceFlags=0x18;
  key.position=Math::Vector3d(-5.599999904632568f,133.1999969482422f,26.5f);
  for(const auto&p:events[6].polygon)key.position+=Math::Vector3d(p.getX()*.25f,0,p.getY()*.25f);
  key.position.y()+=events[6].floor*50.f;pickups.push_back(key);return true;
 }
 if(stage==2 && room==0x1c){
  if(events.size()!=12 || events[3].type!=4 || events[4].type!=4 || events[6].type!=4){error="Original kitchen pickup regions differ";return false;}
  const uint area[]={3,4,6},items[]={112,44,17},collected[]={83,100,97},masks[]={0x33,0x37,0x31},flags[]={0,0x18,0x10};
  const Math::Vector3d offset[]={Math::Vector3d(-45.3f,103.6f,16.3f),Math::Vector3d(48.3f,135.5f,-10.3f),Math::Vector3d(-9.9f,100,10.9f)};
  const float yaw[]={-1.7453292608261108f,-.6981317400932312f,.6981317400932312f};
  for(uint i=0;i<3;++i){if(i==1 && character)continue;if(!originalPickupAllowed(masks[i],difficulty,character))continue;
   RoomPickup p;p.item=items[i];p.quantity=i==2 ? 15:1;p.collectedBit=collected[i];p.event=area[i];p.sourceMask=masks[i];p.sourceFlags=flags[i];p.position=offset[i];p.yaw=yaw[i];
   for(const auto &v:events[p.event].polygon)p.position+=Math::Vector3d(v.getX()*.25f,events[p.event].floor*12.5f,v.getY()*.25f);pickups.push_back(p);
  }return true;
 }
 if(stage==2 && room==10){
  if(events.size()!=17 || events[13].type!=4 || events[13].number!=1 || events[13].polygon.size()!=4){error="Original specimen Wind Crest area differs";return false;}
  //4b0f60 ->481c40: item57, quantity1, collected138, AEV13,
  // relative C298D0=(11.3,165,0), yaw0, flags10 (no sparkle).
  RoomPickup crest;crest.item=57;crest.quantity=1;crest.collectedBit=138;crest.event=13;crest.sourceFlags=0x10;crest.gateBank=1;crest.gateBit=79;
  crest.position=Math::Vector3d(198.0325164794922f,165,-394.6488037109375f);pickups.push_back(crest);return true;
 }
 if(stage==2 && room==9){
  // cRoom209 shared4b0d40 plus Chris4b0cd0. Ink Ribbons are appended by
  // their existing binding; keep all four collected identities separate.
  if(events.size()!=9){error="Original bedroom item region count differs";return false;}
  const uint indices[]={6,3,5};for(uint i=0;i<3;++i){const auto &area=events[indices[i]];if(area.type!=4 || area.number || area.areaType!=(i==1 ? 1U:17U) || area.polygon.size()!=4){error="Original bedroom item region differs";return false;}}
  for(uint i=0;i<3;++i){RoomPickup p;p.event=indices[i];p.item=i==0 ? 101:i==1 ? 34:44;p.quantity=1;p.collectedBit=i==0 ? 186:i==1 ? 188:189;p.sourceMask=i==0 ? 0x33:0x37;p.sourceFlags=i==0 ? 0:i==1 ? 1:0x18;
   p.hasModel=i!=0; // Original67b150/67ecc0 is the generic, model-less box pickup.
   p.position=i==0 ? Math::Vector3d(-10.5f,57,0):i==1 ? Math::Vector3d():Math::Vector3d(-1.8000000715255737f,116,-1.7000000476837158f);p.yaw=i==2 ? .7853981852531433f:0;
   for(const auto &point:events[p.event].polygon)p.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);p.position.y()+=events[p.event].floor*50.f;
   if(originalPickupAllowed(p.sourceMask,difficulty))pickups.push_back(p);
  }return true;
 }
 if(stage==2 && room==0x10){
  if(events.size()!=6 || events[0].type!=4 || events[0].areaType!=17 || events[0].polygon.size()!=4 || events[4].type!=4 || events[4].areaType!=17 || events[4].polygon.size()!=4){error="Original attic item regions differ";return false;}
  // cRoom2104b3df0 ->481c40 ->4819e0: item127, quantity1,
  // collected17, AEV0, absolute flags1c, group13. The initializer does
  // not gate this pickup on intro1/9 or Yawn defeat2/30.
  RoomPickup mask;mask.item=127;mask.quantity=1;mask.collectedBit=17;mask.event=0;mask.sourceFlags=0x1c;
  mask.position=Math::Vector3d(-179.5f,100.5f,-506.6000061035156f);mask.yaw=.5199999809265137f;pickups.push_back(mask);
  // Chris mask33 (Jill's separate branch uses31), quantity6,
  // collected20, AEV4, absolute flags44; no sparkle bit8.
  if(originalPickupAllowed(0x33,difficulty)){RoomPickup shells;shells.item=18;shells.quantity=6;shells.collectedBit=20;shells.event=4;shells.sourceMask=0x33;shells.sourceFlags=0x44;
   shells.position=Math::Vector3d(-246.40000915527344f,152.5f,540);pickups.push_back(shells);
  }
  return true;
 }
 if(stage==2 && room==5){
  if(events.size()!=18 || events[6].type!=4 || events[6].number!=103 || events[6].polygon.size()!=4 || events[17].type || events[17].number!=6){error="Original armory Jewelry Box area differs";return false;}
  //4af160: item103, collected322, AEV6, relative c295b0 withX tilt.
  // Its enclosing examination17 invokes the original item6 callback.
  RoomPickup p;p.item=103;p.quantity=1;p.collectedBit=322;p.event=17;p.gateBank=1;p.gateBit=134;p.pitch=.05235987901687622f;p.position=Math::Vector3d(69.20999908f,128,-3.667607784f);
  for(auto v:events[6].polygon)p.position+=Math::Vector3d(v.getX()*.25f,events[6].floor*12.5f,v.getY()*.25f);pickups.push_back(p);return true;
 }
 if(stage==1 && room==0x17){
  if(events.size()!=8 || events[7].type!=4 || events[7].polygon.size()!=4){error="Original gallery Death Mask area differs";return false;}
  //4abe80: item128, quantity1, collected323, AEV7, relativeflags19.
  RoomPickup mask;mask.item=128;mask.quantity=1;mask.collectedBit=323;mask.event=7;mask.sourceFlags=0x19;mask.pitch=float(-M_PI/2);
  mask.position.y()=events[7].floor*50.f;for(auto v:events[7].polygon)mask.position+=Math::Vector3d(v.getX()*.25f,0,v.getY()*.25f);
  pickups.push_back(mask);return true;
 }
 if(stage==1 && room==13){
  if(events.size()!=8 || events[4].type!=4 || events[7].type!=4){error="Original tiger reward regions differ";return false;}
  for(uint i=0;i<2;++i){RoomPickup p;p.item=i ? 93:18;p.quantity=i ? 1:6;p.collectedBit=i ? 345:321;p.event=i ? 7:4;p.sourceFlags=4;p.gateBank=1;p.gateBit=i ? 132:133;
   p.position=Math::Vector3d(-27.3f,100.098175f,i ? 21.74f:-21.74f);p.yaw=i ? -2.076941967f:-.977384388f;p.scale=i ? 1:.7f;pickups.push_back(p);
  }return true;
 }
 if(stage==1 && room==12){
  if(events.size()!=12){error="Original greenhouse pickup region count differs";return false;}
  const uint indices[]={0,1,4,5,6,8};const float heights[]={45,45,45,75,75,109.3f},offsets[]={-17,-16,-14,20,25,20.8f};
  for(uint i=0;i<6;++i){const auto &area=events[indices[i]];if(area.type!=4 || area.polygon.size()!=4){error="Original greenhouse pickup region differs";return false;}
   RoomPickup p;p.item=i==5 ? 126:34;p.quantity=1;p.collectedBit=194+i;p.event=indices[i];p.sourceFlags=i==5 ? 12:128;
   // Event106 handles the wall examination atAEV7 before enabling
   // the separate take region8; the native confirmation shares that reach.
   if(i==5){p.event=7;p.position=Math::Vector3d(-274.7f,109.3f,20.8f);p.yaw=float(M_PI/2);p.gateBank=1;p.gateBit=103;}
   else {p.position=Math::Vector3d(0,heights[i],offsets[i]);for(const auto &point:area.polygon)p.position+=Math::Vector3d(point.getX()*.25f,area.floor*12.5f,point.getY()*.25f);if(i==1)p.yaw=float(M_PI/2);if(i==4)p.yaw=float(-M_PI/2);}
   pickups.push_back(p);
  }return true;
 }
 if(stage==1 && room==20){
  if(events.size()!=15 || events[12].type!=4 || events[12].polygon.size()!=4){error="Original chemical pickup area differs";return false;}
  RoomPickup p;p.item=76;p.quantity=1;p.collectedBit=136;p.event=12;p.position=Math::Vector3d(-23.9f,41.7f,33.7f);
  for(const auto &point:events[12].polygon)p.position+=Math::Vector3d(point.getX()*.25f,events[12].floor*12.5f,point.getY()*.25f);pickups.push_back(p);return true;
 }
 if(stage==1 && room==8){
  if(events.size()!=10 || events[3].type!=4 || events[4].type!=4 || events[3].polygon.size()!=4 || events[4].polygon.size()!=4){error="Original corridor hidden-item areas differ";return false;}
  // 4a4a80: mask33/item17/15/192 atAEV3, unconditional112/1/193 atAEV4.
  for(uint i=0;i<2;++i){RoomPickup item;item.event=3+i;item.item=i ? 112 : 17;item.quantity=i ? 1 : 15;item.collectedBit=192+i;item.sourceMask=i ? 0x37 : 0x33;item.sourceFlags=0x11;item.yaw=float(M_PI/2);item.position=Math::Vector3d(0,.699999988079071f,0);
   for(const auto &point:events[item.event].polygon)item.position+=Math::Vector3d(point.getX()*.25f,events[item.event].floor*12.5f,point.getY()*.25f);
   pickups.push_back(item);
  }return true;
 }
 if(stage==1 && room==7){
  if(events.size()!=13 || events[0].type!=4 || events[0].number!=82 || events[0].polygon.size()!=4){error="Original Art Room dagger area differs";return false;}
  RoomPickup dagger;dagger.item=112;dagger.quantity=1;dagger.collectedBit=82;dagger.event=0;dagger.sourceFlags=8;dagger.position=Math::Vector3d(0,100,0);
  for(const auto &p:events[0].polygon)dagger.position+=Math::Vector3d(p.getX()*.25f,events[0].floor*12.5f,p.getY()*.25f);
  pickups.push_back(dagger);return true;
 }
 if(stage==1 && room==9){
  if(events.size()!=15 || events[8].type!=4 || events[8].number!=77 || events[8].polygon.size()!=4){error="Original bathtub key area differs";return false;}
  // Source601d80/4a5c90: Chris item44, quantity1, collected77, AEV8,
  // relative offset cd1590/cb93a0, yaw0, glint flag8.
  RoomPickup key;key.item=44;key.quantity=1;key.collectedBit=77;key.event=8;key.sourceFlags=8;key.gateBank=1;key.gateBit=37;key.position=Math::Vector3d(0,26.5f,-30);
  for(const auto &p:events[8].polygon)key.position+=Math::Vector3d(p.getX()*.25f,events[8].floor*12.5f,p.getY()*.25f);
  pickups.push_back(key);return true;
 }
 if(stage==2 && room==4){
  if(events.size()<=5 || events[5].type!=4 || events[5].polygon.size()!=4){error="Original Wooden Mount pickup region differs";return false;}
  // cRoom2044aebad..4aec17: item108, collected38, AEV5, absolute flag4.
  RoomPickup mount;mount.item=108;mount.quantity=1;mount.collectedBit=38;mount.event=5;mount.sourceFlags=4;
  mount.position=Math::Vector3d(270.29998779296875f,109.4000015258789f,-440.1000061035156f);mount.yaw=1.8300000429153442f;mount.pitch=float(M_PI/2);pickups.push_back(mount);return true;
 }
 if(stage==2 && room==11){
  // cRoom20b4b1770: unconditional green331, Easy/VeryEasy red333/green370.
  if(events.size()!=12){error="Original study herb region count differs";return false;}
  const uint indices[]={0,2,10},bits[]={331,333,370};
  for(uint i=0;i<3;++i){const auto &area=events[indices[i]];
   if(events.size()!=12 || area.type!=4 || area.polygon.size()!=4){error="Original study herb regions differ";pickups.clear();return false;}
   RoomPickup herb;herb.item=i==1 ? 35 : 34;herb.quantity=1;herb.collectedBit=bits[i];herb.event=indices[i];herb.sourceMask=i ? 0x31 : 0x37;herb.sourceFlags=1;
   for(const auto &point:area.polygon)herb.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);herb.position.y()=area.floor*50.f;
   if(originalPickupAllowed(herb.sourceMask,difficulty))pickups.push_back(herb);
  }return true;
 }
 if(stage==1 && room==2){
  if(events.empty() || !events[0].enabled || events[0].type!=4 || events[0].number!=64 || events[0].areaType!=17 || events[0].polygon.size()!=4){error="Original Broken Shotgun pickup area differs";return false;}
  // cRoom1024a19b0: item75, one object, bank3/64, AEV0,
  // source relative offset cb8a50 and explicit Z rotation pi/2.
  RoomPickup gun;gun.item=75;gun.quantity=1;gun.collectedBit=64;gun.event=0;gun.roll=float(M_PI/2);
  gun.position=Math::Vector3d(.5f,events[0].floor*50.f+88.30000305175781f,18.899999618530273f);
  for(const auto &point:events[0].polygon)gun.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);
  pickups.push_back(gun);return true;
 }
 if((stage==1 && room==0x0e) || (stage==2 && room==7)) {
  // Source4a91d0 ammunition;4b0410 Easy/VeryEasy stairwell herb.
  const bool ammo=stage==1;const uint index=ammo ? 2 : 13;
  if(events.size()<=index || !events[index].enabled || events[index].type!=4 || events[index].areaType!=(ammo ? 17U : 1U) || events[index].polygon.size()!=4){error="Original west-wing supply region differs";return false;}
  const auto &area=events[index];RoomPickup item;item.item=ammo ? 17 : 34;item.quantity=ammo ? 15 : 1;item.collectedBit=ammo ? 330 : 369;item.event=index;item.sourceFlags=ammo ? 0x10 : 1;item.sourceMask=ammo ? 0x37 : 0x31;
  item.position=ammo ? Math::Vector3d(-3.299999952316284f,53.400001525878906f,20.80000114440918f) : Math::Vector3d();item.position.y()+=area.floor*50.f;item.yaw=ammo ? 3.1415927410125732f : 0;
  for(const auto &point:area.polygon)item.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);
  if(originalPickupAllowed(item.sourceMask,difficulty))pickups.push_back(item);
  if(ammo){
   if(events.size()!=16 || events[7].type!=4 || events[7].polygon.size()!=4){error="Original Keeper closet reward area differs";return false;}
   //4a91d0: conditional masks17/27 select Chris's Old Key or Jill's
   // Battery Pack; AEV7 is revealed by event101, bank1/141.
   RoomPickup reward;reward.item=character ? 121:44;reward.quantity=1;reward.collectedBit=character ? 367:342;reward.event=7;
   reward.sourceMask=character ? 0x27:0x17;reward.sourceFlags=0x18;reward.gateBank=1;reward.gateBit=141;
   reward.position=Math::Vector3d(-19.5f,8.100000381469727f+events[7].floor*50.f,-16.700000762939453f);
   for(const auto &point:events[7].polygon)reward.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);
   if(originalPickupAllowed(reward.sourceMask,difficulty,character))pickups.push_back(reward);
  }
  return true;
 }

	if(stage==1 && room==0x12){
		// cRoom112 shared4aa740: handgun15/col349/AEV1 mask33,
		// green/col350/AEV2 mask33, green/col351/AEV3 unconditional.
		if(events.size()<4){error="Original stair-hall supply areas are absent";return false;}
		for(uint i=1;i<=3;++i){const RoomEvent &area=events[i];
			if(!area.enabled || area.type!=4 || area.number || area.areaType!=(i==1 ? 17U : 1U) || area.polygon.size()!=4){error="Original stair-hall supply area differs";pickups.clear();return false;}
			RoomPickup item;item.item=i==1 ? 17 : 34;item.quantity=i==1 ? 15 : 1;item.collectedBit=348+i;item.event=i;item.sourceMask=i==3 ? 0x37 : 0x33;
			item.position=i==1 ? Math::Vector3d(5,78.9000015258789f,15) : Math::Vector3d();item.position.y()+=area.floor*50.f;item.yaw=i==1 ? float(M_PI/2) : 0;
			for(const auto &point:area.polygon)item.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);
			if(originalPickupAllowed(item.sourceMask,difficulty))pickups.push_back(item);
		}return true;
	}
	if(stage==1 && room==15){
		if(events.size()!=16 || events[1].type!=4 || events[1].number!=65535 || events[1].areaType!=17 || events[1].polygon.size()!=4){error="Original piano-room music region differs";return false;}
		// cRoom10f4a9dae..4a9e1d creates item32 at AEV1/collected133,
		// then overrides the relative position with cb9dd0 and yawcb9de4.
		RoomPickup cover;cover.item=32;cover.quantity=1;cover.collectedBit=133;cover.event=1;
		cover.position=Math::Vector3d(327.1000061035156f,135,-210);cover.yaw=-1.9198622703552246f;
		pickups.push_back(cover);return true;
	}
	if(stage==2 && room==15){
		if(events.size()!=11 || events[1].type!=4 || events[1].number!=65 || events[1].areaType!=17 ||
		   events[4].type!=4 || events[4].number!=84 || events[6].type!=4 || events[6].number!=85 ||
		   events[1].polygon.size()!=4 || events[4].polygon.size()!=4 || events[6].polygon.size()!=4){error="Original dark-room pickup profile differs";return false;}
		// 4b3620: item129 is the generic67e990 model-less shelf pickup,
		// bank3/65 AEV1. Lighting enables its area; the shelf blocks access.
		RoomPickup score;score.item=129;score.quantity=1;score.collectedBit=65;score.event=1;score.hasModel=false;score.gateBank=1;score.gateBit=32;pickups.push_back(score);
		RoomPickup shells;shells.item=18;shells.quantity=6;shells.collectedBit=98;shells.event=4;shells.gateBank=1;shells.gateBit=32;shells.sourceMask=0x31;
		// Original 481e50: Easy/VeryEasy shells6, Normal handgun15;
		// Hard has neither. Both alternatives own the same collected bit.
		if(originalPickupAllowed(0x32,difficulty)){shells.item=17;shells.quantity=15;shells.sourceMask=0x32;}
		for(const Math::Vector2d &p:events[4].polygon)shells.position+=Math::Vector3d(p.getX()*0.25f,0,p.getY()*0.25f);
		if(originalPickupAllowed(shells.sourceMask,difficulty))pickups.push_back(shells);
		RoomPickup ammo;ammo.item=17;ammo.quantity=15;ammo.collectedBit=85;ammo.event=6;
		ammo.position=Math::Vector3d(6.900000095367432f,96.70000457763672f,-12.90000057220459f);ammo.yaw=0.9599311351776123f;
		for(const Math::Vector2d &p:events[6].polygon)ammo.position+=Math::Vector3d(p.getX()*0.25f,0,p.getY()*0.25f);
		pickups.push_back(ammo);return true;
	}
	if ((stage==1 && room==0) || (stage==2 && room==13)) {
		const uint count=stage==1 ? 1 : 2;
		for (uint i=0;i<count;++i) {
			const uint event=stage==1 ? 4 : i;
			if (events.size()<=event || !events[event].enabled || events[event].type!=4 || events[event].number || events[event].floor || events[event].height ||
			    events[event].areaType!=(stage==1 ? 17U : 1U) || events[event].polygon.size()!=4) { error="Richard quest item region differs from its initializer"; pickups.clear(); return false; }
			RoomPickup item; item.item=stage==1 ? 78 : 34; item.quantity=1; item.event=event; item.collectedBit=stage==1 ? 128 : 217+i;
			// Serum78 resolves to the generic model-less item class67e990,
			// not the event syringe prop i079p. It is taken from the cabinet.
			if (stage==1) { item.gateBank=0; item.gateBit=97; item.hasModel=false; }
			item.position=Math::Vector3d(0,events[event].floor*50,0);
			for (const Math::Vector2d &p:events[event].polygon) item.position+=Math::Vector3d(p.getX()*0.25f,0,p.getY()*0.25f);
			pickups.push_back(item);
		}
		return true;
	}
	if (stage==1 && room==6) {
		error="Handgun pickup region differs from the original hall return event";
		if (events.size()<=1) return false;
		const RoomEvent &event=events[1];
		if (!event.enabled || event.type!=4 || event.number || event.areaType!=17 || event.floor!=4 || event.height!=2 || event.polygon.size()!=4) return false;
		// Event 0x6d at 5ffa00: item 3, 15 loaded rounds, bank3 bit18,
		// AEV1, flags0x19, zero offset/yaw. Zero vectors are BSS, not
		// bytes beyond .data's file-backed range.
		RoomPickup gun; gun.item=3; gun.quantity=15; gun.collectedBit=18; gun.event=1;
		gun.sourceFlags=0x19; gun.gateBank=0; gun.gateBit=3;
		gun.position=Math::Vector3d(0,event.floor*50,0);
		for (const Math::Vector2d &p:event.polygon) gun.position+=Math::Vector3d(p.getX()*0.25f,0,p.getY()*0.25f);
		pickups.push_back(gun); error.clear(); return true;
	}
	if (stage==1 && room==0x18) {
		if(events.size()!=16 || !events[0].enabled || events[0].type!=4 || events[0].number || events[0].areaType!=1 || events[0].polygon.size()!=4){error="Original Fuel Canteen area differs";return false;}

		error="Storage-room Old Key region differs from its recovered initializer";
		if (events.size()<=3) return false;
		const RoomEvent &event=events[3];
		if (!event.enabled || event.type!=4 || event.number!=71 || event.areaType!=17 || event.polygon.size()!=4) return false;
		// cRoom118 0x4ac948..0x4ac969: item 44, quantity 1, flag 70,
		// AEV 3, flags 8, yaw 0. Placement is relative to the AEV center.
		RoomPickup key; key.item=44; key.quantity=1; key.collectedBit=70; key.event=3;
		key.sourceFlags=8; key.position=Math::Vector3d(24.9f,event.floor*50.0f+96.1f,15);
		for (const Math::Vector2d &p:event.polygon) { key.position.x()+=p.getX()*0.25f; key.position.z()+=p.getY()*0.25f; }
		pickups.push_back(key);
		if (events.size()<=9 || !events[9].enabled || events[9].type!=4 || events[9].number!=70 || events[9].areaType!=17 || events[9].polygon.size()!=4) { error="Storage-room ammunition region differs from its source initializer"; pickups.clear(); return false; }
		// 4ac905..4ac926: conditional mask0x31 permits Chris/config0;
		// item17, 15 rounds, collected71, AEV9, flags0x10 (relative).
		RoomPickup ammo; ammo.item=17; ammo.quantity=15; ammo.collectedBit=71; ammo.event=9;
		ammo.sourceMask=0x31;
		ammo.position=Math::Vector3d(-10,events[9].floor*50.0f+110.6f,-1.6f); ammo.yaw=-2.44346094f;
		for (const Math::Vector2d &p:events[9].polygon) { ammo.position.x()+=p.getX()*0.25f; ammo.position.z()+=p.getY()*0.25f; }
		if(originalPickupAllowed(ammo.sourceMask,difficulty))pickups.push_back(ammo);
		RoomPickup canteen;canteen.item=27;canteen.quantity=0;canteen.collectedBit=68;canteen.event=0;canteen.sourceFlags=0x11;
		canteen.position.y()=events[0].floor*50.f;for(const auto &point:events[0].polygon)canteen.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);
		pickups.push_back(canteen);
		error.clear(); return true;
	}
	if (stage==2 && room==3) {
		if (events.empty() || events[0].type!=4 || events[0].areaType!=1 || events[0].polygon.size()!=4) { error="Original balcony Collar area is missing"; return false; }
		// 4ae2f1 -> 481c80(24,1,215,0,9,19): AEV0, flags9.
		RoomPickup collar; collar.item=24; collar.quantity=1; collar.collectedBit=215; collar.event=0; collar.sourceFlags=9; collar.gateBank=1; collar.gateBit=112;
		pickups.push_back(collar); return true;
	}
	if (stage==2 && room==6) {
		error="Library whistle region differs from its recovered initializer";
		if (events.size()<=1) return false;
		const RoomEvent &event=events[1];
		if (!event.enabled || event.type!=4 || event.number || event.areaType!=17 || event.polygon.size()!=4) return false;
		// cRoom206 0x4b01f9..0x4b0220: item 96, quantity 1, bank 3
		// bit 124, AEV 1, flags 0x18. No absolute-position bit is set.
		RoomPickup whistle; whistle.item=96; whistle.quantity=1; whistle.collectedBit=124; whistle.event=1;
		whistle.sourceFlags=0x18; whistle.position=Math::Vector3d(5.6f,event.floor*50.0f+96,-24.6f);
		for (const Math::Vector2d &p:event.polygon) { whistle.position.x()+=p.getX()*0.25f; whistle.position.z()+=p.getY()*0.25f; }
		pickups.push_back(whistle); error.clear(); return true;
	}
	if (stage==1 && room==0x0b) {
		error="Graveyard book script region differs from its recovered binding";
		if (events.size()<=5 || !events[3].enabled || events[3].type!=0 || events[3].number!=1 ||
		    events[3].areaType!=17 || events[3].polygon.size()!=4 || events[5].type!=10 || events[5].number!=2) return false;
		// cRoom10b 0x4a79ff creates item 22 with absolute placement flag
		// 0x4, quantity 1, collected bit 106, and runtime item event 4.
		// The enclosing examination script (event 105 / 0x603810) is
		// reached through AEV 3 and temporarily enables that item handler.
		RoomPickup book; book.item=22; book.quantity=1; book.collectedBit=106; book.event=3;
		book.position=Math::Vector3d(344.1f,109.1f,-4158.6f); book.yaw=book.pitch=-float(M_PI/2);
  pickups.push_back(book);
  if(events.size()!=30 || events[17].type || events[17].number!=7 || events[19].type || events[19].number!=8 || events[22].type!=10 || events[22].number!=16 || events[29].type!=4){error="Original crypt encounter/reward regions differ";return false;}
  //604c80/4a7c80: source reward is offered through examination19,
  // whose callback invokes item handler20. Keep the original item transform.
  RoomPickup reward;reward.item=53;reward.quantity=1;reward.collectedBit=107;reward.event=19;reward.sourceFlags=0x15;reward.sourceMask=0x37;reward.gateBank=2;reward.gateBit=166;
  reward.position=Math::Vector3d(181.1340027f,11.7f,-4173.300293f);reward.yaw=-float(M_PI/2);reward.pitch=-1.483529f;pickups.push_back(reward);
  RoomPickup ammo;ammo.item=difficulty==2 ? 17:18;ammo.quantity=difficulty==2 ? 15:6;ammo.collectedBit=463;ammo.event=29;ammo.sourceFlags=9;ammo.sourceMask=difficulty==2 ? 0x34:0x33;
  ammo.position.y()=events[29].floor*50.f;for(const auto &point:events[29].polygon)ammo.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);pickups.push_back(ammo);
  if(events[23].type!=4 || events[23].areaType!=1 || events[23].polygon.size()!=4){error="Original graveyard/gallery shared mask area differs";return false;}
  //4a7680: the adjoining graveyard also presents the same mask, using
  // collected323. Either side must disappear after one actual acquisition.
  RoomPickup mask;mask.item=128;mask.quantity=1;mask.collectedBit=323;mask.event=23;mask.sourceFlags=8;
  mask.position.y()=events[23].floor*50.f;for(auto point:events[23].polygon)mask.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);pickups.push_back(mask);
  error.clear();return true;
	}
	if (stage == 2 && room == 0x14) {
		error = "Mirror corridor pickup region does not match the recovered initializer";
		if (events.size() <= 1) return false;
		const RoomEvent &event = events[1];
		if (!event.enabled || event.type != 4 || event.number || event.areaType != 17 || event.polygon.size() != 4) return false;
		// cRoom214 0x4b51ed..0x4b521b: item 21, quantity 1, bank 3
		// bit 0x69, AEV 1, flags 0x108, yaw 0. Mask 0x4 is clear, so the
		// original placement adds this offset to the four-corner AEV center.
		RoomPickup arrow; arrow.item = 21; arrow.quantity = 1; arrow.collectedBit = 0x69; arrow.event = 1;
		arrow.sourceFlags=0x108; arrow.position = Math::Vector3d(-61.5f,event.floor*50.0f+116.8f,41.3f);
		// 4b525c..4b5273 replaces X/Z after the item has been created.
		arrow.pitch=0.1745329350233078f;arrow.roll=2.356194496154785f;
		for (uint i = 0; i < 4; ++i) {
			arrow.position.x() += event.polygon[i].getX()*0.25f;
			arrow.position.z() += event.polygon[i].getY()*0.25f;
		}
		pickups.push_back(arrow);
		if (events.size()<=4 || !events[0].enabled || events[0].type!=4 || events[0].number || events[0].areaType!=17 || events[0].polygon.size()!=4) { error="Mirror-corridor ammunition region differs from source"; pickups.clear(); return false; }
		// 4b5180: item17 x15, collected99, AEV0, flags0x11.
		RoomPickup ammo; ammo.item=17; ammo.quantity=15; ammo.collectedBit=99; ammo.event=0; ammo.yaw=-0.610865235f;
		ammo.position=Math::Vector3d(39.6000023f,events[0].floor*50.0f,-50.1000023f);
		for (const Math::Vector2d &p:events[0].polygon) { ammo.position.x()+=p.getX()*0.25f; ammo.position.z()+=p.getY()*0.25f; }
		pickups.push_back(ammo);
		const uint indices[]={2,4}, bits[]={84,115};
		for (uint h=0;h<2;++h) {
			const RoomEvent &area=events[indices[h]];
			if (!area.enabled || area.type!=4 || area.number || area.areaType!=1 || area.polygon.size()!=4) { error="Mirror-corridor herb region differs from source"; pickups.clear(); return false; }
			// Original second herb is restricted to Easy/VeryEasy.
			RoomPickup herb; herb.item=34; herb.quantity=1; herb.collectedBit=bits[h]; herb.event=indices[h];
			herb.sourceMask=h ? 0x31 : 0x37;
			herb.position=Math::Vector3d(0,area.floor*50.0f,9.40000057f);
			for (const Math::Vector2d &p:area.polygon) { herb.position.x()+=p.getX()*0.25f; herb.position.z()+=p.getY()*0.25f; }
			if(originalPickupAllowed(herb.sourceMask,difficulty))pickups.push_back(herb);
		}
		error.clear(); return true;
	}
	if (stage != 1 || room != 5) return bindOutsidePickups(stage,room,events,pickups,error,difficulty);
	error = "Dining pickup region does not match the recovered room initializer";
	if (events.size() <= 15) return false;
	const RoomEvent &event = events[4];
	if (!event.enabled || event.type != 4 || event.number || event.areaType != 17 || event.polygon.size() != 4) return false;
	const RoomEvent &emblemEvent = events[15];
	if (!emblemEvent.enabled || emblemEvent.type != 9 || emblemEvent.number != 2 || emblemEvent.areaType != 17 || emblemEvent.polygon.size() != 4) return false;
	RoomPickup ribbon;
	// cRoom105 at 0x4a30b4 -> cItemSet 0x481c40; flag bank 3 bit 0xb1.
	// Placement 0x481f70/0x482010 adds the source offset to the AEV center.
	ribbon.item = 68; ribbon.quantity = 3; ribbon.collectedBit = 0xb1; ribbon.event = 4;
	ribbon.position = Math::Vector3d(-33.4f,event.floor*50.0f+80,0);
	for (uint i = 0; i < 4; ++i) {
		ribbon.position.x() += event.polygon[i].getX()*0.25f;
		ribbon.position.z() += event.polygon[i].getY()*0.25f;
	}
	pickups.push_back(ribbon);
	// The decorative Emblem object (room slot 2) uses 0x481f10, not the
	// generic pickup creator. Event identifier 2 is registered to callback
	// 203; its take/place path owns original bank-3 bit 0x84.
	RoomPickup emblem; emblem.item = 69; emblem.quantity = 1; emblem.collectedBit = 0x84; emblem.event = 15;
	emblem.position = Math::Vector3d(-940,180,2); emblem.yaw = float(M_PI/2);
	pickups.push_back(emblem);
	const RoomEvent &keyArea=events[8];
	if(!keyArea.enabled || keyArea.type!=4 || keyArea.areaType!=17 || keyArea.polygon.size()!=4){pickups.clear();error="Original clock key region differs";return false;}
	RoomPickup key;key.item=47;key.quantity=1;key.collectedBit=131;key.event=8;key.gateBank=1;key.gateBit=77;
	key.sourceFlags=0x18;key.position=Math::Vector3d(10.5f,keyArea.floor*50.f+173,41);
	for(const auto &point:keyArea.polygon)key.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);
	pickups.push_back(key);
  if(events.size()<=10 || events[10].type!=4 || events[10].polygon.size()!=4){error="Original Blue Gemstone area differs";pickups.clear();return false;}
  RoomPickup gem;gem.item=73;gem.quantity=1;gem.collectedBit=130;gem.event=10;gem.gateBank=1;gem.gateBit=69;
  gem.sourceFlags=0x0d;gem.position=Math::Vector3d(-246.157958984375f,2,181.45980834960938f);gem.pitch=-.7853981852531433f;gem.scale=2.5f;pickups.push_back(gem);
	error.clear();return true;
}

static bool areaHeightMatches(int base, uint height, float y) {
	// Original rectangle hit test 0x46bb95: height zero skips the floor
	// filter. Otherwise the top band is exclusive. 0x499740 converts Y
	// using truncation toward zero after the original 0.125 bias.
	const int floor = int(y * 0.02f + 0.125f);
	return !height || (floor >= base && floor < base + int(height));
}

// Original room initializers, not a global supply multiplier. Keep existing
// room-specific pickups in place and append only these recovered item68 sets.
bool appendInkRibbonPickups(uint stage,uint room,const Common::Array<RoomEvent> &events,uint difficulty,Common::Array<RoomPickup> &pickups,Common::String &error){
 struct Profile {uint stage,room,count,event,type,number,bit,mask,flags;float x,y,z,yaw;int searchCut;};
 static const Profile profiles[]={
  // Piano shared4a9970: Easy/VeryEasy only, relative cb9e10/24.
  {1,15,16,2,4,0,178,0x31,0x18,-88,113,54,0,-1},
  // Shotgun room shared4ab660: Easy/Normal/VeryEasy, relative cba430/44.
  {1,22,11,8,4,0,211,0x33,0x10,0,70,0,1.5707963705062866f,-1},
  // r209 shared4b0d40, all ordinary difficulties, relative c29830.
  {2,9,9,0,4,0,187,0x37,0,6.099999904632568f,130,-27,0,-1},
  // 0x481830 searched rewards: absolute placements; high work2 word is
  // the close-up camera, not a lock or a player-animation identifier.
  {1,2,6,2,12,3,67,0x37,4,-107.57601928710938f,83.79661560058594f,142.67657470703125f,-3.1415927410125732f,3},
  {1,17,20,1,4,0,201,0x37,4,-410.8999938964844f,31.5f,-764.7999877929688f,0,4}
 };
 if(difficulty>3){error="Unknown Ink Ribbon difficulty";return false;}
 for(const auto &p:profiles){
  if(stage!=p.stage || room!=p.room)continue;
  if(events.size()!=p.count || events[p.event].type!=p.type || events[p.event].number!=p.number || events[p.event].areaType!=17 || events[p.event].polygon.size()!=4){error="Original Ink Ribbon area differs from its room initializer";return false;}
  if(!originalPickupAllowed(p.mask,difficulty)){error.clear();return true;}
  for(const auto &existing:pickups)if(existing.event==p.event || existing.collectedBit==p.bit){error="Duplicate or conflicting Ink Ribbon binding";return false;}
  RoomPickup ribbon;ribbon.item=68;ribbon.quantity=3;ribbon.collectedBit=p.bit;ribbon.event=p.event;ribbon.sourceMask=p.mask;ribbon.sourceFlags=p.flags;ribbon.yaw=p.yaw;ribbon.position=Math::Vector3d(p.x,p.y,p.z);
  if(!(p.flags&4)){ribbon.position.y()+=events[p.event].floor*50.f;for(const auto &point:events[p.event].polygon)ribbon.position+=Math::Vector3d(point.getX()*.25f,0,point.getY()*.25f);}
  ribbon.searchCut=p.searchCut;pickups.push_back(ribbon);break;
 }
 error.clear();return true;
}

bool insideAutomaticEvent(const RoomEvent &event, const Math::Vector3d &position) {
	return event.enabled && event.areaType==0 && areaHeightMatches(event.floor,event.height,position.y()) &&
		insidePolygon(event.polygon,position.x(),position.z());
}

bool canReachEvent(const RoomEvent &event, const Math::Vector3d &position, float yaw, float reach) {
	// Both observed rectangle variants carry the same X/Z polygon. Type 16
	// is used by the fireplace's item-use regions; type 17 by examination.
	if (!event.enabled || (event.areaType != 1 && event.areaType != 16 && event.areaType != 17) || !areaHeightMatches(event.floor,event.height,position.y())) return false;
	if (insidePolygon(event.polygon,position.x(),position.z())) return true;
	if (event.areaType==1) return false; // Floor pickup: enter its polygon; no wall-examination reach.
	// A short forward reach permits checking a wall-mounted object without
	// putting the player's capsule through the wall. This is a prototype rule.
	for (uint i = 0; i < event.polygon.size(); ++i) {
		const Math::Vector2d &a = event.polygon[i], &b = event.polygon[(i + 1) % event.polygon.size()];
		const Math::Vector2d edge = b - a, relative(position.x() - a.getX(),position.z() - a.getY());
		const float length = edge.getX()*edge.getX() + edge.getY()*edge.getY();
		if (length < 0.001f) continue;
		const float t = CLIP((relative.getX()*edge.getX() + relative.getY()*edge.getY())/length,0.0f,1.0f);
		const Math::Vector2d toward = a + edge*t - Math::Vector2d(position.x(),position.z());
		const float distance = sqrtf(toward.getX()*toward.getX() + toward.getY()*toward.getY());
		if (distance <= reach && toward.getX()*sinf(yaw) + toward.getY()*cosf(yaw) >= distance * 0.5f) return true;
	}
	return false;
}

bool decodeFootRegions(const Common::Array<byte> &data, Common::Array<FootRegion> &regions, Common::String &error) {
	regions.clear(); error = "Malformed XFS footstep regions"; Xfs xfs;
	if (!xfs.load(data)) return false;
	const Object *header = child(xfs,xfs.objects[0],"mFootHeader"), *list = child(xfs,xfs.objects[0],"mFootSeData");
	uint64 version, count;
	if (!header || !list || !scalar(*header,"mVersion",6,version) || !scalar(*header,"mTblSize",10,count)) return false;
	const Property *items = field(*list,"mpArray",0xa002);
	if (!items || items->children.size() != count) return false;
	// r100's original FSP is an empty, version-zero placeholder. It has
	// no authored surface overrides; populated version-zero layouts remain
	// unsupported rather than being interpreted as version one.
	if (!version) {
		uint64 headerSize, dataSize, dummy;
		if (count || !scalar(*header,"mHeaderSize",6,headerSize) || headerSize ||
		    !scalar(*header,"mDataSize",6,dataSize) || dataSize || !scalar(*header,"mDummy",6,dummy) || dummy) return false;
		error.clear(); return true;
	}
	if (version != 1) return false;
	Common::Array<FootRegion> result;
	for (uint i = 0; i < count; ++i) {
		const Object &item = xfs.objects[items->children[i]];
		const Object *area = child(xfs,item,"mAreaData"); uint64 enabled, type, cue; FootRegion region;
		// Five original rooms retain off-room FSP polygons beyond100000
		// (the corpus reaches449131.59375). Retain those authored regions;
		// rejecting one previously disabled all sounds in the destination.
		if (!area || !scalar(*area,"mBe_flag",4,enabled) || !scalar(*area,"mType",4,type) || (type != 0 && type != 1) ||
		    !polygon(*area,region.polygon,1000000) || !scalar(item,"mSeNo",6,cue) || cue > 65532 || !scalar(item,"mFloor2",7,region.floors)) return false;
		region.enabled = (enabled & 1) != 0; region.cue = cue; result.push_back(region);
	}
	regions = result; error.clear(); return true;
}

int footSurface(const Common::Array<FootRegion> &regions, const Math::Vector3d &position) {
	const int floor = int(floorf((position.y()+0.1f)/50)); int result = -1;
	if (floor < 0 || floor >= 64) return result;
	for (uint i = 0; i < regions.size(); ++i)
		if (regions[i].enabled && (regions[i].floors & (uint64(1)<<floor)) && insidePolygon(regions[i].polygon,position.x(),position.z())) result = regions[i].cue;
	return result;
}

bool decodeDoorSounds(const Common::Array<byte> &data, Common::Array<DoorSound> &doors, Common::String &error) {
	doors.clear(); error = "Malformed XFS door sound table"; Xfs xfs;
	if (!xfs.load(data)) return false;
	const Property *items = field(xfs.objects[0],"mpArray",0xa002); if (!items) return false;
	Common::Array<DoorSound> result;
	for (uint i = 0; i < items->children.size(); ++i) {
		const Object &item = xfs.objects[items->children[i]]; uint64 stage, room, nextStage, nextRoom, cue;
		if (!scalar(item,"mSrcStage",6,stage) || !scalar(item,"mSrcRoom",6,room) || !scalar(item,"mDestStage",6,nextStage) ||
		    !scalar(item,"mDestRoom",6,nextRoom) || !scalar(item,"mSeID",6,cue) || stage > 9 || nextStage > 9 || room > 255 || nextRoom > 255 || cue > 65535) return false;
		DoorSound sound; sound.stage = stage; sound.room = room; sound.destinationStage = nextStage; sound.destinationRoom = nextRoom; sound.cue = cue; result.push_back(sound);
	}
	doors = result; error.clear(); return true;
}

bool decodeDoorTransitions(const Common::Array<byte> &data, Common::Array<RetailDoorTransition> &doors, Common::String &error) {
	doors.clear(); error="Malformed XFS door transition table"; Xfs xfs;
	if (!xfs.load(data)) return false;
	const Property *items=field(xfs.objects[0],"mpArray",0xa002); if (!items) return false;
	Common::Array<RetailDoorTransition> parsed;
	for (uint i=0;i<items->children.size();++i) {
		const Object &item=xfs.objects[items->children[i]]; RetailDoorTransition d;
		const Property *model=field(item,"mModelName",0x810e);
		if (!model || model->bytes.empty() || model->bytes.size()>16 || model->bytes.back()!=0) return false;
		d.model=Common::String((const char*)model->bytes.data());
		if (model->bytes.size()!=d.model.size()+1) return false;
		if (!d.model.empty()) {
			if (d.model.size()!=5 || !d.model.hasPrefix("do")) return false;
			for (uint c=2;c<5;++c) if (d.model[c]<'0' || d.model[c]>'9') return false;
		}
		const char *names[]={"mSrcStage","mSrcRoom","mDestStage","mDestRoom","mSeID","mMotionNo","mDoorType","mCameraType","mCameraCutNo","mSeTime","mFlag"};
		uint *fields[]={&d.stage,&d.room,&d.destinationStage,&d.destinationRoom,&d.cue,&d.motion,&d.kind,&d.view,&d.camera,&d.soundFrame,&d.flags};
		for (uint f=0;f<ARRAYSIZE(names);++f) { uint64 value; if (!scalar(item,names[f],(f==6 || f==7 || f==10) ? 10 : 6,value) || value>65535) return false; *fields[f]=value; }
		const Property *angle=field(item,"mAngle",12);
		if (!angle || angle->bytes.size()!=4) return false;
		d.angle=READ_LE_FLOAT32(angle->bytes.data());
		if (d.stage>9 || d.destinationStage>9 || d.room>255 || d.destinationRoom>255 || d.kind>4 || d.view>1 || d.motion>255 || d.camera>255 ||
		    !(d.angle>=-360 && d.angle<=360)) return false;
		parsed.push_back(d);
	}
	doors=parsed; error.clear(); return true;
}

bool decodeEnemySignals(const Common::Array<byte> &data, Common::Array<Common::Array<EnemyModel::Signal> > &signals, Common::String &error) {
	error="Malformed or unsupported uEm10 MSL v5 commands";
	if (data.size()<8 || data.size()>16*1024*1024 || memcmp(data.data(),"MSL\0",4) || READ_LE_UINT32(data.data()+4)!=5) return false;
	Common::Array<Common::Array<EnemyModel::Signal> > parsed; parsed.resize(256); uint at=8, total=0;
	for (uint slot=0;slot<256;++slot) {
		if (uint64(at)+4>data.size()) return false;
		const uint present=READ_LE_UINT32(data.data()+at); at+=4;
		if (!present) continue;
		if (present!=1 || uint64(at)+28>data.size() || memcmp(data.data()+at,"XFS\0",4)) return false;
		const uint64 root=uint64(at)+24+READ_LE_UINT32(data.data()+at+20);
		if (root+8>data.size()) return false;
		const uint64 end=root+4+READ_LE_UINT32(data.data()+root+4);
		if (end<=at || end>data.size()) return false;
		Common::Array<byte> part; part.resize(end-at); memcpy(part.data(),data.data()+at,part.size()); Xfs xfs;
		if (!xfs.load(part)) return false;
		const Property *items=field(xfs.objects[0],"mpArray",0xa002); if (!items) return false;
		for (uint i=0;i<items->children.size();++i) {
			const Object &item=xfs.objects[items->children[i]]; uint64 frame;
			const Object *commands=child(xfs,item,"mCmdArray");
			if (!commands || !scalar(item,"mFrame",10,frame) || frame>10000 ||
			    (!parsed[slot].empty() && frame<=parsed[slot].back().frame)) return false;
			const Property *list=field(*commands,"mpArray",0xa002); if (!list || list->children.size()!=1) return false;
			const Object &command=xfs.objects[list->children[0]]; uint64 type, flags, sound, single;
			const Object *object=child(xfs,command,"mpObj",2);
			if (!object || !scalar(command,"mType",0x8006,type) || type!=0x317143b5 ||
			    !scalar(*object,"seq_free",4,flags) || !scalar(*object,"seq_se",4,sound) ||
			    !scalar(*object,"mSinglePlay",3,single) || single!=0 || ++total>100000) return false;
			EnemyModel::Signal signal; signal.frame=frame; signal.flags=flags; signal.sound=sound;
			parsed[slot].push_back(signal);
		}
		at=end;
	}
	if (at!=data.size()) return false;
	signals=parsed; error.clear(); return true;
}

bool decodeStepMarkers(const Common::Array<byte> &data, Common::Array<Common::Array<StepMarker> > &markers, Common::String &error, uint first, uint last) {
	markers.clear(); error = "Malformed or unsupported MSL v5 footstep markers";
	if (first>last || last>=256 || data.size() < 8 || READ_BE_UINT32(data.data()) != MKTAG('M','S','L',0) || READ_LE_UINT32(data.data()+4) != 5) return false;
	Common::Array<Common::Array<StepMarker> > result; result.resize(256); uint at = 8;
	for (uint slot = 0; slot < 256; ++slot) {
		if (uint64(at)+4 > data.size()) return false;
		const uint present = READ_LE_UINT32(data.data()+at); at += 4;
		if (!present) continue;
		if (present != 1 || uint64(at)+28 > data.size() || READ_BE_UINT32(data.data()+at) != MKTAG('X','F','S',0)) return false;
		const uint64 root = uint64(at)+24+READ_LE_UINT32(data.data()+at+20);
		if (root+8 > data.size()) return false;
		const uint64 end = root+4+READ_LE_UINT32(data.data()+root+4);
		if (end <= at || end > data.size()) return false;
		if (slot >= first && slot <= last) {
			Common::Array<byte> part; part.resize(end-at); memcpy(part.data(),data.data()+at,part.size()); Xfs xfs;
			if (!xfs.load(part)) return false;
			const Property *items = field(xfs.objects[0],"mpArray",0xa002); if (!items) return false;
			for (uint i = 0; i < items->children.size(); ++i) {
				const Object &item = xfs.objects[items->children[i]]; uint64 frame;
				const Object *commands = child(xfs,item,"mCmdArray");
				if (!commands || !scalar(item,"mFrame",10,frame) || frame > 10000) return false;
				const Property *list = field(*commands,"mpArray",0xa002); if (!list) return false;
				for (uint c = 0; c < list->children.size(); ++c) {
					const Object &command = xfs.objects[list->children[c]]; uint64 type, flags, se;
					const Object *object = child(xfs,command,"mpObj",2);
					if (!object || !scalar(command,"mType",0x8006,type) || type != 0x317143b5 ||
					    !scalar(*object,"seq_free",4,flags) || !scalar(*object,"seq_se",4,se) || se != 0) return false;
					if (flags & 3) { StepMarker marker; marker.frame = frame; marker.feet = flags & 3; result[slot].push_back(marker); }
				}
			}
		}
		at = end;
	}
	if (at != data.size()) return false;
	markers = result; error.clear(); return true;
}

bool insidePolygon(const Common::Array<Math::Vector2d> &polygon, float x, float z) {
	bool inside = false;
	for (uint i = 0, j = polygon.size() ? polygon.size() - 1 : 0; i < polygon.size(); j = i++) {
		const Math::Vector2d &a = polygon[i], &b = polygon[j];
		const float cross = (x - a.getX()) * (b.getY() - a.getY()) - (z - a.getY()) * (b.getX() - a.getX());
		if (fabsf(cross) < 0.01f && x >= MIN(a.getX(), b.getX()) && x <= MAX(a.getX(), b.getX()) && z >= MIN(a.getY(), b.getY()) && z <= MAX(a.getY(), b.getY())) return true;
		if ((a.getY() > z) != (b.getY() > z) && x < (b.getX() - a.getX()) * (z - a.getY()) / (b.getY() - a.getY()) + a.getX()) inside = !inside;
	}
	return inside;
}

int selectCamera(const Common::Array<CameraRegion> &regions, const Math::Vector3d &position, int fallback) {
	// Original camera checks at 0x47b2d0 use the shared 0x499740 conversion.
	// Its 6.25-unit bias puts the actual SBC landings (r101: 399.6799,
	// r207: 349.97382) in their authored upper-floor camera bands.
	const int floor = int(position.y() * 0.02f + 0.125f);
	for (uint i = 0; i < regions.size(); ++i) {
		const CameraRegion &region = regions[i];
		// An empty pair is an unrestricted region, used throughout r105.
		// Nonempty below-floor masks still require separate validation.
		const bool unfiltered = !(region.floors | region.belowFloors);
		const bool band = floor >= 0 && floor < 64 && (region.floors & (uint64(1) << floor));
		if (region.enabled && (unfiltered || band) && insidePolygon(region.polygon, position.x(), position.z())) return region.cut;
	}
	return fallback;
}

int nearbyDoor(const Common::Array<RoomDoor> &doors, const Math::Vector3d &position) {
	for (uint i = 0; i < doors.size(); ++i) {
		const RoomDoor &door = doors[i];
		if (door.enabled && areaHeightMatches(door.floor,door.height,position.y()) && insidePolygon(door.polygon, position.x(), position.z())) return i;
	}
	return -1;
}

int facingDoor(const Common::Array<RoomDoor> &doors, const Math::Vector3d &position, float yaw) {
	// cDoorHit 0x47d7f1 passes distance 55 to the actor-facing probe
	// builder at 0x46c060, then tests that point with 0x46bb80.
	return nearbyDoor(doors,position + Math::Vector3d(sinf(yaw)*55,0,cosf(yaw)*55));
}

static bool floorHeightWithTolerance(const SceneMesh &mesh, float x, float z, float reference, float maxStep, float maxDrop, float &height,float tolerance) {
	bool found = false;
	float best = -1000000;
	for (uint i = 0; i < mesh.triangles.size(); ++i) {
		const SceneTriangle &t = mesh.triangles[i];
		const Math::Vector3d &a = mesh.vertices[t.vertex[0]], &b = mesh.vertices[t.vertex[1]], &c = mesh.vertices[t.vertex[2]];
		const Math::Vector3d normal = Math::Vector3d::crossProduct(b - a, c - a);
		if (t.surfaceNormal.length() > 0.001f ? t.surfaceNormal.y() < 0.35f : !(normal.y() > normal.length() * 0.35f)) continue;
		const float area = (b.z() - c.z()) * (a.x() - c.x()) + (c.x() - b.x()) * (a.z() - c.z());
		if (fabsf(area) < 0.001f) continue;
		const float u = ((b.z() - c.z()) * (x - c.x()) + (c.x() - b.x()) * (z - c.z())) / area;
		const float v = ((c.z() - a.z()) * (x - c.x()) + (a.x() - c.x()) * (z - c.z())) / area;
		if (u < -tolerance || v < -tolerance || u + v > 1+tolerance) continue;
		const float y = a.y() * u + b.y() * v + c.y() * (1 - u - v);
		// Ramps overlap the flat floor in the entrance SBC. Following the
		// closest height keeps the feet on the lower plane until it ends.
		if (y <= reference + maxStep && y >= reference - maxDrop && y > best) {
			height = y; best = y; found = true;
		}
	}
	return found;
}

bool floorHeight(const SceneMesh &mesh,float x,float z,float reference,float maxStep,float maxDrop,float &height){
 return floorHeightWithTolerance(mesh,x,z,reference,maxStep,maxDrop,height,.0001f);
}

static void pushFromWalls(const SceneMesh &mesh, Math::Vector3d &position, float radius,const Math::Vector3d &movement) {
	for (uint i = 0; i < mesh.triangles.size(); ++i) {
		const SceneTriangle &t = mesh.triangles[i];
  // Original A438E0 rejects a moving query whose displacement points
  // along the authored face normal. Repeated two-sided overlap pushes
  // otherwise trap actual ADR arrivals just behind a wall. Synthetic
  // native barriers with no authored normal retain their prior behavior.
  if(movement.getSquareMagnitude()>=.0010000000474974513f&&t.surfaceNormal.getSquareMagnitude()>1.1920928955078125e-7f&&Math::Vector3d::dotProduct(movement,t.surfaceNormal)>0)continue;
		const Math::Vector3d v[] = {mesh.vertices[t.vertex[0]], mesh.vertices[t.vertex[1]], mesh.vertices[t.vertex[2]]};
		const Math::Vector3d normal = Math::Vector3d::crossProduct(v[1] - v[0], v[2] - v[0]);
		if (!(fabsf(normal.y()) < normal.length() * 0.5f)) continue;
		for (uint slice = 0; slice < 2; ++slice) {
			const float y = position.y() + (slice ? 140 : 50);
			Math::Vector2d points[3]; uint count = 0;
			for (uint edge = 0; edge < 3; ++edge) {
				const Math::Vector3d &a = v[edge], &b = v[(edge + 1) % 3];
				if ((a.y() <= y && b.y() > y) || (b.y() <= y && a.y() > y)) {
					const float f = (y - a.y()) / (b.y() - a.y());
					points[count++] = Math::Vector2d(a.x() + (b.x() - a.x()) * f, a.z() + (b.z() - a.z()) * f);
				}
			}
			if (count != 2) continue;
			const Math::Vector2d edge = points[1] - points[0], relative(position.x() - points[0].getX(), position.z() - points[0].getY());
			const float length = edge.getX() * edge.getX() + edge.getY() * edge.getY();
			if (length < 0.001f) continue;
			const float f = CLIP((relative.getX() * edge.getX() + relative.getY() * edge.getY()) / length, 0.0f, 1.0f);
			Math::Vector2d offset = relative - edge * f;
			float distance = sqrtf(offset.getX() * offset.getX() + offset.getY() * offset.getY());
			if (distance >= radius) continue;
			if (distance < 0.001f) { offset = Math::Vector2d(-edge.getY(), edge.getX()); distance = sqrtf(length); }
			position.x() += offset.getX() / distance * (radius - MIN(distance, radius));
			position.z() += offset.getY() / distance * (radius - MIN(distance, radius));
		}
	}
}

bool roomSegmentClear(const SceneMesh &mesh, const Math::Vector3d &from, const Math::Vector3d &to) {
	const Math::Vector3d direction=to-from;
	if (!(direction.length()<200000)) return false;
	for (uint i=0;i<mesh.triangles.size();++i) {
		const SceneTriangle &triangle=mesh.triangles[i];
		if (triangle.vertex[0]>=mesh.vertices.size() || triangle.vertex[1]>=mesh.vertices.size() || triangle.vertex[2]>=mesh.vertices.size()) return false;
		const Math::Vector3d a=mesh.vertices[triangle.vertex[0]], edge1=mesh.vertices[triangle.vertex[1]]-a, edge2=mesh.vertices[triangle.vertex[2]]-a;
		const Math::Vector3d p=Math::Vector3d::crossProduct(direction,edge2);
		const float determinant=Math::Vector3d::dotProduct(edge1,p);
		if (fabsf(determinant)<0.00001f) continue;
		const Math::Vector3d relative=from-a;
		const float u=Math::Vector3d::dotProduct(relative,p)/determinant;
		if (u<0 || u>1) continue;
		const Math::Vector3d q=Math::Vector3d::crossProduct(relative,edge1);
		const float v=Math::Vector3d::dotProduct(direction,q)/determinant;
		if (v<0 || u+v>1) continue;
		const float t=Math::Vector3d::dotProduct(edge2,q)/determinant;
		if (t>0.0001f && t<0.9999f) return false;
	}
	return true;
}

bool moveInRoom(const SceneMesh &mesh, Math::Vector3d &position, const Math::Vector3d &delta, float radius) {
	const Math::Vector3d initial = position;
	const uint steps = MAX<uint>(1, uint(ceilf(delta.length() / MAX(1.0f, radius * 0.4f))));
	if (steps > 1000) return false;
	for (uint step = 0; step < steps; ++step) {
		Math::Vector3d candidate = position + delta / steps;
		for (uint pass = 0; pass < 3; ++pass) pushFromWalls(mesh, candidate, radius,delta/steps);
		float y;
		if (!floorHeight(mesh, candidate.x(), candidate.z(), position.y(), 35, 40, y)) {
   // Preserve the valid part of a step up to a floor boundary. Rejecting the
   // whole step stops the actor one motion increment short of the ledge and
   // makes authored interactions at its edge unreachable. This remains the
   // native movement adapter, not a replacement for the full source body driver.
   float low=0,high=1;Math::Vector3d edge=position;
   for(uint iteration=0;iteration<14;++iteration){const float fraction=(low+high)*.5f;Math::Vector3d probe=position+(candidate-position)*fraction;
    for(uint pass=0;pass<3;++pass)pushFromWalls(mesh,probe,radius,probe-position);
    float floor;if(floorHeightWithTolerance(mesh,probe.x(),probe.z(),position.y(),35,40,floor,0)){low=fraction;probe.y()=floor;edge=probe;}else high=fraction;
   }
   position=edge;continue;
  }
		candidate.y() = y;
		position = candidate;
	}
	return (position - initial).length() > 0.0001f;
}

static bool routePathClear(const SceneMesh &collision, const Math::Vector3d &from, const Math::Vector3d &to) {
	// Original route rays are offset by 25 (0x4f127e/0xc229d4).
	// Its area/body collision tests are approximated by the native capsule.
	if (!roomSegmentClear(collision,from+Math::Vector3d(0,25,0),to+Math::Vector3d(0,25,0))) return false;
	if ((to-from).length()<0.01f) return true;
	Math::Vector3d reached=from;
	moveInRoom(collision,reached,to-from);
	return (reached-to).length()<2;
}

static bool routePointClear(const SceneMesh &collision, const Math::Vector3d &from, const RoutePoint &point) {
	// Authored route locations can be above the walking surface (r202: 50
	// units). The native capsule walks feet, whereas retail route rays use
	// their own height. Ground only route endpoints; do not alter the stored
	// graph, the returned steering point, or the live target's floor level.
	Math::Vector3d feet=point.position;float ground;
	// RTP authoring can also round a marker slightly below its SBC floor
	// (r103:400 versus400.2404). Use the same upward allowance as the
	// walking capsule, so valid next hops do not become unreachable.
	if(!floorHeight(collision,feet.x(),feet.z(),feet.y(),35,80,ground))return false;
	feet.y()=ground;
	return routePathClear(collision,from,feet);
}

static int nearestRoutePoint(const RouteGraph &graph, const SceneMesh &collision, const Math::Vector3d &position) {
	uint order[32]; float distance[32];
	for (uint i=0;i<graph.points.size();++i) {
		const Math::Vector3d relative=graph.points[i].position-position;
		const float squared=Math::Vector3d::dotProduct(relative,relative);
		uint j=i;
		while (j && distance[j-1]>squared) { order[j]=order[j-1]; distance[j]=distance[j-1]; --j; }
		order[j]=i; distance[j]=squared;
	}
	// 0x4f0da0 sorts in stable distance order and falls back to its nearest
	// point when every reachability query fails.
	for (uint i=0;i<graph.points.size();++i)
		if (routePointClear(collision,position,graph.points[order[i]])) return order[i];
	return graph.points.empty() ? -1 : int(order[0]);
}

bool routeWaypoint(const RouteGraph &graph, const SceneMesh &collision, const Math::Vector3d &position,
		const Math::Vector3d &target, RouteState &state, Math::Vector3d &waypoint) {
	const uint count=graph.points.size();
	if (count>32 || graph.next.size()!=count*count ||
	    !(fabsf(position.x())<=100000 && fabsf(position.y())<=100000 && fabsf(position.z())<=100000 &&
	      fabsf(target.x())<=100000 && fabsf(target.y())<=100000 && fabsf(target.z())<=100000)) return false;
	RouteState next=state;
	if (!count || routePathClear(collision,position,target)) {
		next=RouteState(); state=next; waypoint=target; return true;
	}
	int destination=next.destination;
	const auto hop=[&](int from) -> int {
		if (from<0 || from>=int(count) || destination<0) return -1;
		const int value=graph.next[from*count+destination]; return value>=0 && value<int(count) ? value : -1;
	};
	bool replan=!next.active || destination<0 || destination>=int(count) || next.current<0 || next.current>=int(count);
	if (!replan) {
		const Math::Vector3d relative=graph.points[next.current].position-position;
		replan=!routePointClear(collision,position,graph.points[next.current]) ||
			(next.current==destination && relative.x()*relative.x()+relative.z()*relative.z()<2500);
	}
	if (replan) {
		destination=nearestRoutePoint(graph,collision,target);
		next.current=nearestRoutePoint(graph,collision,position); next.destination=destination; next.active=next.current>=0 && destination>=0;
		const int first=hop(next.current);
		// Original begin helper 0x4f1684 can immediately skip the start
		// endpoint when the stored next hop is directly reachable.
		if (next.active && first>=0 && first!=next.current && routePointClear(collision,position,graph.points[first])) next.current=first;
	} else {
		const int following=hop(next.current);
		const Math::Vector3d relative=graph.points[next.current].position-position;
		const float squared=relative.x()*relative.x()+relative.z()*relative.z();
		if (following>=0 && following!=next.current && (squared<2500 ||
		    (squared<10000 && routePointClear(collision,position,graph.points[following])))) next.current=following;
	}
	if (!next.active || hop(next.current)<0) {
		next=RouteState(); state=next; waypoint=target; return true;
	}
	waypoint=graph.points[next.current].position; state=next; return true;
}

} // namespace HD
} // namespace Reevengi
