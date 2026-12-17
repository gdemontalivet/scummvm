#include <cxxtest/TestSuite.h>
#include "common/endian.h"
#include "engines/reevengi/hd/texture.h"

class HDTextureTestSuite : public CxxTest::TestSuite {
private:
	Common::Array<byte> fixture(uint width = 4, uint height = 4) {
		Common::Array<byte> data;
		data.resize(28);
		memset(data.data(), 0, data.size());
		memcpy(data.data(), "TEX", 3);
		data[4] = 157;
		data[7] = 0x20;
		WRITE_LE_UINT32(data.data() + 8, 1 | (width << 6) | (height << 19));
		WRITE_LE_UINT32(data.data() + 12, 1 | (20 << 8) | (1 << 16));
		WRITE_LE_UINT32(data.data() + 16, 20);
		WRITE_LE_UINT16(data.data() + 20, 0xf800);
		WRITE_LE_UINT16(data.data() + 22, 0x001f);
		WRITE_LE_UINT32(data.data() + 24, 0xe4e4e4e4);
		return data;
	}
	void checkPixel(const Graphics::Surface &surface, uint x, uint y, byte a, byte r, byte g, byte b) {
		TS_ASSERT_EQUALS(READ_UINT32(surface.getBasePtr(x, y)), surface.format.ARGBToColor(a, r, g, b));
	}

public:
	void testBC4MaterialMaskBothEndpointPalettes(){
		for(uint order=0;order<2;++order){
			auto data=fixture();data[13]=25;byte *block=data.data()+20;block[0]=order ? 20:200;block[1]=order ? 220:60;
			uint64 bits=0;for(uint i=0;i<16;++i)bits|=uint64(i%8)<<(3*i);for(uint i=0;i<6;++i)block[2+i]=bits>>(8*i);
			const byte high[]={200,60,180,160,140,120,100,80},low[]={20,220,60,100,140,180,0,255};
			Graphics::Surface surface;Common::String error;TS_ASSERT(Reevengi::HD::decodeTexture(data,surface,error));
			for(uint i=0;i<16;++i){const byte value=(order ? low:high)[i%8];checkPixel(surface,i%4,i/4,255,value,value,value);}surface.free();
		}
	}
	void testOriginalNormalMapFormat31RetainsBC3AlphaAndGreen(){
		Common::Array<byte> data=fixture();data.resize(36);data[13]=31;
		data[20]=127;data[21]=127;for(uint i=22;i<28;++i)data[i]=0;
		WRITE_LE_UINT16(data.data()+28,0x07e0);WRITE_LE_UINT16(data.data()+30,0x07e0);WRITE_LE_UINT32(data.data()+32,0);
		Graphics::Surface surface;Common::String error;TS_ASSERT(Reevengi::HD::decodeTexture(data,surface,error));
		checkPixel(surface,0,0,127,0,255,0);surface.free();data.pop_back();TS_ASSERT(!Reevengi::HD::decodeTexture(data,surface,error));
	}
	void testBC3AlphaModesAndFourColorRule() {
		for (uint mode = 0; mode < 2; ++mode) {
			Common::Array<byte> data = fixture();
			data.resize(36);
			data[13] = 24;
			data[20] = mode ? 10 : 255;
			data[21] = mode ? 110 : 0;
			uint64 indices = 0;
			for (uint i = 0; i < 16; ++i) indices |= uint64(i % 8) << (i * 3);
			for (uint i = 0; i < 6; ++i) data[22 + i] = (indices >> (i * 8)) & 255;
			// BC3 always uses four colors, even when endpoint 0 <= endpoint 1.
			WRITE_LE_UINT16(data.data() + 28, 0);
			WRITE_LE_UINT16(data.data() + 30, 0xffff);
			WRITE_LE_UINT32(data.data() + 32, 0xffffffffU);
			Graphics::Surface surface;
			Common::String error;
			TS_ASSERT(Reevengi::HD::decodeTexture(data, surface, error));
			const byte alphaHigh[] = {255, 0, 218, 182, 145, 109, 72, 36};
			const byte alphaLow[] = {10, 110, 30, 50, 70, 90, 0, 255};
			for (uint i = 0; i < 16; ++i)
				checkPixel(surface, i % 4, i / 4, mode ? alphaLow[i % 8] : alphaHigh[i % 8], 170, 170, 170);
			surface.free();
			data.pop_back();
			TS_ASSERT(!Reevengi::HD::decodeTexture(data, surface, error));
		}
	}

