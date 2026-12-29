// d3dx9_41: texture creation, from sizes or from DDS files in memory.
#include <d3d9.h>

#include <algorithm>
#include <cstring>

#include "../shim.h"

namespace shim {
void* d3d9_host(uint32_t proxy);
uint32_t d3d9_wrap_texture(IDirect3DBaseTexture9* t);
}
using namespace shim;

namespace {
constexpr uint32_t kDefault = 0xFFFFFFFF, kFromFile = 0xFFFFFFFD, kInvalidData = 0x88760B59;

IDirect3DDevice9* device(uint32_t proxy) { return static_cast<IDirect3DDevice9*>(d3d9_host(proxy)); }
uint32_t size_or(uint32_t v, uint32_t d) { return v == 0 || v == kDefault || v == kFromFile ? d : v; }

HRESULT finish(HRESULT hr, IDirect3DBaseTexture9* t, uint32_t out) {
    wr32(out, SUCCEEDED(hr) ? d3d9_wrap_texture(t) : 0);
    if (FAILED(hr)) rt::log("d3dx9: texture creation failed %08X", uint32_t(hr));
    return hr;
}

struct Dds {
    uint32_t w, h, mips, block, bytes;  // block: 4 for DXTn, else 1; bytes per block or pixel
    D3DFORMAT format;
    const uint8_t* data;
    const uint8_t* end;
    bool cube;
};

bool parse(uint32_t ptr, uint32_t size, Dds& d) {
    const uint8_t* p = rt::host_ptr(ptr);
    auto u = [&](int o) { uint32_t v; std::memcpy(&v, p + o, 4); return v; };
    if (size < 128 || u(0) != 0x20534444) {
        rt::log("d3dx9: not a DDS file (%u bytes, magic %08X)", size, size >= 4 ? u(0) : 0);
        return false;
    }
    d = {u(16), u(12), std::max(u(28), 1u), 1, 4, D3DFMT_A8R8G8B8, p + 128, p + size, (u(112) & 0x200) != 0};
    const uint32_t flags = u(80), fourcc = u(84), bits = u(88), rmask = u(92), amask = u(104);
    if (flags & 4) {
        d.format = D3DFORMAT(fourcc);
        d.block = 4;
        d.bytes = fourcc == D3DFMT_DXT1 ? 8 : 16;
        if (fourcc != D3DFMT_DXT1 && fourcc != D3DFMT_DXT3 && fourcc != D3DFMT_DXT5) d.format = D3DFMT_UNKNOWN;
    } else if (bits == 32) {
        d.format = rmask == 0xFF ? (amask ? D3DFMT_A8B8G8R8 : D3DFMT_X8B8G8R8) : (amask ? D3DFMT_A8R8G8B8 : D3DFMT_X8R8G8B8);
    } else if (bits == 16) {
        d.bytes = 2;
        d.format = rmask == 0xF800 ? D3DFMT_R5G6B5 : rmask == 0x7C00 ? D3DFMT_A1R5G5B5 : rmask == 0x0F00 ? D3DFMT_A4R4G4B4
                                                                                                        : D3DFMT_A8L8;
    } else if (bits == 8) {
        d.bytes = 1;
        d.format = amask ? D3DFMT_A8 : D3DFMT_L8;
    } else {
        d.format = D3DFMT_UNKNOWN;
    }
    if (d.format == D3DFMT_UNKNOWN) rt::log("d3dx9: unsupported DDS format flags %X fourcc %08X bits %u", flags, fourcc, bits);
    return d.format != D3DFMT_UNKNOWN;
}

// Copies one level of the file into a locked level and advances the file pointer.
void copy_level(Dds& d, uint32_t level, void* bits, int pitch) {
    const uint32_t w = std::max(d.w >> level, 1u), h = std::max(d.h >> level, 1u);
    const uint32_t row = (w + d.block - 1) / d.block * d.bytes, rows = (h + d.block - 1) / d.block;
    for (uint32_t y = 0; y < rows; ++y) {
        if (d.data + row <= d.end) std::memcpy(static_cast<uint8_t*>(bits) + size_t(y) * pitch, d.data, row);
        d.data += row;
    }
}
}  // namespace

