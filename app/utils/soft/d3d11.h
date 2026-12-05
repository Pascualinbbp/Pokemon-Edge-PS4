#pragma once
// Capa de compatibilidad "D3D11" sobre el rasterizador por software. Implementa SOLO lo que usa Pokémon Edge, con la misma firma que
// Direct3D 11, así renderer3D.cpp / model.hpp / gpuMesh.hpp / textureUtil.hpp son idénticos a los de la versión de Windows.
#include <atomic>
#include <cstdint>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include "sal.h"
#include "wrl/client.h"
#include "softRaster.hpp"

using UINT = unsigned int;
using HRESULT = long;
using BOOL = int;
using FLOAT = float;
using UINT8 = unsigned char;
using SIZE_T = size_t;
#ifndef TRUE
#define TRUE 1
#define FALSE 0
#endif
#ifndef S_OK
#define S_OK ((HRESULT)0)
#define E_FAIL ((HRESULT)0x80004005L)
#define E_INVALIDARG ((HRESULT)0x80070057L)
#define SUCCEEDED(hr) (((HRESULT)(hr)) >= 0)
#define FAILED(hr) (((HRESULT)(hr)) < 0)
#endif
#ifndef _countof
#define _countof(a) (sizeof(a) / sizeof((a)[0]))
#endif
#define D3D11_FLOAT32_MAX (3.402823466e+38f)
#define D3D11_APPEND_ALIGNED_ELEMENT (0xffffffff)
#define D3D11_SDK_VERSION 7
#define D3DCOMPILE_ENABLE_STRICTNESS 0x800
#define D3DCOMPILE_OPTIMIZATION_LEVEL3 0x8000

enum DXGI_FORMAT { DXGI_FORMAT_UNKNOWN = 0, DXGI_FORMAT_R32G32B32A32_FLOAT = 2, DXGI_FORMAT_R32G32B32_FLOAT = 6, DXGI_FORMAT_R8G8B8A8_UNORM = 28,
                   DXGI_FORMAT_R32_TYPELESS = 39, DXGI_FORMAT_D32_FLOAT = 40, DXGI_FORMAT_R32_FLOAT = 41, DXGI_FORMAT_R32_UINT = 42,
                   DXGI_FORMAT_D24_UNORM_S8_UINT = 45, DXGI_FORMAT_R16_UINT = 57 };
enum D3D11_USAGE { D3D11_USAGE_DEFAULT = 0, D3D11_USAGE_IMMUTABLE = 1, D3D11_USAGE_DYNAMIC = 2 };
enum D3D11_BIND_FLAG { D3D11_BIND_VERTEX_BUFFER = 1, D3D11_BIND_INDEX_BUFFER = 2, D3D11_BIND_CONSTANT_BUFFER = 4, D3D11_BIND_SHADER_RESOURCE = 8, D3D11_BIND_DEPTH_STENCIL = 0x40 };
enum D3D11_CPU_ACCESS_FLAG { D3D11_CPU_ACCESS_WRITE = 0x10000 };
enum D3D11_MAP { D3D11_MAP_WRITE_DISCARD = 4 };
enum D3D11_CLEAR_FLAG { D3D11_CLEAR_DEPTH = 1, D3D11_CLEAR_STENCIL = 2 };
enum D3D11_PRIMITIVE_TOPOLOGY { D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST = 4 };
enum D3D11_INPUT_CLASSIFICATION { D3D11_INPUT_PER_VERTEX_DATA = 0 };
enum D3D11_FILL_MODE { D3D11_FILL_SOLID = 3 };
enum D3D11_CULL_MODE { D3D11_CULL_NONE = 1, D3D11_CULL_FRONT = 2, D3D11_CULL_BACK = 3 };
enum D3D11_COMPARISON_FUNC { D3D11_COMPARISON_NEVER = 1, D3D11_COMPARISON_LESS, D3D11_COMPARISON_EQUAL, D3D11_COMPARISON_LESS_EQUAL, D3D11_COMPARISON_GREATER,
                             D3D11_COMPARISON_NOT_EQUAL, D3D11_COMPARISON_GREATER_EQUAL, D3D11_COMPARISON_ALWAYS };
