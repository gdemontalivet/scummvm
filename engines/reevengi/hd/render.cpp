/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/render.h"
#include "common/endian.h"
#include "engines/reevengi/hd/roomgeometry.h"
#include "common/debug.h"
#include <cmath>

namespace Reevengi {
namespace HD {

RoomProjection::RoomProjection(const RoomCamera &camera,uint width,uint height) :
	RoomProjection(camera,width,height,camera.nearClip,camera.farClip) {}

RoomProjection::RoomProjection(const RoomCamera &camera, uint width, uint height, float nearPlane, float farPlane) :
	_position(camera.position), _forward(Math::Vector3d(camera.target) - _position),
	_focal(0), _near(nearPlane), _far(farPlane), _offsetX(camera.offsetX*width/800.0f), _offsetY(camera.offsetY*height/600.0f), _width(width), _height(height), _valid(false) {
	if (!width || !height || !(_near>0 && _far>_near) || _forward.length() < 0.0001f || !(camera.fovY > 0 && camera.fovY < 180))
		return;
	_forward.normalize();
	// The stored room cameras/backgrounds use right-handed world coordinates.
	// Camera-space Z below remains a positive distance into the image. Reversing
	// this cross product mirrors the actor and collision against the backdrop.
	_right = Math::Vector3d::crossProduct(_forward, Math::Vector3d(0, 1, 0));
	if (_right.length() < 0.0001f)
		return;
	_right.normalize();
	_up = Math::Vector3d::crossProduct(_right, _forward);
	const float roll = camera.roll * float(M_PI / 180.0);
	const Math::Vector3d right = _right * cosf(roll) + _up * sinf(roll);
	_up = _up * cosf(roll) - _right * sinf(roll);
	_right = right;
	_focal = height / (2 * tanf(camera.fovY * float(M_PI / 360.0)));
	_valid = true;
}

bool RoomProjection::setReflection(const Math::Vector3d &point,const Math::Vector3d &normal) {
	for(uint i=0;i<3;++i)if(!(fabsf(point.getData()[i])<=100000 && fabsf(normal.getData()[i])<=1))return false;
	if(fabsf(normal.length()-1)>.0001f)return false;
	_mirrorPoint=point;_mirrorNormal=normal;_reflected=true;return true;
}

bool RoomProjection::project(const Math::Vector3d &point, ProjectedPoint &output, bool clipDepth) const {
	if (!_valid)
		return false;
	const Math::Vector3d transformed=_reflected ? point-_mirrorNormal*(2*Math::Vector3d::dotProduct(point-_mirrorPoint,_mirrorNormal)) : point;
	const Math::Vector3d relative = transformed - _position;
	output.z = Math::Vector3d::dotProduct(relative, _forward);
	if (!(output.z > 0) || (clipDepth && !(output.z > _near && output.z < _far)))
		return false;
	output.x = _width * 0.5f + _offsetX + _focal * Math::Vector3d::dotProduct(relative, _right) / output.z;
	output.y = _height * 0.5f + _offsetY - _focal * Math::Vector3d::dotProduct(relative, _up) / output.z;
	return output.x >= -10000000 && output.x <= 10000000 && output.y >= -10000000 && output.y <= 10000000;
}

float RoomProjection::depth(float cameraZ) const {
	// Ordinary CCI cameras:48d323 ->4d4060 ->6b04b0 sets near10/far10000.
	// 4d3d90 feeds those fields to original perspective builder6c5820.
	return _far / (_far - _near) * (1 - _near / cameraZ);
}
bool RoomProjection::alignScreenPoint(const Math::Vector3d &point,float x,float y,Math::Vector3d &offset) const {
	ProjectedPoint p;if(!std::isfinite(x) || !std::isfinite(y) || !project(point,p) || !(_focal>0))return false;
	auto result=_right*((x-p.x)*p.z/_focal)+_up*((p.y-y)*p.z/_focal);
	if(_reflected)result-=_mirrorNormal*(2*Math::Vector3d::dotProduct(result,_mirrorNormal));
	offset=result;return true;
}

static float edge(const ProjectedPoint &a, const ProjectedPoint &b, float x, float y) {
	return (x - a.x) * (b.y - a.y) - (y - a.y) * (b.x - a.x);
}
// Match the existing float32 vector operations without constructing each
// multiply/add temporary in the fragment loop.
static Math::Vector3d perspectiveVector(const Math::Vector3d &a,const Math::Vector3d &b,const Math::Vector3d &c,float w0,float w1,float w2,float divisor){
	float result[3];
	for(uint i=0;i<3;++i){volatile float p=a.getData()[i]*w0,q=b.getData()[i]*w1,r=c.getData()[i]*w2;volatile float sum=p+q;result[i]=(sum+r)/divisor;}
	return Math::Vector3d(result);
}

uint32 sampleSceneTexture(const SceneTexture &texture, float u, float v, bool linear) {
	if (!texture.width || !texture.height || uint64(texture.width)*texture.height!=texture.pixels.size() || !std::isfinite(u) || !std::isfinite(v)) return 0;
	u=(u-floorf(u))*texture.width; v=(v-floorf(v))*texture.height;
	if (!linear) return texture.pixels[MIN(uint(v),texture.height-1)*texture.width+MIN(uint(u),texture.width-1)];
	u-=.5f; v-=.5f;
	const int x=int(floorf(u)), y=int(floorf(v)); const float fx=u-x, fy=v-y;
	const uint x0=(x+int(texture.width))%texture.width, x1=(x0+1)%texture.width;
	const uint y0=(y+int(texture.height))%texture.height, y1=(y0+1)%texture.height;
	const uint32 pixels[]={texture.pixels[y0*texture.width+x0],texture.pixels[y0*texture.width+x1],texture.pixels[y1*texture.width+x0],texture.pixels[y1*texture.width+x1]};
	uint32 result=0;
	for(uint shift=0;shift<32;shift+=8) {
		const float a=((pixels[0]>>shift)&255)*(1-fx)+((pixels[1]>>shift)&255)*fx;
		const float b=((pixels[2]>>shift)&255)*(1-fx)+((pixels[3]>>shift)&255)*fx;
		result|=uint32(CLIP(int(a*(1-fy)+b*fy+.5f),0,255))<<shift;
	}
	return result;
}

bool beginWorldSupersampling(const Graphics::Surface &scene, const Common::Array<float> &roomDepth,
	Graphics::Surface &world, Common::Array<float> &depth, bool occlusion) {
	if (!scene.getPixels() || scene.format.bytesPerPixel!=4 || scene.w>4096 || scene.h>4096 || roomDepth.size()!=uint(scene.w*scene.h)) return false;
	if (!world.getPixels() || world.w!=scene.w*2 || world.h!=scene.h*2 || world.format!=scene.format) {
		world.free(); world.create(scene.w*2,scene.h*2,scene.format);
	}
	depth.resize(uint(world.w)*world.h);
	const uint ww=uint(world.w);
	for (int y=0;y<scene.h;++y) {
		const uint32 *src=(const uint32 *)scene.getBasePtr(0,y);
		uint32 *row0=(uint32 *)world.getBasePtr(0,y*2);
		uint32 *row1=(uint32 *)world.getBasePtr(0,y*2+1);
		float *z0=depth.data()+uint(y*2)*ww;
		float *z1=z0+ww;
		const float *rz=roomDepth.data()+uint(y)*uint(scene.w);
		for (int x=0;x<scene.w;++x) {
			const uint32 color=src[x];
			const float z=occlusion ? rz[x] : 1.0f;
			row0[x*2]=row0[x*2+1]=color;
			row1[x*2]=row1[x*2+1]=color;
			z0[x*2]=z0[x*2+1]=z;
			z1[x*2]=z1[x*2+1]=z;
		}
	}
	return true;
}

bool resolveWorldSupersampling(const Graphics::Surface &world, Graphics::Surface &scene) {
	if (!world.getPixels() || !scene.getPixels() || scene.format.bytesPerPixel!=4 || world.format!=scene.format || world.w!=scene.w*2 || world.h!=scene.h*2) return false;
	for (int y=0;y<scene.h;++y) {
		const uint32 *row0=(const uint32 *)world.getBasePtr(0,y*2);
		const uint32 *row1=(const uint32 *)world.getBasePtr(0,y*2+1);
		uint32 *dst=(uint32 *)scene.getBasePtr(0,y);
		for (int x=0;x<scene.w;++x) {
			const uint32 a=row0[x*2], b=row0[x*2+1], c=row1[x*2], d=row1[x*2+1];
			const uint32 lo=(((a&0x00ff00ffU)+(b&0x00ff00ffU)+(c&0x00ff00ffU)+(d&0x00ff00ffU)+0x00020002U)>>2)&0x00ff00ffU;
			const uint32 hi=((((a>>8)&0x00ff00ffU)+((b>>8)&0x00ff00ffU)+((c>>8)&0x00ff00ffU)+((d>>8)&0x00ff00ffU)+0x00020002U)>>2)&0x00ff00ffU;
			dst[x]=lo|(hi<<8);
		}
	}
	return true;
}

bool resolveSceneryDepth(const Common::Array<float> &high, uint width, uint height, Common::Array<float> &depth) {
	if (!width || !height || width>4096 || height>4096 || high.size()!=width*height*4) return false;
	Common::Array<float> result; result.resize(width*height);
	for(uint y=0;y<height;++y)for(uint x=0;x<width;++x) {
		const uint at=y*2*width*2+x*2;
		result[y*width+x]=MIN(MIN(high[at],high[at+1]),MIN(high[at+width*2],high[at+width*2+1]));
	}
	depth=result; return true;
}

Math::Vector3d sceneNormalMapNormal(uint32 texel,const Math::Vector3d &normal,
		const Math::Vector3d &tangent,const Math::Vector3d &bitangent){
	Math::Vector3d n=normal,t=tangent,b=bitangent;
	if(n.length()<.000001f || t.length()<.000001f || b.length()<.000001f)return normal;
	n.normalize();t.normalize();b.normalize();
	const float x=2*((texel>>24)/255.f-.498039217f),y=2*(((texel>>8)&255)/255.f-.498039217f);
	const float squared=1-x*x-y*y,z=squared<=.0001f ? .01f : sqrtf(squared);
	Math::Vector3d result=n*z+t*x+b*y;if(result.length()>.000001f)result.normalize();return result;
}

uint32 sampleSceneCubeTexture(const Common::Array<SceneTexture> &textures,uint base,const Math::Vector3d &d){
 if(base>textures.size() || textures.size()-base<6)return 0;
 for(uint axis=0;axis<3;++axis)if(!(d.getData()[axis]>=-1000000 && d.getData()[axis]<=1000000))return 0;
 const float ax=fabsf(d.x()),ay=fabsf(d.y()),az=fabsf(d.z()),major=MAX(ax,MAX(ay,az));
 if(!(major>.000001f && major<1000000))return 0;
 uint face;float u,v;
 if(ax>=ay && ax>=az){face=d.x()>=0 ? 0:1;u=d.x()>=0 ? -d.z():d.z();v=-d.y();}
 else if(ay>=az){face=d.y()>=0 ? 2:3;u=d.x();v=d.y()>=0 ? d.z():-d.z();}
 else{face=d.z()>=0 ? 4:5;u=d.z()>=0 ? d.x():-d.x();v=-d.y();}
 const auto &texture=textures[base+face];if(!texture.width || !texture.height)return 0;
 return sampleSceneTexture(texture,CLIP(.5f+.5f*u/major,.5f/texture.width,1-.5f/texture.width),CLIP(.5f+.5f*v/major,.5f/texture.height,1-.5f/texture.height),true);
}
// Native Blinn/Schlick response for the explicitly opted-in cabinet. Diffuse
// continues to use the original SH; this is not a port of the retail BRDF.
struct CabinetGlossLight {Math::Vector3d direction,half,color;};
static void prepareCabinetGloss(const RoomDiffuseLighting &lighting,const Math::Vector3d &point,Math::Vector3d view,Common::Array<CabinetGlossLight> &out){
 if(view.length()<.00001f)return;view.normalize();
 for(const auto &lamp:lighting.specular){
  if(lamp.color.getSquareMagnitude()<.00000001f)continue;
  const bool local=lamp.kind==0x49a43f8e || lamp.kind==0x6a2ec243;
  Math::Vector3d direction=local ? lamp.position-point:lamp.direction;const float distance=direction.length();if(distance<.00001f)continue;direction/=distance;
  float attenuation=1;if(local){attenuation=CLIP((lamp.end-distance)/MAX(1.f,lamp.end-lamp.start),0.f,1.f);attenuation*=attenuation;}
  if(lamp.kind==0x6a2ec243){const float cosine=-Math::Vector3d::dotProduct(direction,lamp.direction);const float outside=cosf((lamp.cone+lamp.spread)*float(M_PI)/180);attenuation*=CLIP((cosine-outside)/MAX(.001f,cosf(lamp.cone*float(M_PI)/180)-outside),0.f,1.f);}
  auto half=direction+view;if(half.length()<.00001f)continue;half.normalize();
  const float vh=CLIP(Math::Vector3d::dotProduct(view,half),0.f,1.f);
  const float fresnel=.04f+.96f*powf(1-vh,5);
  CabinetGlossLight light;light.direction=direction;light.half=half;light.color=lamp.color*(fresnel*attenuation);out.push_back(light);
 }
}
static Math::Vector3d cabinetSpecular(const Common::Array<CabinetGlossLight> &lights,const Math::Vector3d &normal,float power){
 Math::Vector3d result;
 for(const auto &lamp:lights){const float nl=MAX(0.f,Math::Vector3d::dotProduct(normal,lamp.direction));if(nl>0)result+=lamp.color*(powf(MAX(0.f,Math::Vector3d::dotProduct(normal,lamp.half)),power)*(power+8)/(8*float(M_PI))*nl);}
 return result;
}
struct ClipVertex {
	Math::Vector3d world;
	Math::Vector3d light,bakedLight;
	Math::Vector3d normal,tangent,bitangent;
	SceneUV uv;
	ProjectedPoint projected={};
};

// Clip before perspective division. A triangle clipped by two parallel
// planes has at most five vertices; eight slots leave room for each pass.
static uint clipDepthPlane(const ClipVertex *input, uint count, ClipVertex *output, float plane, bool lower) {
	if (!count) return 0;
	uint size=0; ClipVertex previous=input[count-1];
	bool wasInside=lower ? previous.projected.z>=plane : previous.projected.z<=plane;
	for (uint i=0;i<count;++i) {
		const ClipVertex &current=input[i];
		const bool inside=lower ? current.projected.z>=plane : current.projected.z<=plane;
		if (inside!=wasInside) {
			const float t=(plane-previous.projected.z)/(current.projected.z-previous.projected.z);
			ClipVertex intersection;
			intersection.world=previous.world+(current.world-previous.world)*t;
			intersection.light=previous.light+(current.light-previous.light)*t;
			intersection.bakedLight=previous.bakedLight+(current.bakedLight-previous.bakedLight)*t;
			intersection.normal=previous.normal+(current.normal-previous.normal)*t;
			intersection.tangent=previous.tangent+(current.tangent-previous.tangent)*t;
			intersection.bitangent=previous.bitangent+(current.bitangent-previous.bitangent)*t;
			intersection.uv.u=previous.uv.u+(current.uv.u-previous.uv.u)*t;
			intersection.uv.v=previous.uv.v+(current.uv.v-previous.uv.v)*t;
			intersection.uv.valid=previous.uv.valid && current.uv.valid;
			intersection.projected.z=plane;
			output[size++]=intersection;
		}
		if (inside) output[size++]=current;
		previous=current; wasInside=inside;
	}
	return size;
}

void drawPlayer(Graphics::Surface &screen, const SceneMesh &mesh, const RoomProjection &projection,
		const Math::Vector3d &position, float yaw, Common::Array<float> &depthBuffer,
		const Common::Array<SceneMaterial> *materials, const Common::Array<SceneTexture> *textures,
		const Common::Array<Math::Vector3d> *pose, const ActorFlash *flash, const Common::Array<Math::Vector3d> *normalPose,
		const Common::Array<Math::Vector3d> *linearVertexLight,uint64 hiddenParts,
		const RoomDiffuseLighting *fragmentLights,const Common::Array<Math::Vector3d> *tangentPose,uint firstRow,uint endRow,uint rowStride,
		Common::Array<float> *minDepthBuffer) {
	if (depthBuffer.size() != uint(screen.w * screen.h) || (minDepthBuffer && minDepthBuffer->size() != depthBuffer.size()) || (pose && pose->size() != mesh.vertices.size()))
		return;
	endRow=MIN<uint>(endRow,screen.h);if(firstRow>=endRow || !rowStride)return;
	Common::Array<Math::Vector3d> world;
	Common::Array<ProjectedPoint> projected;
	Common::Array<bool> visible;
	const float cosine = cosf(yaw), sine = sinf(yaw);
	Common::Array<Math::Vector3d> roomColors,worldNormals;
	const Common::Array<Math::Vector3d> *normals=normalPose && normalPose->size()==mesh.vertices.size() ? normalPose : &mesh.normals;
	if(fragmentLights && normals->size()!=mesh.vertices.size())return;
	if(!fragmentLights && !linearVertexLight && flash && flash->roomLights && normals->size()==mesh.vertices.size()){
		Common::Array<Math::Vector3d> positions;positions.reserve(mesh.vertices.size());worldNormals.reserve(mesh.vertices.size());
		for(uint i=0;i<mesh.vertices.size();++i){const auto &v=pose ? (*pose)[i] : mesh.vertices[i];const auto &n=(*normals)[i];
			positions.push_back(Math::Vector3d(v.x()*cosine+v.z()*sine,v.y(),-v.x()*sine+v.z()*cosine)+position);
			worldNormals.push_back(Math::Vector3d(n.x()*cosine+n.z()*sine,n.y(),-n.x()*sine+n.z()*cosine));
		}
		Common::String error;
		if(!roomGeometryVertexLighting(*flash->roomLights,flash->roomCut,positions,worldNormals,flash->lightGroup,roomColors,error)){
			warning("HD world lighting: %s",error.c_str());return;
		}
		linearVertexLight=&roomColors;
	}
	const bool authored=fragmentLights || (linearVertexLight && linearVertexLight->size()==mesh.vertices.size());
	const bool smooth=authored || (normalPose && normalPose->size()==mesh.vertices.size());
	// A bounded transfer table keeps the room's linear-light diffuse path out
	// of the per-pixel pow() hot loop. Other research profiles are unchanged.
	struct Transfer { float decode[256];byte encode[8193];Transfer(){for(uint i=0;i<256;++i){const float v=i/255.f;decode[i]=v<=.04045f ? v/12.92f : powf((v+.055f)/1.055f,2.4f);}for(uint i=0;i<=8192;++i){const float v=i/8192.f;encode[i]=byte(CLIP<int>(int(255*(v<=.0031308f ? v*12.92f : 1.055f*powf(v,1/2.4f)-.055f)+.5f),0,255));}}};
	static const Transfer transfer;
	Common::Array<Math::Vector3d> lights;
	for (uint i = 0; i < mesh.vertices.size(); ++i) {
		const Math::Vector3d &v = pose ? (*pose)[i] : mesh.vertices[i];
		const Math::Vector3d point(v.x() * cosine + v.z() * sine + position.x(),
			v.y() + position.y(), -v.x() * sine + v.z() * cosine + position.z());
		world.push_back(point);
		ProjectedPoint p = {};
		visible.push_back(projection.project(point, p));
		projected.push_back(p);
		if(smooth) {
			if(fragmentLights){lights.push_back(Math::Vector3d());continue;}
			if(authored){
				Math::Vector3d light=(*linearVertexLight)[i];
				if(flash && normals->size()==mesh.vertices.size()){
					const auto &n=(*normals)[i];const Math::Vector3d normal(n.x()*cosine+n.z()*sine,n.y(),-n.x()*sine+n.z()*cosine);
					light+=flashContribution(normal,*flash);
				}
				lights.push_back(light);continue;
			}
			const Math::Vector3d &n=(*normalPose)[i];
			const Math::Vector3d normal(n.x()*cosine+n.z()*sine,n.y(),-n.x()*sine+n.z()*cosine);
			const float shade=.35f+.65f*fabsf(normal.x()*-.3f+normal.y()*.8f+normal.z()*-.4f);
			lights.push_back((flash ? flash->baseColor : Math::Vector3d(1,1,1))*shade+(flash ? flashContribution(normal,*flash) : Math::Vector3d()));
		}
	}
	Common::Array<CabinetGlossLight> gloss;
	if(fragmentLights && materials && !world.empty()){
		bool enabled=false;for(const auto &material:*materials)enabled|=material.specularStrength>0;
		if(enabled){Math::Vector3d center;for(const auto &point:world)center+=point;center/=world.size();prepareCabinetGloss(*fragmentLights,center,projection.cameraPosition()-center,gloss);}
	}
	for (uint i = 0; i < mesh.triangles.size(); ++i) {
		const SceneTriangle &triangle = mesh.triangles[i];
		if(triangle.part<64 && (hiddenParts&(uint64(1)<<triangle.part)))continue;
		const uint a = triangle.vertex[0], b = triangle.vertex[1], c = triangle.vertex[2];
		if (a>=world.size() || b>=world.size() || c>=world.size()) continue;
		ClipVertex vertices[8], work[8]; const uint indices[]={a,b,c};
		for (uint v=0;v<3;++v) {
			vertices[v].world=world[indices[v]]; vertices[v].projected=projected[indices[v]];
			if(mesh.bakedLight.size()==mesh.vertices.size())vertices[v].bakedLight=mesh.bakedLight[indices[v]];
			if(smooth) vertices[v].light=lights[indices[v]];
			if(fragmentLights){
				const uint index=indices[v];const auto &n=(*normals)[index];
				vertices[v].normal=Math::Vector3d(n.x()*cosine+n.z()*sine,n.y(),-n.x()*sine+n.z()*cosine);
				const auto *tangents=tangentPose ? tangentPose : &mesh.tangents;
				if(tangents->size()==mesh.vertices.size() && mesh.tangentSigns.size()==mesh.vertices.size()){
					const auto &t=(*tangents)[index];vertices[v].tangent=Math::Vector3d(t.x()*cosine+t.z()*sine,t.y(),-t.x()*sine+t.z()*cosine);
					vertices[v].bitangent=Math::Vector3d::crossProduct(vertices[v].tangent,vertices[v].normal)*mesh.tangentSigns[index];
				}
			}
			if (mesh.uv.size()==mesh.vertices.size()) vertices[v].uv=mesh.uv[indices[v]];
		}
		uint count=3;
		if (!visible[a] || !visible[b] || !visible[c]) {
			count=clipDepthPlane(vertices,count,work,projection.nearPlane(),true);
			count=clipDepthPlane(work,count,vertices,projection.farPlane(),false);
			if (count<3) continue;
			for (uint v=0;v<count;++v) if (!projection.project(vertices[v].world,vertices[v].projected,false)) { count=0; break; }
			if (count<3) continue;
		}
		Math::Vector3d normal = Math::Vector3d::crossProduct(world[b] - world[a], world[c] - world[a]);
		const float length = normal.length();
		if (length < 0.0001f)
			continue;
		normal /= length;
		const float shade = 0.35f + 0.65f * fabsf(normal.x() * -0.3f + normal.y() * 0.8f + normal.z() * -0.4f);
		const Math::Vector3d extra = flash ? flashContribution(normal,*flash) : Math::Vector3d();
		const Math::Vector3d tint = flash ? flash->baseColor : Math::Vector3d(1,1,1);
		const auto litColor = [&](uint r, uint g, uint b) {
			return screen.format.RGBToColor(byte(MIN(255.0f,r*(shade*tint.x()+extra.x()))),
				byte(MIN(255.0f,g*(shade*tint.y()+extra.y()))), byte(MIN(255.0f,b*(shade*tint.z()+extra.z()))));
		};
		const uint32 color = litColor(triangle.color[0],triangle.color[1],triangle.color[2]);
		const SceneMaterial *material = nullptr;
		const SceneTexture *texture = nullptr;
		const SceneTexture *normalMap = nullptr;
		if (materials && textures && triangle.material >= 0 && uint(triangle.material) < materials->size() &&
		    mesh.uv.size() == mesh.vertices.size() && mesh.uv[a].valid && mesh.uv[b].valid && mesh.uv[c].valid) {
			material = &(*materials)[triangle.material];
			if(fragmentLights && material->normalMap>=0 && uint(material->normalMap)<textures->size())normalMap=&(*textures)[material->normalMap];
			if (material->texture >= 0 && uint(material->texture) < textures->size()) {
				const SceneTexture &candidate = (*textures)[material->texture];
				if (candidate.width && candidate.height && uint64(candidate.width) * candidate.height == candidate.pixels.size())
					texture = &candidate;
			}
		}
		// Prelit architecture carries its own HDR illumination. Multiplying it
		// by the realtime SH again blackens the original crypt altar view.
		const bool prelit=material && material->bakedVertexLight && mesh.bakedLight.size()==mesh.vertices.size() &&
			mesh.bakedLight[a].x()>=0 && mesh.bakedLight[b].x()>=0 && mesh.bakedLight[c].x()>=0;
		for (uint fan=1;fan+1<count;++fan) {
			const ProjectedPoint &p=vertices[0].projected, &q=vertices[fan].projected, &r=vertices[fan+1].projected;
			const float area = edge(p, q, r.x, r.y);
			if (fabsf(area) < 0.0001f)
				continue;
			const int left = MAX(0, int(floorf(MIN(p.x, MIN(q.x, r.x)))));
			const int right = MIN(int(screen.w) - 1, int(ceilf(MAX(p.x, MAX(q.x, r.x)))));
			int top = MAX(int(firstRow), int(floorf(MIN(p.y, MIN(q.y, r.y)))));
			top+=(rowStride-uint(top-firstRow)%rowStride)%rowStride;
			const int bottom = MIN(int(endRow) - 1, int(ceilf(MAX(p.y, MAX(q.y, r.y)))));
			const float zp = projection.depth(p.z), zq = projection.depth(q.z), zr = projection.depth(r.z);
			for (int y = top; y <= bottom; y+=rowStride) {
				for (int x = left; x <= right; ++x) {
					const float w0 = edge(q, r, x + 0.5f, y + 0.5f) / area;
					const float w1 = edge(r, p, x + 0.5f, y + 0.5f) / area;
					const float w2 = 1 - w0 - w1;
					if (w0 < 0 || w1 < 0 || w2 < 0)
						continue;
					const float depth = zp * w0 + zq * w1 + zr * w2;
					const uint index = y * screen.w + x;
					if (depth > depthBuffer[index] + 0.00001f)
						continue;
					uint32 pixel = color;byte blendAlpha=255;Math::Vector3d surfaceSpecular;
					const float iz0 = w0 / p.z, iz1 = w1 / q.z, iz2 = w2 / r.z;
					const float inverseZ = iz0 + iz1 + iz2;
					Math::Vector3d light=smooth && !fragmentLights && !prelit ? perspectiveVector(vertices[0].light,vertices[fan].light,vertices[fan+1].light,iz0,iz1,iz2,inverseZ) : Math::Vector3d();
					const float u=(vertices[0].uv.u*iz0+vertices[fan].uv.u*iz1+vertices[fan+1].uv.u*iz2)/inverseZ;
					const float v=(vertices[0].uv.v*iz0+vertices[fan].uv.v*iz1+vertices[fan+1].uv.v*iz2)/inverseZ;
					// Foliage cut-outs must reject before normal-map and SH work.
					// The surviving texel is reused below; rejected pixels still
					// write neither colour nor depth.
					uint32 texel=0;
					if(texture){
						texel=sampleSceneTexture(*texture,u,v,projection.linearSampling());
						if(material->sourceAlphaBlend){blendAlpha=texel>>24;if(blendAlpha<255)blendAlpha=byte(CLIP(blendAlpha*material->opacityScale,0.f,255.f));}
						if(!blendAlpha || !material->passesAlpha(texel>>24))continue;
					}
					if(fragmentLights && !prelit){
						Math::Vector3d n=perspectiveVector(vertices[0].normal,vertices[fan].normal,vertices[fan+1].normal,iz0,iz1,iz2,inverseZ);
						if(n.length()>.000001f)n.normalize();
						if(normalMap){
							const auto t=perspectiveVector(vertices[0].tangent,vertices[fan].tangent,vertices[fan+1].tangent,iz0,iz1,iz2,inverseZ);
							const auto b=perspectiveVector(vertices[0].bitangent,vertices[fan].bitangent,vertices[fan+1].bitangent,iz0,iz1,iz2,inverseZ);
							n=sceneNormalMapNormal(sampleSceneTexture(*normalMap,u,v,projection.linearSampling()),n,t,b);
						}
						const auto point=perspectiveVector(vertices[0].world,vertices[fan].world,vertices[fan+1].world,iz0,iz1,iz2,inverseZ);
						light=sampleRoomDiffuseLighting(*fragmentLights,point,n);
						if(material)light=Math::Vector3d(light.x()*material->diffuse[0],light.y()*material->diffuse[1],light.z()*material->diffuse[2]);
						if(material && material->specularStrength>0 && textures){
							float surfaceMask=1;
								if(material->specularMap>=0 && uint(material->specularMap)<textures->size())surfaceMask=((sampleSceneTexture((*textures)[material->specularMap],u,v,projection.linearSampling())>>16)&255)/255.f;
								surfaceSpecular=cabinetSpecular(gloss,n,material->glossPower)*(surfaceMask*material->specularStrength);
								auto view=projection.cameraPosition()-point;
								if(material->environmentMap>=0 && view.length()>.00001f){view.normalize();const auto reflection=n*(2*Math::Vector3d::dotProduct(n,view))-view;const uint32 cube=sampleSceneCubeTexture(*textures,material->environmentMap,reflection);
									const float fresnel=.04f+.96f*powf(1-CLIP(fabsf(Math::Vector3d::dotProduct(n,view)),0.f,1.f),5);
									surfaceSpecular+=Math::Vector3d(transfer.decode[(cube>>16)&255],transfer.decode[(cube>>8)&255],transfer.decode[cube&255])*(surfaceMask*fresnel);
								}
						}
						if(flash && flash->strength)light+=flashContribution(n,*flash);
					}
					const auto smoothColor=[&](uint red,uint green,uint blue) {
						if(prelit){
							const auto baked=perspectiveVector(vertices[0].bakedLight,vertices[fan].bakedLight,vertices[fan+1].bakedLight,iz0,iz1,iz2,inverseZ);
							// Original PS228 (HDR target class6): squared albedo,
							// material diffuse times baked RGB, then square-root encoding.
							return screen.format.RGBToColor(byte(CLIP(red*sqrtf(MAX(0.f,baked.x()*material->diffuse[0])),0.f,255.f)),
								byte(CLIP(green*sqrtf(MAX(0.f,baked.y()*material->diffuse[1])),0.f,255.f)),byte(CLIP(blue*sqrtf(MAX(0.f,baked.z()*material->diffuse[2])),0.f,255.f)));
						}
						if(authored)return screen.format.RGBToColor(transfer.encode[uint(CLIP(transfer.decode[red]*light.x()+surfaceSpecular.x(),0.f,1.f)*8192+.5f)],transfer.encode[uint(CLIP(transfer.decode[green]*light.y()+surfaceSpecular.y(),0.f,1.f)*8192+.5f)],transfer.encode[uint(CLIP(transfer.decode[blue]*light.z()+surfaceSpecular.z(),0.f,1.f)*8192+.5f)]);
						return screen.format.RGBToColor(byte(CLIP(red*light.x(),0.0f,255.0f)),byte(CLIP(green*light.y(),0.0f,255.0f)),byte(CLIP(blue*light.z(),0.0f,255.0f)));
					};
					if (texture) {
						pixel = (smooth || prelit) ? smoothColor((texel>>16)&255,(texel>>8)&255,texel&255) : litColor((texel >> 16) & 255,(texel >> 8) & 255,texel & 255);
					}else if(smooth || prelit)pixel=smoothColor(triangle.color[0],triangle.color[1],triangle.color[2]);
					if(blendAlpha<255){
						byte sr,sg,sb,dr,dg,db;screen.format.colorToRGB(pixel,sr,sg,sb);screen.format.colorToRGB(READ_UINT32(screen.getBasePtr(x,y)),dr,dg,db);
						pixel=screen.format.RGBToColor((sr*blendAlpha+dr*(255-blendAlpha)+127)/255,(sg*blendAlpha+dg*(255-blendAlpha)+127)/255,(sb*blendAlpha+db*(255-blendAlpha)+127)/255);
					}
					bool writeDepth=blendAlpha==255;
					if(material && material->sourceAlphaBlend && material->sourceAlphaDepth!=kSourceAlphaDepthDefault)
						writeDepth=material->sourceAlphaDepth==kSourceAlphaDepthWrite;
					if(writeDepth){depthBuffer[index]=depth;if(minDepthBuffer && depth<(*minDepthBuffer)[index])(*minDepthBuffer)[index]=depth;}
					WRITE_UINT32(screen.getBasePtr(x, y), pixel);
				}
			}
		}
	}
}

bool cropScene(const Graphics::Surface &scene, Graphics::Surface &screen, uint top) {
	if (!scene.getPixels() || !screen.getPixels() || scene.w != screen.w || scene.h < screen.h ||
	    top > uint(scene.h-screen.h) || scene.format != screen.format) return false;
	screen.copyRectToSurface(scene,0,0,Common::Rect(0,top,scene.w,top+screen.h));
	return true;
}

void drawCollision(Graphics::Surface &screen, const SceneMesh &mesh, const RoomProjection &projection) {
	const uint32 color = screen.format.RGBToColor(70, 240, 130);
	for (uint i = 0; i < mesh.triangles.size(); ++i) {
		for (uint edge = 0; edge < 3; ++edge) {
			ProjectedPoint a, b;
			if (!projection.project(mesh.vertices[mesh.triangles[i].vertex[edge]], a) ||
			    !projection.project(mesh.vertices[mesh.triangles[i].vertex[(edge + 1) % 3]], b))
				continue;
			const uint steps = MIN<uint>(2000, uint(MAX(fabsf(b.x - a.x), fabsf(b.y - a.y))) + 1);
			for (uint s = 0; s <= steps; ++s) {
				const int x = int(a.x + (b.x - a.x) * s / steps);
				const int y = int(a.y + (b.y - a.y) * s / steps);
				if (x >= 0 && y >= 0 && x < screen.w && y < screen.h)
					WRITE_UINT32(screen.getBasePtr(x, y), color);
			}
		}
	}
}

} // namespace HD
} // namespace Reevengi
