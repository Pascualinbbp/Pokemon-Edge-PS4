#include "graphicsDevice.hpp"
#include <cstdio>
#include "../../utils/core/fileUtil.hpp"
#include "../../utils/core/loggerUtil.hpp"
#include "../../utils/graphics/d3dUtil.hpp"
#include "../../utils/graphics/imageUtil.hpp"
#include "../../utils/platform/platformIo.hpp"

using Microsoft::WRL::ComPtr;

namespace {
    ComPtr<ID3D11Device> g_device;
    ComPtr<ID3D11DeviceContext> g_context;
    ComPtr<ID3D11RenderTargetView> g_rtv;
    ComPtr<ID3D11DepthStencilView> g_dsv;
    std::vector<uint32_t> g_pixels;
    int g_width = 0;
    int g_height = 0;
}

namespace GraphicsDevice {

    void init() {
        g_width = Platform::RENDER_WIDTH;
        g_height = Platform::RENDER_HEIGHT;
        g_pixels.assign(static_cast<size_t>(g_width) * g_height, 0xFF000000u);
        g_device = ComPtr<ID3D11Device>(new ID3D11Device());
        g_context = ComPtr<ID3D11DeviceContext>(new ID3D11DeviceContext());
        g_device->Release(); g_context->Release(); // 'new' deja una referencia de más: la del propio ComPtr basta

        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width = static_cast<UINT>(g_width);
        desc.Height = static_cast<UINT>(g_height);
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        ComPtr<ID3D11Texture2D> backBuffer;
        D3dUtil::check(g_device->CreateTexture2D(&desc, nullptr, &backBuffer), "CreateTexture2D (back buffer)");
        backBuffer->external = g_pixels.data();
        D3dUtil::check(g_device->CreateRenderTargetView(backBuffer.Get(), nullptr, &g_rtv), "CreateRenderTargetView");

        desc.Format = DXGI_FORMAT_D32_FLOAT;
        desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> depthTexture;
        D3dUtil::check(g_device->CreateTexture2D(&desc, nullptr, &depthTexture), "CreateTexture2D (depth)");
        D3dUtil::check(g_device->CreateDepthStencilView(depthTexture.Get(), nullptr, &g_dsv), "CreateDepthStencilView");
    }

    void cleanup() {
        if (g_context) g_context->OMSetRenderTargets(0, nullptr, nullptr);
        g_rtv.Reset();
        g_dsv.Reset();
        g_context.Reset();
        g_device.Reset();
    }

    void beginFrame(const float clearColor[4]) {
        if (!g_rtv || !g_dsv) return;

        ID3D11RenderTargetView* rtv = g_rtv.Get();
        g_context->OMSetRenderTargets(1, &rtv, g_dsv.Get());
        g_context->ClearRenderTargetView(rtv, clearColor);
        g_context->ClearDepthStencilView(g_dsv.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

        const D3D11_VIEWPORT viewport = { 0.0f, 0.0f, static_cast<float>(g_width), static_cast<float>(g_height), 0.0f, 1.0f };
        g_context->RSSetViewports(1, &viewport);
    }

    // Termina lo pendiente del rasterizador y manda el fotograma a la pantalla.
    void present() {
        g_context->Flush();
        Platform::present(g_pixels.data(), g_width, g_height);
    }

    bool loadTexture(const std::filesystem::path& path, Texture& out) {
        const auto bytes = FileUtil::readBinary(path);
        if (!bytes) {
            Logger::logError("GRAPHICS", "No se pudo abrir la textura: " + path.string());
            return false;
        }
        return loadTexture(*bytes, path.string(), out);
    }

    bool loadTexture(const std::vector<unsigned char>& bytes, const std::string& name, Texture& out) {
        const auto image = ImageUtil::decode(bytes);
        if (!image) {
            Logger::logError("GRAPHICS", "No se pudo decodificar la textura: " + name);
            return false;
        }

        D3D11_TEXTURE2D_DESC desc = {};
        desc.Width = image->width;
        desc.Height = image->height;
        desc.MipLevels = 1;
        desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

        const D3D11_SUBRESOURCE_DATA data = { image->pixels.get(), static_cast<UINT>(image->width * 4), 0 };
        ComPtr<ID3D11Texture2D> texture;
        HRESULT hr = g_device->CreateTexture2D(&desc, &data, &texture);
        if (SUCCEEDED(hr)) hr = g_device->CreateShaderResourceView(texture.Get(), nullptr, &out.srv);
        if (FAILED(hr)) {
            Logger::logError("GRAPHICS", "No se pudo crear la textura en GPU: " + name);
            return false;
        }

        out.width = image->width;
        out.height = image->height;
        return true;
    }

    ID3D11Device* device() { return g_device.Get(); }
    ID3D11DeviceContext* context() { return g_context.Get(); }
    uint32_t* pixels() { return g_pixels.data(); }
    int width() { return g_width; }
    int height() { return g_height; }

} // namespace GraphicsDevice