	void testBC1FourColorBlock() {
		const Common::Array<byte> data = fixture();
		Graphics::Surface surface;
		Common::String error;
		TS_ASSERT(Reevengi::HD::decodeTexture(data, surface, error));
		TS_ASSERT_EQUALS(surface.w, 4);
		TS_ASSERT_EQUALS(surface.h, 4);
		for (uint y = 0; y < 4; ++y) {
			checkPixel(surface, 0, y, 255, 255, 0, 0);
			checkPixel(surface, 1, y, 255, 0, 0, 255);
			checkPixel(surface, 2, y, 255, 170, 0, 85);
			checkPixel(surface, 3, y, 255, 85, 0, 170);
		}
		surface.free();
	}

	void testBC1TransparencyAndCroppedBlock() {
		Common::Array<byte> data = fixture(3, 2);
		WRITE_LE_UINT16(data.data() + 20, 0);
		WRITE_LE_UINT16(data.data() + 22, 0xffff);
		WRITE_LE_UINT32(data.data() + 24, 0xfffffffe);
		Graphics::Surface surface;
		Common::String error;
		TS_ASSERT(Reevengi::HD::decodeTexture(data, surface, error));
		TS_ASSERT_EQUALS(surface.w, 3);
		TS_ASSERT_EQUALS(surface.h, 2);
		checkPixel(surface, 0, 0, 255, 127, 127, 127);
		checkPixel(surface, 1, 0, 0, 0, 0, 0);
		checkPixel(surface, 2, 1, 0, 0, 0, 0);
		surface.free();
	}

	void testMalformedTextureHeadersAndBounds() {
		for (uint mode = 0; mode < 8; ++mode) {
			Common::Array<byte> data = fixture();
			switch (mode) {
			case 0: data.resize(19); break;
			case 1: data[4] = 112; break;
			case 2: data[12] = 6; break;
			case 3: WRITE_LE_UINT32(data.data() + 16, 0xfffffff0U); break;
			case 4: WRITE_LE_UINT32(data.data() + 16, 16); break;
			case 5: data.pop_back(); break;
			case 6: WRITE_LE_UINT32(data.data() + 8, 1 | (8191U << 6) | (8191U << 19)); break;
			case 7: data[13] = 14; break;
			}
			Graphics::Surface surface;
			Common::String error;
			TS_ASSERT(!Reevengi::HD::decodeTexture(data, surface, error));
			TS_ASSERT(!error.empty());
			TS_ASSERT(!surface.getPixels());
		}
	}

	void testBlockOrderAndMipOffset() {
		Common::Array<byte> data = fixture(8, 8);
		data.resize(64);
		WRITE_LE_UINT32(data.data() + 8, 2 | (8 << 6) | (8 << 19));
		WRITE_LE_UINT32(data.data() + 16, 24);
		WRITE_LE_UINT32(data.data() + 20, 56);
		const uint16 endpoints[] = { 0xf800, 0x07e0, 0x001f, 0xffff };
		for (uint block = 0; block < 4; ++block) {
			WRITE_LE_UINT16(data.data() + 24 + block * 8, endpoints[block]);
			WRITE_LE_UINT16(data.data() + 26 + block * 8, 0);
			WRITE_LE_UINT32(data.data() + 28 + block * 8, 0);
		}
		Graphics::Surface surface;
		Common::String error;
		TS_ASSERT(Reevengi::HD::decodeTexture(data, surface, error));
		checkPixel(surface, 0, 0, 255, 255, 0, 0);
		checkPixel(surface, 7, 0, 255, 0, 255, 0);
		checkPixel(surface, 0, 7, 255, 0, 0, 255);
		checkPixel(surface, 7, 7, 255, 255, 255, 255);
		surface.free();
		WRITE_LE_UINT32(data.data() + 20, 55);
		TS_ASSERT(!Reevengi::HD::decodeTexture(data, surface, error));
	}
};
