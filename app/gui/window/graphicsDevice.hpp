#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <d3d11.h>
#include <wrl/client.h>

struct Texture {
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> srv;
    int width = 0;
    int height = 0;
};

// Dispositivo gráfico: rasterizador por software (la GPU de PS4 no admite shaders propios sin PSSL precompilado) con el mismo
// interfaz D3D11 que la versión de Windows. El fotograma se dibuja en un búfer de CPU y se presenta con sceVideoOut.
namespace GraphicsDevice {
    void init();
    void cleanup();

    void beginFrame(const float clearColor[4]); // bind RT + clear + viewport
    void present();

    bool loadTexture(const std::filesystem::path& path, Texture& out);
    bool loadTexture(const std::vector<unsigned char>& bytes, const std::string& name, Texture& out); // desde memoria; 'name' solo para el log

    ID3D11Device* device();
    ID3D11DeviceContext* context();
    uint32_t* pixels();   // 0xAARRGGBB; lo usa también el renderizador de la interfaz
    int width();
    int height();
}