enum D3D11_DEPTH_WRITE_MASK { D3D11_DEPTH_WRITE_MASK_ZERO = 0, D3D11_DEPTH_WRITE_MASK_ALL = 1 };
enum D3D11_BLEND { D3D11_BLEND_ZERO = 1, D3D11_BLEND_ONE = 2, D3D11_BLEND_SRC_COLOR = 3, D3D11_BLEND_INV_SRC_COLOR = 4, D3D11_BLEND_SRC_ALPHA = 5,
                   D3D11_BLEND_INV_SRC_ALPHA = 6, D3D11_BLEND_DEST_ALPHA = 7, D3D11_BLEND_INV_DEST_ALPHA = 8, D3D11_BLEND_DEST_COLOR = 9, D3D11_BLEND_INV_DEST_COLOR = 10 };
enum D3D11_BLEND_OP { D3D11_BLEND_OP_ADD = 1 };
enum D3D11_COLOR_WRITE_ENABLE { D3D11_COLOR_WRITE_ENABLE_ALL = 15 };
enum D3D11_FILTER { D3D11_FILTER_MIN_MAG_MIP_LINEAR = 0x15, D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT = 0x94 };
enum D3D11_TEXTURE_ADDRESS_MODE { D3D11_TEXTURE_ADDRESS_WRAP = 1, D3D11_TEXTURE_ADDRESS_MIRROR, D3D11_TEXTURE_ADDRESS_CLAMP, D3D11_TEXTURE_ADDRESS_BORDER };
enum D3D11_SRV_DIMENSION { D3D11_SRV_DIMENSION_TEXTURE2D = 4 };
enum D3D11_DSV_DIMENSION { D3D11_DSV_DIMENSION_TEXTURE2D = 3 };
enum D3D_FEATURE_LEVEL { D3D_FEATURE_LEVEL_11_0 = 0xb000 };

struct D3D11_SUBRESOURCE_DATA { const void* pSysMem; UINT SysMemPitch; UINT SysMemSlicePitch; };
struct D3D11_BUFFER_DESC { UINT ByteWidth = 0; D3D11_USAGE Usage = D3D11_USAGE_DEFAULT; UINT BindFlags = 0; UINT CPUAccessFlags = 0; UINT MiscFlags = 0; UINT StructureByteStride = 0; };
struct D3D11_SAMPLE_DESC_ { UINT Count = 1; UINT Quality = 0; };
struct DXGI_SAMPLE_DESC { UINT Count; UINT Quality; };
struct D3D11_TEXTURE2D_DESC { UINT Width; UINT Height; UINT MipLevels; UINT ArraySize; DXGI_FORMAT Format; DXGI_SAMPLE_DESC SampleDesc; D3D11_USAGE Usage; UINT BindFlags; UINT CPUAccessFlags; UINT MiscFlags; };
struct D3D11_INPUT_ELEMENT_DESC { const char* SemanticName; UINT SemanticIndex; DXGI_FORMAT Format; UINT InputSlot; UINT AlignedByteOffset; D3D11_INPUT_CLASSIFICATION InputSlotClass; UINT InstanceDataStepRate; };
struct D3D11_DEPTH_STENCIL_DESC { BOOL DepthEnable; D3D11_DEPTH_WRITE_MASK DepthWriteMask; D3D11_COMPARISON_FUNC DepthFunc; BOOL StencilEnable; UINT8 StencilReadMask, StencilWriteMask; };
struct D3D11_RENDER_TARGET_BLEND_DESC { BOOL BlendEnable; D3D11_BLEND SrcBlend, DestBlend; D3D11_BLEND_OP BlendOp; D3D11_BLEND SrcBlendAlpha, DestBlendAlpha; D3D11_BLEND_OP BlendOpAlpha; UINT8 RenderTargetWriteMask; };
struct D3D11_BLEND_DESC { BOOL AlphaToCoverageEnable; BOOL IndependentBlendEnable; D3D11_RENDER_TARGET_BLEND_DESC RenderTarget[8]; };
struct D3D11_SAMPLER_DESC { D3D11_FILTER Filter; D3D11_TEXTURE_ADDRESS_MODE AddressU, AddressV, AddressW; FLOAT MipLODBias; UINT MaxAnisotropy; D3D11_COMPARISON_FUNC ComparisonFunc; FLOAT BorderColor[4]; FLOAT MinLOD, MaxLOD; };
struct D3D11_RASTERIZER_DESC { D3D11_FILL_MODE FillMode; D3D11_CULL_MODE CullMode; BOOL FrontCounterClockwise; int DepthBias; FLOAT DepthBiasClamp; FLOAT SlopeScaledDepthBias; BOOL DepthClipEnable, ScissorEnable, MultisampleEnable, AntialiasedLineEnable; };
struct D3D11_SHADER_RESOURCE_VIEW_DESC { DXGI_FORMAT Format; D3D11_SRV_DIMENSION ViewDimension; struct { UINT MostDetailedMip, MipLevels; } Texture2D; };
struct D3D11_DEPTH_STENCIL_VIEW_DESC { DXGI_FORMAT Format; D3D11_DSV_DIMENSION ViewDimension; UINT Flags; struct { UINT MipSlice; } Texture2D; };
struct D3D11_VIEWPORT { FLOAT TopLeftX, TopLeftY, Width, Height, MinDepth, MaxDepth; };
struct D3D11_MAPPED_SUBRESOURCE { void* pData; UINT RowPitch; UINT DepthPitch; };