STDCALL(d3dx9_41, D3DXCreateTexture, 8) {  // (dev, w, h, mips, usage, format, pool, out)
    IDirect3DTexture9* t = nullptr;
    const HRESULT hr = device(a[0])->CreateTexture(size_or(a[1], 256), size_or(a[2], 256), a[3] == kDefault ? 0 : a[3], a[4],
                                                   a[5] == 0 ? D3DFMT_A8R8G8B8 : D3DFORMAT(a[5]), D3DPOOL(a[6]), &t, nullptr);
    return finish(hr, t, a[7]);
}
STDCALL(d3dx9_41, D3DXCreateCubeTexture, 7) {  // (dev, size, mips, usage, format, pool, out)
    IDirect3DCubeTexture9* t = nullptr;
    const HRESULT hr = device(a[0])->CreateCubeTexture(size_or(a[1], 256), a[2] == kDefault ? 0 : a[2], a[3],
                                                       a[4] == 0 ? D3DFMT_A8R8G8B8 : D3DFORMAT(a[4]), D3DPOOL(a[5]), &t, nullptr);
    return finish(hr, t, a[6]);
}
STDCALL(d3dx9_41, D3DXCreateVolumeTexture, 9) {  // (dev, w, h, depth, mips, usage, format, pool, out)
    IDirect3DVolumeTexture9* t = nullptr;
    const HRESULT hr = device(a[0])->CreateVolumeTexture(a[1], a[2], a[3], a[4] == kDefault ? 0 : a[4], a[5], D3DFORMAT(a[6]),
                                                         D3DPOOL(a[7]), &t, nullptr);
    return finish(hr, t, a[8]);
}

// (dev, data, size, w, h, mips, usage, format, pool, filter, mipfilter, colorkey, info, palette, out)
STDCALL(d3dx9_41, D3DXCreateTextureFromFileInMemoryEx, 15) {
    Dds d;
    if (!parse(a[1], a[2], d)) {
        wr32(a[14], 0);
        return kInvalidData;
    }
    IDirect3DTexture9* t = nullptr;
    HRESULT hr = device(a[0])->CreateTexture(d.w, d.h, d.mips, a[6], d.format, D3DPOOL(a[8]), &t, nullptr);
    for (uint32_t l = 0; SUCCEEDED(hr) && l < d.mips; ++l) {
        D3DLOCKED_RECT r{};
        hr = t->LockRect(l, &r, nullptr, 0);
        if (SUCCEEDED(hr)) {
            copy_level(d, l, r.pBits, r.Pitch);
            t->UnlockRect(l);
        }
    }
    if (a[12]) {  // D3DXIMAGE_INFO
        const uint32_t info[7] = {d.w, d.h, 1, d.mips, uint32_t(d.format), D3DRTYPE_TEXTURE, 4 /*D3DXIFF_DDS*/};
        std::memcpy(rt::host_ptr(a[12]), info, sizeof info);
    }
    return finish(hr, t, a[14]);
}
// (dev, data, size, edge, mips, usage, format, pool, filter, mipfilter, colorkey, info, palette, out)
STDCALL(d3dx9_41, D3DXCreateCubeTextureFromFileInMemoryEx, 14) {
    Dds d;
    if (!parse(a[1], a[2], d) || !d.cube) {
        wr32(a[13], 0);
        return kInvalidData;
    }
    IDirect3DCubeTexture9* t = nullptr;
    HRESULT hr = device(a[0])->CreateCubeTexture(d.w, d.mips, a[5], d.format, D3DPOOL(a[7]), &t, nullptr);
    for (uint32_t face = 0; SUCCEEDED(hr) && face < 6; ++face)
        for (uint32_t l = 0; SUCCEEDED(hr) && l < d.mips; ++l) {
            D3DLOCKED_RECT r{};
            hr = t->LockRect(D3DCUBEMAP_FACES(face), l, &r, nullptr, 0);
            if (SUCCEEDED(hr)) {
                copy_level(d, l, r.pBits, r.Pitch);
                t->UnlockRect(D3DCUBEMAP_FACES(face), l);
            }
        }
    return finish(hr, t, a[13]);
}
STDCALL(d3dx9_41, D3DXCreateVolumeTextureFromFileInMemoryEx, 16) {
    rt::log("d3dx9: volume texture from file is not supported");
    wr32(a[15], 0);
    return kInvalidData;
}
STDCALL(d3dx9_41, D3DXLoadSurfaceFromSurface, 8) {
    rt::log("d3dx9: D3DXLoadSurfaceFromSurface is not supported");
    return D3D_OK;
}
STDCALL(d3dx9_41, D3DXSaveTextureToFileA, 4) { return D3D_OK; }
