/* ScummVM - Graphic Adventure Engine
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "engines/reevengi/hd/shadergpu.h"
#include "common/system.h"
#include "common/endian.h"
#include "engines/reevengi/hd/sampler.h"
#if defined(OPENRE_SHADER_RUNTIME) && defined(USE_OPENGL_GAME) && defined(USE_GLAD)
#include "common/hashmap.h"
#include "graphics/opengl/context.h"
#include "graphics/opengl/system_headers.h"
#include "mojoshader.h"
namespace Reevengi {
namespace HD {
struct ShaderGpu::Impl {
	struct TextureView { ShaderSamplerState state; GLuint name=0; uint64 revision=0; };
	struct Target {
		GLuint framebuffer=0,color=0,depth=0;
		uint width=0,height=0;
		ShaderTargetFormat format=kShaderTargetFloat4;
		uint64 revision=0;
	};
	struct Texture {
		GLuint name=0; GLenum target=GL_TEXTURE_2D; uint width=0,height=0;
		int targetSource=-1;
		ShaderTargetFormat renderFormat=kShaderTargetFloat4;
		TextureImage image; Common::Array<float> matrix;
		Common::Array<TextureView> views;
	};
	OSystem *system=nullptr;
	MOJOSHADER_glContext *context=nullptr;
	ShaderPackage package;
	Common::Array<MOJOSHADER_glShader *> shaders;
	Common::HashMap<uint32,MOJOSHADER_glProgram *> programs;
	Common::HashMap<int,Texture> textures;
	Target diagnostic;
	Common::HashMap<int,Target> targets;
	int activeSource=-1;
	uint combinedSamplers=0,targetLimit=0;
	bool coreFbo=false,frame=false,anisotropy=false,mirrorOnce=false;
	float maximumAnisotropy=1;
	ShaderGpuStats counters;
	static void deleteTexture(Texture &texture) {
		for(auto &view:texture.views)if(view.name!=texture.name)glDeleteTextures(1,&view.name);
		if(texture.name)glDeleteTextures(1,&texture.name);
	}
	bool createTexture(const Texture &texture,GLuint &name,Common::String &error);
	bool textureView(Texture &texture,const ShaderSamplerState &state,GLuint &name,Common::String &error);
	bool refreshTargetView(Texture &texture,TextureView &view,Common::String &error);
	bool allocateTarget(uint width,uint height,ShaderTargetFormat format,Target &target,Common::String &error);
	bool clearTarget(const float clear[4],float depth,Common::String &error);
	Target &activeTarget() { return activeSource<0 ? diagnostic : targets[activeSource]; }
	void targetColorMask() {
		const auto format=activeTarget().format;
		glColorMask(GL_TRUE,format!=kShaderTargetR32F,format==kShaderTargetFloat4,format==kShaderTargetFloat4);
	}
	void bindFramebuffer(GLuint name) { if(coreFbo)glBindFramebuffer(GL_FRAMEBUFFER,name);else glBindFramebufferEXT(GL_FRAMEBUFFER,name); }
	void deleteTarget(GLuint f,GLuint c,GLuint d) {
		if(c)glDeleteTextures(1,&c);
		if(coreFbo){if(f)glDeleteFramebuffers(1,&f);if(d)glDeleteRenderbuffers(1,&d);}
		else {if(f)glDeleteFramebuffersEXT(1,&f);if(d)glDeleteRenderbuffersEXT(1,&d);}
	}
};
static void *shaderGpuLookup(const char *name,void *system) { return static_cast<OSystem *>(system)->getOpenGLProcAddress(name); }
static bool gpuCheck(Common::String &error,const char *operation) {
	const GLenum code=glGetError();if(code==GL_NO_ERROR)return true;
	error=Common::String::format("Original shader GPU %s failed (GL %04x)",operation,uint(code));return false;
}
// GL 2.1 sampler parameters belong to texture objects. Cache a separate
// immutable view for each original state so one source can be sampled with
// different settings by simultaneous vertex/pixel bindings.
static bool gpuExtension(const char *extensions,const char *name) {
	if(!extensions)return false;
	const uint length=strlen(name);const char *at=extensions;
	while((at=strstr(at,name))){if((at==extensions||at[-1]==' ')&&(at[length]==0||at[length]==' '))return true;at+=length;}return false;
}
bool ShaderGpu::Impl::createTexture(const Texture &texture,GLuint &name,Common::String &error) {
	glGenTextures(1,&name);glActiveTexture(GL_TEXTURE0);glBindTexture(texture.target,name);
	glPixelStorei(GL_UNPACK_ALIGNMENT,4);glPixelStorei(GL_UNPACK_ROW_LENGTH,0);
	glTexParameteri(texture.target,GL_TEXTURE_MIN_FILTER,GL_NEAREST_MIPMAP_NEAREST);glTexParameteri(texture.target,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
	glTexParameteri(texture.target,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(texture.target,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glTexParameteri(texture.target,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);
	glTexParameteri(texture.target,GL_TEXTURE_MAX_LEVEL,texture.targetSource>=0 || !texture.matrix.empty()?0:texture.image.mipCount-1);
	if(texture.targetSource>=0)glTexImage2D(texture.target,0,texture.renderFormat==kShaderTargetG16R16?GL_RGBA16:GL_RGBA32F,texture.width,texture.height,0,GL_RGBA,GL_FLOAT,nullptr);
	else if(!texture.matrix.empty())glTexImage2D(texture.target,0,GL_RGBA32F,texture.width,texture.height,0,GL_RGBA,GL_FLOAT,texture.matrix.data());
	else for(const auto &mip:texture.image.mips){
		const GLenum face=texture.target==GL_TEXTURE_CUBE_MAP?GL_TEXTURE_CUBE_MAP_POSITIVE_X+mip.face:GL_TEXTURE_2D;
		const byte *bytes=texture.image.bytes->data()+mip.offset;
		if(texture.image.storage==kTextureR32F){
			// GL2.1 lacks portable component swizzles. Preserve R32F precision
			// in float4 storage and supply D3D's missing G/B/A channels as one.
			Common::Array<float> expanded;expanded.resize(mip.width*mip.height*4);
			for(uint i=0;i<mip.width*mip.height;++i){expanded[i*4]=READ_LE_FLOAT32(bytes+i*4);for(uint c=1;c<4;++c)expanded[i*4+c]=1;}
			glTexImage2D(face,mip.level,GL_RGBA32F,mip.width,mip.height,0,GL_RGBA,GL_FLOAT,expanded.data());
		}else if(texture.image.storage==kTextureBGRA8)glTexImage2D(face,mip.level,GL_RGBA8,mip.width,mip.height,0,GL_BGRA,GL_UNSIGNED_BYTE,bytes);
		else glCompressedTexImage2D(face,mip.level,texture.image.storage==kTextureBC1?GL_COMPRESSED_RGBA_S3TC_DXT1_EXT:GL_COMPRESSED_RGBA_S3TC_DXT5_EXT,mip.width,mip.height,0,mip.size,bytes);
	}
	if(!gpuCheck(error,"texture allocation/upload")){glDeleteTextures(1,&name);name=0;return false;}return true;
}
bool ShaderGpu::Impl::textureView(Texture &texture,const ShaderSamplerState &state,GLuint &name,Common::String &error) {
	for(auto &view:texture.views)if(view.state==state){if(!refreshTargetView(texture,view,error))return false;name=view.name;return true;}
	const uint bits=state.words[0],mag=(bits>>9)&15,min=(bits>>13)&15,mip=(bits>>17)&15,aniso=(bits>>21)&31;
	float bias;memcpy(&bias,&state.words[2],4);
	if(mag<1||mag>2||min<1||min>3||mip<1||mip>2||!(bias>=-1000000&&bias<=1000000)){
		error="Unsupported original GPU sampler filter/LOD bias";return false;
	}
	if(min==3 && (!anisotropy || aniso<1 || aniso>maximumAnisotropy)){error="Original GPU anisotropy exceeds the active device capability";return false;}
	const GLenum addresses[]={GL_REPEAT,GL_MIRRORED_REPEAT,GL_CLAMP_TO_EDGE,GL_CLAMP_TO_BORDER,0x8743}; // MIRROR_CLAMP_TO_EDGE_EXT
	for(uint axis=0;axis<3;++axis){const uint address=(bits>>(axis*3))&7;if(address<1||address>5||(address==5&&!mirrorOnce)){error="Original GPU sampler address mode is unavailable";return false;}}
	const bool reuse=texture.targetSource<0 && texture.views.empty();name=reuse?texture.name:0;if(!reuse&&!createTexture(texture,name,error))return false;
	glActiveTexture(GL_TEXTURE0);glBindTexture(texture.target,name);
	for(uint axis=0;axis<3;++axis)glTexParameteri(texture.target,(axis==0?GL_TEXTURE_WRAP_S:axis==1?GL_TEXTURE_WRAP_T:GL_TEXTURE_WRAP_R),addresses[((bits>>(axis*3))&7)-1]);
	glTexParameteri(texture.target,GL_TEXTURE_MAG_FILTER,mag==1?GL_NEAREST:GL_LINEAR);
	glTexParameteri(texture.target,GL_TEXTURE_MIN_FILTER,min==1?(mip==1?GL_NEAREST_MIPMAP_NEAREST:GL_NEAREST_MIPMAP_LINEAR):(mip==1?GL_LINEAR_MIPMAP_NEAREST:GL_LINEAR_MIPMAP_LINEAR));
	glTexParameterf(texture.target,GL_TEXTURE_MIN_LOD,(bits>>26)&15);glTexParameterf(texture.target,GL_TEXTURE_LOD_BIAS,bias);
	if(anisotropy)glTexParameterf(texture.target,0x84fe,min==3?aniso:1); // TEXTURE_MAX_ANISOTROPY_EXT
	const uint border=state.words[1];float borderColor[]={float((border>>16)&255)/255,float((border>>8)&255)/255,float(border&255)/255,float(border>>24)/255};
	const bool scalar=texture.image.storage==kTextureR32F || (texture.targetSource>=0 && texture.renderFormat==kShaderTargetR32F);
	if(scalar)borderColor[1]=1;
	if(scalar || (texture.targetSource>=0 && texture.renderFormat==kShaderTargetG16R16))borderColor[2]=borderColor[3]=1;
	glTexParameterfv(texture.target,GL_TEXTURE_BORDER_COLOR,borderColor);
	if(!gpuCheck(error,"sampler state")){if(!reuse)glDeleteTextures(1,&name);return false;}
	TextureView view;view.name=name;view.state=state;if(!refreshTargetView(texture,view,error)){if(!reuse)glDeleteTextures(1,&name);return false;}texture.views.push_back(view);return true;
}
ShaderGpu::ShaderGpu():_impl(nullptr) {}
ShaderGpu::~ShaderGpu(){shutdown();}
void ShaderGpu::shutdown() {
	if(!_impl)return;
	Impl &p=*_impl;
	if(p.context){
		MOJOSHADER_glMakeContextCurrent(p.context);MOJOSHADER_glBindProgram(nullptr);
		for(auto &entry:p.programs)MOJOSHADER_glDeleteProgram(entry._value);
		for(auto *shader:p.shaders)if(shader)MOJOSHADER_glDeleteShader(shader);
		for(auto &entry:p.textures)Impl::deleteTexture(entry._value);
		p.bindFramebuffer(0);p.deleteTarget(p.diagnostic.framebuffer,p.diagnostic.color,p.diagnostic.depth);
		for(auto &entry:p.targets)p.deleteTarget(entry._value.framebuffer,entry._value.color,entry._value.depth);
		MOJOSHADER_glDestroyContext(p.context);
	}
	delete _impl;_impl=nullptr;
}
bool ShaderGpu::initialize(OSystem *system,const ShaderPackage &package,Common::String &error) {
	error="Original shader GPU requires an active desktop OpenGL 2.1 context and a complete shader package";
	if(_impl || !system || system->getOpenGLType()!=OpenGL::kContextGL || !OpenGLContext.isGLVersionOrHigher(2,1) ||
		package.vertexPrograms+package.pixelPrograms!=package.programs.size() || !package.vertexPrograms || !package.pixelPrograms || package.vertexPrograms>65535 || package.pixelPrograms>65535)return false;
	const bool core=glGenFramebuffers && glBindFramebuffer && glFramebufferTexture2D && glCheckFramebufferStatus &&
		glDeleteFramebuffers && glGenRenderbuffers && glBindRenderbuffer && glRenderbufferStorage && glFramebufferRenderbuffer && glDeleteRenderbuffers;
	const bool ext=glGenFramebuffersEXT && glBindFramebufferEXT && glFramebufferTexture2DEXT && glCheckFramebufferStatusEXT &&
		glDeleteFramebuffersEXT && glGenRenderbuffersEXT && glBindRenderbufferEXT && glRenderbufferStorageEXT && glFramebufferRenderbufferEXT && glDeleteRenderbuffersEXT;
	if(!core&&!ext){error="Original shader GPU requires framebuffer objects";return false;}
	GLint renderbufferLimit=0;glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE,&renderbufferLimit);
	const uint targetLimit=MIN<uint>(8192,MAX(0,MIN(OpenGLContext.maxTextureSize,int(renderbufferLimit))));
	if(!targetLimit){error="Original shader GPU target limits are unavailable";return false;}
	Impl *p=new Impl;p->system=system;p->coreFbo=core;p->targetLimit=targetLimit;
	p->context=MOJOSHADER_glCreateContext("glsl120",shaderGpuLookup,system,nullptr,nullptr,nullptr);
	if(!p->context){error=MOJOSHADER_glGetError();delete p;return false;}
	MOJOSHADER_glMakeContextCurrent(p->context);
	GLint combined=0;glGetIntegerv(GL_MAX_COMBINED_TEXTURE_IMAGE_UNITS,&combined);
	p->combinedSamplers=MAX(0,combined);
	const char *extensions=reinterpret_cast<const char *>(glGetString(GL_EXTENSIONS));
	p->anisotropy=gpuExtension(extensions,"GL_EXT_texture_filter_anisotropic")||gpuExtension(extensions,"GL_ARB_texture_filter_anisotropic");
	if(p->anisotropy)glGetFloatv(0x84ff,&p->maximumAnisotropy);
	p->mirrorOnce=gpuExtension(extensions,"GL_EXT_texture_mirror_clamp")||gpuExtension(extensions,"GL_ARB_texture_mirror_clamp_to_edge");
	p->package=package;p->shaders.resize(package.programs.size());for(auto &shader:p->shaders)shader=nullptr;
	_impl=p;error.clear();return true;
}
bool ShaderGpu::uploadFloat4Texture(int source,uint width,uint height,uint rowPitch,const Common::Array<byte>&data,Common::String&error) {
	error="Invalid original float4 texture snapshot";
	if(!_impl || source<0 || _impl->targets.contains(source) || !width || !height || width>4096 || height>4096 || rowPitch<uint64(width)*16 || (rowPitch&15) ||
		uint64(rowPitch)*(height-1)+uint64(width)*16>data.size())return false;
	Impl &p=*_impl;Impl::Texture texture;texture.width=width;texture.height=height;texture.matrix.resize(width*height*4);
	for(uint y=0;y<height;++y)for(uint x=0;x<width*4;++x)texture.matrix[y*width*4+x]=READ_LE_FLOAT32(data.data()+uint64(y)*rowPitch+x*4);
	if(!p.createTexture(texture,texture.name,error))return false;
	auto &slot=p.textures[source];Impl::deleteTexture(slot);slot=texture;
	++p.counters.textureUploads;error.clear();return true;
}
bool ShaderGpu::uploadTexture(int source,const Common::Array<byte>&tex,Common::String&error) {
	error="Original GPU TEX upload requires an initialized renderer and valid source";if(!_impl||source<0 || _impl->targets.contains(source))return false;
	Impl::Texture texture;if(!decodeTextureImage(tex,texture.image,error))return false;
	texture.width=texture.image.width;texture.height=texture.image.height;texture.target=texture.image.type==6?GL_TEXTURE_CUBE_MAP:GL_TEXTURE_2D;
	Impl &p=*_impl;if(!p.createTexture(texture,texture.name,error))return false;
	auto &slot=p.textures[source];Impl::deleteTexture(slot);slot=texture;++p.counters.textureUploads;error.clear();return true;
}
bool ShaderGpu::readTextureMip(int source,uint face,uint level,Common::Array<byte>&data,Common::String&error) {
	error="Original GPU mip readback requires an uploaded TEX and valid face/level";
	if(!_impl||!_impl->textures.contains(source))return false;auto &texture=_impl->textures[source];
	if(!texture.image.bytes||face>=texture.image.faces||level>=texture.image.mipCount)return false;
	const auto &mip=texture.image.mips[face*texture.image.mipCount+level];Common::Array<byte> result;result.resize(mip.size);
	glActiveTexture(GL_TEXTURE0);glBindTexture(texture.target,texture.name);glPixelStorei(GL_PACK_ALIGNMENT,4);glPixelStorei(GL_PACK_ROW_LENGTH,0);
	const GLenum target=texture.target==GL_TEXTURE_CUBE_MAP?GL_TEXTURE_CUBE_MAP_POSITIVE_X+face:GL_TEXTURE_2D;
	if(texture.image.storage==kTextureR32F){
		Common::Array<float> values;values.resize(mip.width*mip.height);glGetTexImage(target,level,GL_RED,GL_FLOAT,values.data());
		for(uint i=0;i<values.size();++i)WRITE_LE_FLOAT32(result.data()+i*4,values[i]);
	}else if(texture.image.storage==kTextureBGRA8)glGetTexImage(target,level,GL_BGRA,GL_UNSIGNED_BYTE,result.data());else glGetCompressedTexImage(target,level,result.data());
	if(!gpuCheck(error,"texture mip readback"))return false;data=result;error.clear();return true;
}
// Use RGBA storage to emulate D3D's missing channels on GL2.1 without
// depending on optional texture swizzles. R/G precision is unchanged; a color
// mask preserves the missing channels at one through every clear and draw.
bool ShaderGpu::Impl::allocateTarget(uint width,uint height,ShaderTargetFormat format,Target &target,Common::String &error) {
	if(!width || !height || width>targetLimit || height>targetLimit || uint64(width)*height>32*1024*1024 ||
		(format!=kShaderTargetFloat4 && format!=kShaderTargetR32F && format!=kShaderTargetG16R16)){
		error="Invalid original GPU target dimensions or storage format";return false;
	}
	Target next;next.width=width;next.height=height;next.format=format;
	glGenTextures(1,&next.color);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,next.color);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAX_LEVEL,0);
	glTexImage2D(GL_TEXTURE_2D,0,format==kShaderTargetG16R16?GL_RGBA16:GL_RGBA32F,width,height,0,GL_RGBA,GL_FLOAT,nullptr);
	if(coreFbo){glGenFramebuffers(1,&next.framebuffer);glGenRenderbuffers(1,&next.depth);glBindRenderbuffer(GL_RENDERBUFFER,next.depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,width,height);}
	else{glGenFramebuffersEXT(1,&next.framebuffer);glGenRenderbuffersEXT(1,&next.depth);glBindRenderbufferEXT(GL_RENDERBUFFER,next.depth);glRenderbufferStorageEXT(GL_RENDERBUFFER,GL_DEPTH24_STENCIL8,width,height);}
	bindFramebuffer(next.framebuffer);GLenum status;
	if(coreFbo){glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,next.color,0);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,next.depth);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_RENDERBUFFER,next.depth);status=glCheckFramebufferStatus(GL_FRAMEBUFFER);}
	else{glFramebufferTexture2DEXT(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,next.color,0);glFramebufferRenderbufferEXT(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,next.depth);glFramebufferRenderbufferEXT(GL_FRAMEBUFFER,GL_STENCIL_ATTACHMENT,GL_RENDERBUFFER,next.depth);status=glCheckFramebufferStatusEXT(GL_FRAMEBUFFER);}
	const GLenum code=glGetError();bindFramebuffer(frame?activeTarget().framebuffer:0);
	if(status!=GL_FRAMEBUFFER_COMPLETE || code!=GL_NO_ERROR){deleteTarget(next.framebuffer,next.color,next.depth);error="Original shader target/depth allocation failed";return false;}
	target=next;++counters.targetAllocations;error.clear();return true;
}
static bool validTargetClear(const float clear[4],float depth) {
	if(!clear || !(depth>=0&&depth<=1))return false;
	for(uint c=0;c<4;++c)if(!(clear[c]>=-1000000&&clear[c]<=1000000))return false;
	return true;
}
bool ShaderGpu::Impl::clearTarget(const float clear[4],float depth,Common::String &error) {
	auto &target=activeTarget();bindFramebuffer(target.framebuffer);
	if(glClampColor)glClampColor(GL_CLAMP_VERTEX_COLOR,GL_FALSE);else if(glClampColorARB)glClampColorARB(GL_CLAMP_VERTEX_COLOR_ARB,GL_FALSE);
	glViewport(0,0,target.width,target.height);glDisable(GL_SCISSOR_TEST);glDisable(GL_BLEND);glDisable(GL_DITHER);glDisable(GL_MULTISAMPLE);glDisable(GL_STENCIL_TEST);
	glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glDepthMask(GL_TRUE);
	glClearColor(clear[0],target.format==kShaderTargetR32F?1:clear[1],target.format==kShaderTargetFloat4?clear[2]:1,target.format==kShaderTargetFloat4?clear[3]:1);
	glClearDepth(depth);glClearStencil(0);glStencilMask(255);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT|GL_STENCIL_BUFFER_BIT);targetColorMask();
	if(!gpuCheck(error,"target clear"))return false;
	++target.revision;frame=true;error.clear();return true;
}
bool ShaderGpu::beginFrame(uint width,uint height,const float clear[4],float depth,Common::String &error) {
	error="Invalid original GPU target dimensions or clear depth";
	if(!_impl || !width || !height || !validTargetClear(clear,depth))return false;
	Impl &p=*_impl;
	if(width!=p.diagnostic.width || height!=p.diagnostic.height){
		Impl::Target next;if(!p.allocateTarget(width,height,kShaderTargetFloat4,next,error))return false;
		p.deleteTarget(p.diagnostic.framebuffer,p.diagnostic.color,p.diagnostic.depth);p.diagnostic=next;
	}
	p.activeSource=-1;return p.clearTarget(clear,depth,error);
}
bool ShaderGpu::createRenderTarget(int source,uint width,uint height,ShaderTargetFormat format,Common::String &error) {
	error="Original render target requires an initialized renderer and unused source";
	if(!_impl || source<0 || _impl->textures.contains(source) || _impl->targets.size()>=16)return false;
	// Retained targets must be sampleable in top-left D3D texture coordinates.
	if(!(_impl->coreFbo && glBlitFramebuffer) && !(glBlitFramebufferEXT && glBindFramebufferEXT)){error="Original render-target sampling requires framebuffer blit";return false;}
	Impl::Target next;if(!_impl->allocateTarget(width,height,format,next,error))return false;
	Impl::Texture texture;texture.width=width;texture.height=height;texture.targetSource=source;texture.renderFormat=format;
	_impl->targets[source]=next;_impl->textures[source]=texture;error.clear();return true;
}
bool ShaderGpu::beginTarget(int source,const float clear[4],float depth,Common::String &error) {
	error="Original target clear requires an allocated source and valid color/depth";
	if(!_impl || !_impl->targets.contains(source) || !validTargetClear(clear,depth))return false;
	_impl->activeSource=source;return _impl->clearTarget(clear,depth,error);
}
bool ShaderGpu::resumeTarget(int source,Common::String &error) {
	error="Original target resume requires previously cleared storage";
	if(!_impl || !_impl->targets.contains(source) || !_impl->targets[source].revision)return false;
	_impl->activeSource=source;_impl->frame=true;_impl->bindFramebuffer(_impl->activeTarget().framebuffer);_impl->targetColorMask();error.clear();return true;
}
bool ShaderGpu::releaseRenderTarget(int source,Common::String &error) {
	error="Original target release requires an allocated source";
	if(!_impl || !_impl->targets.contains(source))return false;
	auto &p=*_impl;auto &target=p.targets[source];
	if(p.activeSource==source){p.bindFramebuffer(0);p.frame=false;p.activeSource=-1;}
	Impl::deleteTexture(p.textures[source]);p.textures.erase(source);
	p.deleteTarget(target.framebuffer,target.color,target.depth);p.targets.erase(source);error.clear();return true;
}
bool ShaderGpu::Impl::refreshTargetView(Texture &texture,TextureView &view,Common::String &error) {
	if(texture.targetSource<0)return true;
	const auto &source=targets[texture.targetSource];
	if(!source.revision){error="Original render-target texture was not initialized";return false;}
	if(view.revision==source.revision)return true;
	GLuint destination=0;
	if(coreFbo){glGenFramebuffers(1,&destination);bindFramebuffer(destination);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,view.name,0);}
	else{glGenFramebuffersEXT(1,&destination);bindFramebuffer(destination);glFramebufferTexture2DEXT(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,view.name,0);}
	const GLenum status=coreFbo?glCheckFramebufferStatus(GL_FRAMEBUFFER):glCheckFramebufferStatusEXT(GL_FRAMEBUFFER);
	const bool scissor=glIsEnabled(GL_SCISSOR_TEST);glDisable(GL_SCISSOR_TEST);
	if(status==GL_FRAMEBUFFER_COMPLETE){
		if(coreFbo && glBlitFramebuffer){glBindFramebuffer(GL_READ_FRAMEBUFFER,source.framebuffer);glBindFramebuffer(GL_DRAW_FRAMEBUFFER,destination);glBlitFramebuffer(0,source.height,source.width,0,0,0,source.width,source.height,GL_COLOR_BUFFER_BIT,GL_NEAREST);}
		else{glBindFramebufferEXT(GL_READ_FRAMEBUFFER_EXT,source.framebuffer);glBindFramebufferEXT(GL_DRAW_FRAMEBUFFER_EXT,destination);glBlitFramebufferEXT(0,source.height,source.width,0,0,0,source.width,source.height,GL_COLOR_BUFFER_BIT,GL_NEAREST);}
	}
	if(scissor)glEnable(GL_SCISSOR_TEST);bindFramebuffer(frame?activeTarget().framebuffer:0);
	if(coreFbo)glDeleteFramebuffers(1,&destination);else glDeleteFramebuffersEXT(1,&destination);
	if(status!=GL_FRAMEBUFFER_COMPLETE || !gpuCheck(error,"render-target sampler view")){error="Original render-target sampler view copy failed";return false;}
	view.revision=source.revision;++counters.targetCopies;error.clear();return true;
}
static bool gpuAttribute(const ShaderVertexElement &a,uint stride,const byte*data,Common::String &error) {
	unsigned count=0;MOJOSHADER_attributeType type=MOJOSHADER_ATTRIBUTE_FLOAT;int normalized=0;
	if(a.type<=3)count=a.type+1;
	else if(a.type==5 || a.type==8){count=4;type=MOJOSHADER_ATTRIBUTE_UBYTE;normalized=a.type==8;}
	else if(a.type==6 || a.type==7 || a.type==9 || a.type==10){count=(a.type==6||a.type==9)?2:4;type=MOJOSHADER_ATTRIBUTE_SHORT;normalized=a.type>=9;}
	else if(a.type==11 || a.type==12){count=a.type==11?2:4;type=MOJOSHADER_ATTRIBUTE_USHORT;normalized=1;}
	else if(a.type==15 || a.type==16){count=a.type==15?2:4;type=MOJOSHADER_ATTRIBUTE_HALF_FLOAT;}
	else{error="Original GPU vertex storage type is not implemented";return false;}
	if(a.stream){error="Original GPU additional vertex streams are not implemented";return false;}
	MOJOSHADER_glSetVertexAttribute((MOJOSHADER_usage)a.usage,a.index,count,type,normalized,stride,data+a.offset);return true;
}
bool ShaderGpu::draw(const ShaderMetadata &metadata,const ShaderPipeline &pipeline,const ShaderBindingContext &context,
		const ModelStreamBatch &batch,const ShaderGpuState &state,Common::String &error) {
	error="Original GPU draw requires an active target, matching package and valid state/programs";
	if(!_impl || !_impl->frame || metadata.checksum!=_impl->package.checksum || context.checksum!=metadata.checksum ||
		state.depthFunction<1 || state.depthFunction>8 || state.cull>2 || pipeline.vertex>=_impl->package.vertexPrograms || pipeline.pixel>=_impl->package.pixelPrograms)return false;
	Impl &p=*_impl;auto &target=p.activeTarget();
	const bool subview=state.viewportWidth || state.viewportHeight || state.viewportX || state.viewportY;
	const uint vx=subview ? state.viewportX : 0,vy=subview ? state.viewportY : 0;
	const uint vw=subview ? state.viewportWidth : target.width,vh=subview ? state.viewportHeight : target.height;
	if(!vw || !vh || uint64(vx)+vw>target.width || uint64(vy)+vh>target.height){error="Original GPU viewport exceeds the active target";return false;}
	p.bindFramebuffer(target.framebuffer);glViewport(vx,target.height-vy-vh,vw,vh);
	if(subview){glEnable(GL_SCISSOR_TEST);glScissor(vx,target.height-vy-vh,vw,vh);}else glDisable(GL_SCISSOR_TEST);
	ShaderModelInput input;Common::Array<ShaderBindingValue> values;ShaderBindingUploads uploads[2];
	if(!prepareModelShaderInput(metadata,batch,input,error) || !shaderPipelineValues(metadata,pipeline,context,values,error) ||
		!prepareShaderBindingUploads(pipeline.vertexBindings,values,uploads[0],error) || !prepareShaderBindingUploads(pipeline.pixelBindings,values,uploads[1],error))return false;
	// Compact the two D3D sampler namespaces into disjoint hardware units.
	// Desktop GL 2.1 can expose sixteen combined units, so a fixed vertex
	// offset of sixteen is not portable even when each stage supports VTF.
	int units[2][16];memset(units,0xff,sizeof(units));uint nextUnit=0;
	GLuint textureNames[2][16]={};GLenum textureTargets[2][16]={};
	// Validate sampler ownership before any program or draw is submitted.
	for(uint stage=0;stage<2;++stage)for(const auto &sampler:uploads[stage].samplers){
		if(sampler.samplerResource>=pipeline.symbols.size() || sampler.textureResource>=pipeline.symbols.size())return false;
		const auto &samplerSlot=context.slots[pipeline.symbols[sampler.samplerResource]];
		ShaderSamplerState samplerState;
		if(sampler.registerIndex>=16 || samplerSlot.objectSymbol>=metadata.symbols.size() || !shaderSamplerState(metadata,metadata.symbols[samplerSlot.objectSymbol].id,samplerState,error))return false;
		const auto &t=context.slots[pipeline.symbols[sampler.textureResource]].texture;
		if(units[stage][sampler.registerIndex]<0)units[stage][sampler.registerIndex]=nextUnit++;
		if(!t.present || !p.textures.contains(t.source) || p.textures[t.source].width!=t.width || p.textures[t.source].height!=(t.packedHeight&0x3fff) ||
			nextUnit>p.combinedSamplers){error="Original GPU sampler texture is absent or has incompatible dimensions/units";return false;}
		auto &texture=p.textures[t.source];if(texture.targetSource>=0 && texture.targetSource==p.activeSource){error="Original GPU render-target feedback is invalid";return false;}if(!p.textureView(texture,samplerState,textureNames[stage][sampler.registerIndex],error))return false;
		textureTargets[stage][sampler.registerIndex]=texture.target;
	}
	MOJOSHADER_glMakeContextCurrent(p.context);
	const uint32 key=(uint32(pipeline.vertex)<<16)|pipeline.pixel;MOJOSHADER_glProgram *program=nullptr;
	if(p.programs.contains(key))program=p.programs[key];
	else{
		const uint indices[]={pipeline.vertex,p.package.vertexPrograms+pipeline.pixel};
		for(uint index:indices)if(!p.shaders[index]){
			const auto &code=p.package.programs[index].bytecode;p.shaders[index]=MOJOSHADER_glCompileShader(code.data(),code.size(),nullptr,0,nullptr,0);
			if(!p.shaders[index]){error=MOJOSHADER_glGetError();return false;}++p.counters.shaders;
		}
		program=MOJOSHADER_glLinkProgram(p.shaders[indices[0]],p.shaders[indices[1]]);
		if(!program){error=MOJOSHADER_glGetError();return false;}p.programs[key]=program;++p.counters.programs;
	}
	MOJOSHADER_glBindProgram(program);
	Common::Array<float> floatWords;Common::Array<int> integerWords;
	static_assert(sizeof(int)==sizeof(uint32),"Shader integer registers require 32-bit int");
	for(uint stage=0;stage<2;++stage){
		for(const auto &constant:uploads[stage].constants){
			// Preserve register bits in correctly typed objects for the C API.
			// Reading uint32 storage through float/int pointers violates aliasing.
			if(constant.kind==kShaderBindFloat){
				floatWords.resize(constant.words.size());memcpy(floatWords.data(),constant.words.data(),constant.words.size()*4);
				if(stage)MOJOSHADER_glSetPixelShaderUniformF(constant.registerIndex,floatWords.data(),constant.registerCount);
				else MOJOSHADER_glSetVertexShaderUniformF(constant.registerIndex,floatWords.data(),constant.registerCount);
			}else if(constant.kind==kShaderBindInteger || constant.kind==kShaderBindBoolean){
				integerWords.resize(constant.words.size());memcpy(integerWords.data(),constant.words.data(),constant.words.size()*4);
				if(constant.kind==kShaderBindInteger){
					if(stage)MOJOSHADER_glSetPixelShaderUniformI(constant.registerIndex,integerWords.data(),constant.registerCount);
					else MOJOSHADER_glSetVertexShaderUniformI(constant.registerIndex,integerWords.data(),constant.registerCount);
				}else{
					if(stage)MOJOSHADER_glSetPixelShaderUniformB(constant.registerIndex,integerWords.data(),constant.registerCount);
					else MOJOSHADER_glSetVertexShaderUniformB(constant.registerIndex,integerWords.data(),constant.registerCount);
				}
			}else{error="Original GPU register upload kind is unsupported";return false;}
		}
		for(const auto &sampler:uploads[stage].samplers){const uint index=sampler.registerIndex;glActiveTexture(GL_TEXTURE0+units[stage][index]);glBindTexture(textureTargets[stage][index],textureNames[stage][index]);}
	}
	glBindBuffer(GL_ARRAY_BUFFER,0);glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,0);
	for(const auto &attribute:input.declaration.elements)if(!gpuAttribute(attribute,batch.stride,batch.vertices.data(),error))return false;
	if(state.depthTest)glEnable(GL_DEPTH_TEST);else glDisable(GL_DEPTH_TEST);glDepthMask(state.depthWrite?GL_TRUE:GL_FALSE);
	const GLenum functions[]={GL_NEVER,GL_LESS,GL_EQUAL,GL_LEQUAL,GL_GREATER,GL_NOTEQUAL,GL_GEQUAL,GL_ALWAYS};glDepthFunc(functions[state.depthFunction-1]);
	if(state.cull){glEnable(GL_CULL_FACE);glCullFace(GL_BACK);glFrontFace(state.cull==1?GL_CCW:GL_CW);}else glDisable(GL_CULL_FACE);
	MOJOSHADER_glProgramReady();MOJOSHADER_glProgramViewportInfo(vw,vh,target.width,target.height,1);
	GLint glProgram=0;glGetIntegerv(GL_CURRENT_PROGRAM,&glProgram);
	const uint shaderIndices[]={pipeline.vertex,p.package.vertexPrograms+pipeline.pixel};
	for(uint stage=0;stage<2;++stage){const auto *reflection=MOJOSHADER_glGetShaderParseData(p.shaders[shaderIndices[stage]]);
		for(int i=0;i<reflection->sampler_count;++i){const auto &sampler=reflection->samplers[i];const GLint location=glGetUniformLocation(glProgram,sampler.name);if(location<0)continue;
			if(sampler.index<0 || sampler.index>=16 || units[stage][sampler.index]<0){error="Original GPU shader sampler has no prepared texture binding";return false;}
			const GLenum expected=sampler.type==MOJOSHADER_SAMPLER_CUBE?GL_TEXTURE_CUBE_MAP:sampler.type==MOJOSHADER_SAMPLER_2D?GL_TEXTURE_2D:0;
			if(!expected || textureTargets[stage][sampler.index]!=expected){error="Original GPU shader sampler dimension does not match the uploaded texture";return false;}
			glUniform1i(location,units[stage][sampler.index]);
		}
	}
	p.targetColorMask();
	glDrawElements(GL_TRIANGLES,input.indices.size(),GL_UNSIGNED_SHORT,input.indices.data());
	if(!gpuCheck(error,"indexed draw"))return false;
	++target.revision;++p.counters.draws;error.clear();return true;
}
bool ShaderGpu::readFrame(ShaderGpuFrame &frame,Common::String &error) {
	error="Original GPU readback requires an active target";if(!_impl||!_impl->frame)return false;
	Impl&p=*_impl;auto &target=p.activeTarget();p.bindFramebuffer(target.framebuffer);ShaderGpuFrame result;result.width=target.width;result.height=target.height;result.rgba.resize(target.width*target.height*4);result.depth.resize(target.width*target.height);
	glPixelStorei(GL_PACK_ALIGNMENT,4);glPixelStorei(GL_PACK_ROW_LENGTH,0);glReadPixels(0,0,target.width,target.height,GL_RGBA,GL_FLOAT,result.rgba.data());glReadPixels(0,0,target.width,target.height,GL_DEPTH_COMPONENT,GL_FLOAT,result.depth.data());
	if(!gpuCheck(error,"float readback"))return false;
	for(uint y=0;y<target.height/2;++y)for(uint x=0;x<target.width;++x){SWAP(result.depth[y*target.width+x],result.depth[(target.height-1-y)*target.width+x]);for(uint c=0;c<4;++c)SWAP(result.rgba[(y*target.width+x)*4+c],result.rgba[((target.height-1-y)*target.width+x)*4+c]);}
	frame=result;error.clear();return true;
}
ShaderGpuStats ShaderGpu::stats()const{return _impl?_impl->counters:ShaderGpuStats();}
uint ShaderGpu::maximumTargetDimension()const{return _impl?_impl->targetLimit:0;}
} // namespace HD
} // namespace Reevengi
#else
namespace Reevengi { namespace HD {
struct ShaderGpu::Impl {};
ShaderGpu::ShaderGpu():_impl(nullptr){}
ShaderGpu::~ShaderGpu(){shutdown();}
void ShaderGpu::shutdown(){delete _impl;_impl=nullptr;}
static bool unavailable(Common::String &error){error="Original GPU runtime is unavailable; build with scripts/build-shader-runtime.sh and desktop OpenGL/GLAD";return false;}
bool ShaderGpu::initialize(OSystem*,const ShaderPackage&,Common::String&e){return unavailable(e);}
bool ShaderGpu::uploadFloat4Texture(int,uint,uint,uint,const Common::Array<byte>&,Common::String&e){return unavailable(e);}
bool ShaderGpu::uploadTexture(int,const Common::Array<byte>&,Common::String&e){return unavailable(e);}
bool ShaderGpu::readTextureMip(int,uint,uint,Common::Array<byte>&,Common::String&e){return unavailable(e);}
bool ShaderGpu::beginFrame(uint,uint,const float*,float,Common::String&e){return unavailable(e);}
bool ShaderGpu::createRenderTarget(int,uint,uint,ShaderTargetFormat,Common::String&e){return unavailable(e);}
bool ShaderGpu::beginTarget(int,const float*,float,Common::String&e){return unavailable(e);}
bool ShaderGpu::resumeTarget(int,Common::String&e){return unavailable(e);}
bool ShaderGpu::releaseRenderTarget(int,Common::String&e){return unavailable(e);}
bool ShaderGpu::draw(const ShaderMetadata&,const ShaderPipeline&,const ShaderBindingContext&,const ModelStreamBatch&,const ShaderGpuState&,Common::String&e){return unavailable(e);}
bool ShaderGpu::readFrame(ShaderGpuFrame&,Common::String&e){return unavailable(e);}
ShaderGpuStats ShaderGpu::stats()const{return ShaderGpuStats();}
uint ShaderGpu::maximumTargetDimension()const{return 0;}
} }
#endif