// ---- objetos ---------------------------------------------------------------------------------------------------------------------
struct ID3D11Object {
    std::atomic<unsigned long> refs{ 1 };
    virtual ~ID3D11Object() = default;
    unsigned long AddRef() { return ++refs; }
    unsigned long Release() { const unsigned long n = --refs; if (n == 0) delete this; return n; }
};
// Los objetos se crean con refs = 1 (la referencia que recibe el ComPtr de salida).
template <typename T> inline void softOut(T** out, T* obj) { *out = obj; }

struct ID3D11DeviceChild : ID3D11Object {};
struct ID3D11Buffer : ID3D11DeviceChild { D3D11_BUFFER_DESC desc; std::vector<uint8_t> data; unsigned version = 1; void GetDesc(D3D11_BUFFER_DESC* d) const { *d = desc; } };
struct ID3D11Texture2D : ID3D11DeviceChild {
    D3D11_TEXTURE2D_DESC desc{};
    SoftTexture color;        // formato de color
    SoftDepthMap depthMap;    // formato de profundidad / R32
    bool isDepth = false;
    // Si es el búfer de la pantalla, apunta al almacenamiento externo.
    uint32_t* external = nullptr;
    void GetDesc(D3D11_TEXTURE2D_DESC* d) const { *d = desc; }
};
struct ID3D11ShaderResourceView : ID3D11DeviceChild { Microsoft::WRL::ComPtr<ID3D11Texture2D> texture; };
struct ID3D11RenderTargetView : ID3D11DeviceChild { Microsoft::WRL::ComPtr<ID3D11Texture2D> texture; };
struct ID3D11DepthStencilView : ID3D11DeviceChild { Microsoft::WRL::ComPtr<ID3D11Texture2D> texture; };
struct ID3D11VertexShader : ID3D11DeviceChild { SoftShaders::VsFn fn = nullptr; int varying = 0; };
struct ID3D11PixelShader : ID3D11DeviceChild { SoftShaders::PsFn fn = nullptr; bool usesTexture = false; };
struct ID3D11InputLayout : ID3D11DeviceChild {};
struct ID3D11SamplerState : ID3D11DeviceChild { D3D11_SAMPLER_DESC desc; };
struct ID3D11RasterizerState : ID3D11DeviceChild { D3D11_RASTERIZER_DESC desc; };
struct ID3D11DepthStencilState : ID3D11DeviceChild { D3D11_DEPTH_STENCIL_DESC desc; };
struct ID3D11BlendState : ID3D11DeviceChild { D3D11_BLEND_DESC desc; };
struct ID3DBlob : ID3D11Object { std::string entry; bool vertex = false; const void* GetBufferPointer() const { return entry.c_str(); } size_t GetBufferSize() const { return entry.size() + 1; } };

struct ID3D11DeviceContext : ID3D11Object {
    Soft::Rasterizer raster;

    // Cada operación que cambie un recurso o el destino termina antes lo pendiente (el dibujo es diferido y por franjas).
    void Flush() { raster.flush(); m_keep.clear(); }

    void OMSetRenderTargets(UINT n, ID3D11RenderTargetView* const* rtv, ID3D11DepthStencilView* dsv) {
        Flush();
        m_rtv = (n > 0 && rtv && rtv[0]) ? rtv[0] : nullptr; m_dsv = dsv;
        Soft::Target t;
        ID3D11Texture2D* ct = m_rtv ? m_rtv->texture.Get() : nullptr;
        ID3D11Texture2D* dt = m_dsv ? m_dsv->texture.Get() : nullptr;
        if (ct) { t.color = ct->external ? ct->external : ct->color.mips[0].data(); t.width = static_cast<int>(ct->desc.Width); t.height = static_cast<int>(ct->desc.Height); }
        if (dt) { t.depth = dt->depthMap.depth.data(); t.width = dt->depthMap.width; t.height = dt->depthMap.height; }
        raster.setTarget(t);
    }
    void OMGetRenderTargets(UINT, ID3D11RenderTargetView** rtv, ID3D11DepthStencilView** dsv) {
        if (rtv) { *rtv = m_rtv.Get(); if (m_rtv) m_rtv->AddRef(); }
        if (dsv) { *dsv = m_dsv.Get(); if (m_dsv) m_dsv->AddRef(); }
    }
    void ClearRenderTargetView(ID3D11RenderTargetView*, const float c[4]) {
        Flush();
        auto b = [](float v) { return static_cast<uint32_t>(v <= 0 ? 0 : (v >= 1 ? 255 : v * 255.0f + 0.5f)); };
        raster.clearColor(0xFF000000u | (b(c[0]) << 16) | (b(c[1]) << 8) | b(c[2]));
    }
    void ClearDepthStencilView(ID3D11DepthStencilView*, UINT, float d, UINT8) { Flush(); raster.clearDepth(d); }
    void RSSetViewports(UINT, const D3D11_VIEWPORT* v) { m_viewport = *v; Soft::Viewport s; s.x = v->TopLeftX; s.y = v->TopLeftY; s.w = v->Width; s.h = v->Height; s.minZ = v->MinDepth; s.maxZ = v->MaxDepth; raster.setViewport(s); }
    void RSGetViewports(UINT* n, D3D11_VIEWPORT* v) { if (v) *v = m_viewport; if (n) *n = 1; }
    void RSSetState(ID3D11RasterizerState* s) { m_rs = s; }
    void OMSetBlendState(ID3D11BlendState* s, const float*, UINT) { m_bs = s; }
    void OMSetDepthStencilState(ID3D11DepthStencilState* s, UINT) { m_ds = s; }
    void IASetInputLayout(ID3D11InputLayout* l) { m_layout = l; }
    void IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY) {}
    void IASetVertexBuffers(UINT, UINT, ID3D11Buffer* const* b, const UINT* stride, const UINT* offset) { m_vb = b[0]; m_stride = stride[0]; m_vbOffset = offset[0]; }
    void IASetIndexBuffer(ID3D11Buffer* b, DXGI_FORMAT f, UINT offset) { m_ib = b; m_ibFormat = f; m_ibOffset = offset; }
    void VSSetShader(ID3D11VertexShader* s, void* const*, UINT) { m_vs = s; }
    void PSSetShader(ID3D11PixelShader* s, void* const*, UINT) { m_ps = s; }
    void VSSetConstantBuffers(UINT start, UINT n, ID3D11Buffer* const* b) { for (UINT i = 0; i < n && start + i < 2; ++i) m_cb[start + i] = b[i]; }
    void PSSetConstantBuffers(UINT, UINT, ID3D11Buffer* const*) {} // los shaders de píxel leen los mismos registros (b0/b1)
    void PSSetShaderResources(UINT start, UINT n, ID3D11ShaderResourceView* const* v) { for (UINT i = 0; i < n && start + i < 2; ++i) m_srv[start + i] = v[i]; }
    void PSSetSamplers(UINT start, UINT n, ID3D11SamplerState* const* s) { for (UINT i = 0; i < n && start + i < 2; ++i) m_sampler[start + i] = s[i]; }

    void UpdateSubresource(ID3D11Buffer* b, UINT, const void*, const void* src, UINT, UINT) {
        if (b->data.size() < b->desc.ByteWidth) b->data.resize(b->desc.ByteWidth);
        std::memcpy(b->data.data(), src, b->desc.ByteWidth); ++b->version;
    }
    HRESULT Map(ID3D11Buffer* b, UINT, D3D11_MAP, UINT, D3D11_MAPPED_SUBRESOURCE* out) {
        if (b->data.size() < b->desc.ByteWidth) b->data.resize(b->desc.ByteWidth);
        out->pData = b->data.data(); out->RowPitch = out->DepthPitch = b->desc.ByteWidth; ++b->version; return S_OK;
    }
    void Unmap(ID3D11Buffer*, UINT) {}

    void Draw(UINT count, UINT) { drawImpl(count, 0, false); }
    void DrawIndexed(UINT count, UINT start, int base) { drawImpl(count, start, true, base); }

    private:
    Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_rtv; Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_dsv;
    Microsoft::WRL::ComPtr<ID3D11RasterizerState> m_rs; Microsoft::WRL::ComPtr<ID3D11BlendState> m_bs; Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_ds;
    Microsoft::WRL::ComPtr<ID3D11InputLayout> m_layout; Microsoft::WRL::ComPtr<ID3D11Buffer> m_vb, m_ib, m_cb[2];
    Microsoft::WRL::ComPtr<ID3D11VertexShader> m_vs; Microsoft::WRL::ComPtr<ID3D11PixelShader> m_ps;
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv[2]; Microsoft::WRL::ComPtr<ID3D11SamplerState> m_sampler[2];
    UINT m_stride = 0, m_vbOffset = 0, m_ibOffset = 0; DXGI_FORMAT m_ibFormat = DXGI_FORMAT_R16_UINT;
    D3D11_VIEWPORT m_viewport{};
    std::vector<Microsoft::WRL::ComPtr<ID3D11Object>> m_keep;
    std::shared_ptr<std::vector<float>> m_frameCopy; const ID3D11Buffer* m_frameSrc = nullptr; unsigned m_frameVersion = 0;

    void drawImpl(UINT count, UINT start, bool indexed, int base = 0) {
        using namespace SoftShaders;
        if (!m_vs || count < 3 || !m_cb[0] || !m_cb[1]) return;
        Soft::DrawState st;
        st.vs = m_vs->fn; st.ps = m_ps ? m_ps->fn : nullptr; st.numVarying = m_vs->varying;
        std::memcpy(st.object, m_cb[0]->data.data(), sizeof(st.object));
        if (m_frameSrc != m_cb[1].Get() || m_frameVersion != m_cb[1]->version) {
            m_frameCopy = std::make_shared<std::vector<float>>(148);
            std::memcpy(m_frameCopy->data(), m_cb[1]->data.data(), 148 * sizeof(float));
            m_frameSrc = m_cb[1].Get(); m_frameVersion = m_cb[1]->version;
        }
        st.frame = m_frameCopy;
        if (m_srv[0] && m_srv[0]->texture) { st.shadow = &m_srv[0]->texture->depthMap; m_keep.push_back(m_srv[0]->texture); }
        if (m_srv[1] && m_srv[1]->texture && m_ps && m_ps->usesTexture) {
            st.texture = &m_srv[1]->texture->color; m_keep.push_back(m_srv[1]->texture);
            st.wrap = !m_sampler[1] || m_sampler[1]->desc.AddressU == D3D11_TEXTURE_ADDRESS_WRAP;
        }
        if (m_bs && m_bs->desc.RenderTarget[0].BlendEnable) {
            st.blend.enable = true; st.blend.src = m_bs->desc.RenderTarget[0].SrcBlend; st.blend.dst = m_bs->desc.RenderTarget[0].DestBlend;
        }
        if (m_ds) { st.depthTest = m_ds->desc.DepthEnable != 0; st.depthWrite = m_ds->desc.DepthWriteMask != D3D11_DEPTH_WRITE_MASK_ZERO; st.depthFunc = static_cast<Soft::Cmp>(m_ds->desc.DepthFunc); }
        if (m_rs) { st.cull = static_cast<Soft::Cull>(m_rs->desc.CullMode); st.frontCcw = m_rs->desc.FrontCounterClockwise != 0; st.slopeBias = m_rs->desc.SlopeScaledDepthBias * 1.0e-5f; }
        // Sin buffer de color solo hay profundidad (pasada de sombras): el shader de píxel no se ejecuta.
        if (!raster.target().color) st.ps = nullptr;
        if (st.ps == nullptr && !raster.target().depth) return;
        const uint32_t state = raster.beginDraw(st);

        const uint8_t* vbytes = (m_vb && m_layout) ? m_vb->data.data() + m_vbOffset : nullptr;
        const uint8_t* ib = m_ib ? m_ib->data.data() + m_ibOffset : nullptr;
        struct Cache { int64_t key = -1; VsOut out; } cache[32];
        auto shade = [&](int64_t index) -> const VsOut& {
            Cache& c = cache[index & 31];
            if (c.key != index) { c.key = index; Env env; env.object = st.object; env.frame = st.frame->data(); st.vs(env, vbytes ? vbytes + static_cast<size_t>(index) * m_stride : nullptr, static_cast<uint32_t>(index), c.out); }
            return c.out;
        };
        auto fetch = [&](UINT i) -> int64_t {
            if (!indexed) return static_cast<int64_t>(start) + i;
            return static_cast<int64_t>(m_ibFormat == DXGI_FORMAT_R16_UINT ? reinterpret_cast<const uint16_t*>(ib)[start + i] : reinterpret_cast<const uint32_t*>(ib)[start + i]) + base;
        };
        for (UINT i = 0; i + 2 < count; i += 3) {
            const int64_t i0 = fetch(i), i1 = fetch(i + 1), i2 = fetch(i + 2);
            VsOut a = shade(i0); VsOut b = shade(i1); VsOut c = shade(i2);
            raster.addTriangle(state, a, b, c);
        }
    }
};
using ID3D11DeviceContextPtr = Microsoft::WRL::ComPtr<ID3D11DeviceContext>;

struct ID3D11Device : ID3D11Object {
    HRESULT CreateBuffer(const D3D11_BUFFER_DESC* d, const D3D11_SUBRESOURCE_DATA* init, ID3D11Buffer** out) {
        auto* b = new ID3D11Buffer(); b->desc = *d; b->data.assign(d->ByteWidth, 0);
        if (init && init->pSysMem) std::memcpy(b->data.data(), init->pSysMem, d->ByteWidth);
        *out = b; return S_OK;
    }
    HRESULT CreateTexture2D(const D3D11_TEXTURE2D_DESC* d, const D3D11_SUBRESOURCE_DATA* init, ID3D11Texture2D** out) {
        auto* t = new ID3D11Texture2D(); t->desc = *d;
        if (d->Format == DXGI_FORMAT_R8G8B8A8_UNORM) {
            t->color.width = static_cast<int>(d->Width); t->color.height = static_cast<int>(d->Height);
            const UINT levels = d->MipLevels ? d->MipLevels : 1;
            t->color.mips.resize(levels);
            int w = t->color.width, h = t->color.height;
            for (UINT l = 0; l < levels; ++l) {
                t->color.mips[l].assign(static_cast<size_t>(w) * h, 0xFF000000u);
                if (init) for (int y = 0; y < h; ++y) std::memcpy(t->color.mips[l].data() + static_cast<size_t>(y) * w, static_cast<const uint8_t*>(init[l].pSysMem) + static_cast<size_t>(y) * init[l].SysMemPitch, static_cast<size_t>(w) * 4);
                w = (std::max)(1, w / 2); h = (std::max)(1, h / 2);
            }
        } else {
            t->isDepth = true;
            t->depthMap.width = static_cast<int>(d->Width); t->depthMap.height = static_cast<int>(d->Height);
            t->depthMap.depth.assign(static_cast<size_t>(d->Width) * d->Height, 1.0f);
        }
        *out = t; return S_OK;
    }
    HRESULT CreateShaderResourceView(ID3D11Texture2D* t, const D3D11_SHADER_RESOURCE_VIEW_DESC*, ID3D11ShaderResourceView** out) { auto* v = new ID3D11ShaderResourceView(); v->texture = t; *out = v; return S_OK; }
    HRESULT CreateRenderTargetView(ID3D11Texture2D* t, const void*, ID3D11RenderTargetView** out) { auto* v = new ID3D11RenderTargetView(); v->texture = t; *out = v; return S_OK; }
    HRESULT CreateDepthStencilView(ID3D11Texture2D* t, const D3D11_DEPTH_STENCIL_VIEW_DESC*, ID3D11DepthStencilView** out) { auto* v = new ID3D11DepthStencilView(); v->texture = t; *out = v; return S_OK; }
    HRESULT CreateVertexShader(const void* code, SIZE_T, void*, ID3D11VertexShader** out) {
        const SoftShaders::VsEntry* e = SoftShaders::findVs(static_cast<const char*>(code)); if (!e) return E_FAIL;
        auto* s = new ID3D11VertexShader(); s->fn = e->fn;
        const std::string n = e->name; s->varying = n == "VS" ? 10 : n == "VS_WATER" ? 7 : n == "VS_SKY" ? 2 : 0;
        *out = s; return S_OK;
    }
    HRESULT CreatePixelShader(const void* code, SIZE_T, void*, ID3D11PixelShader** out) {
        const SoftShaders::PsEntry* e = SoftShaders::findPs(static_cast<const char*>(code)); if (!e) return E_FAIL;
        auto* s = new ID3D11PixelShader(); s->fn = e->fn; s->usesTexture = e->usesTexture; *out = s; return S_OK;
    }
    HRESULT CreateInputLayout(const D3D11_INPUT_ELEMENT_DESC*, UINT, const void*, SIZE_T, ID3D11InputLayout** out) { *out = new ID3D11InputLayout(); return S_OK; }
    HRESULT CreateDepthStencilState(const D3D11_DEPTH_STENCIL_DESC* d, ID3D11DepthStencilState** out) { auto* s = new ID3D11DepthStencilState(); s->desc = *d; *out = s; return S_OK; }
    HRESULT CreateBlendState(const D3D11_BLEND_DESC* d, ID3D11BlendState** out) { auto* s = new ID3D11BlendState(); s->desc = *d; *out = s; return S_OK; }
    HRESULT CreateSamplerState(const D3D11_SAMPLER_DESC* d, ID3D11SamplerState** out) { auto* s = new ID3D11SamplerState(); s->desc = *d; *out = s; return S_OK; }
    HRESULT CreateRasterizerState(const D3D11_RASTERIZER_DESC* d, ID3D11RasterizerState** out) { auto* s = new ID3D11RasterizerState(); s->desc = *d; *out = s; return S_OK; }
    HRESULT GetDeviceRemovedReason() { return S_OK; }
};
