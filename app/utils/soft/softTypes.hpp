#pragma once
#include <cstdint>
#include <vector>

// Recursos y firmas de los shaders portados a C++.
struct SoftTexture {
    int width = 0, height = 0;
    std::vector<std::vector<uint32_t>> mips; // bytes R, G, B, A (R en el byte bajo); mips[0] a resolución completa
};

struct SoftDepthMap {
    int width = 0, height = 0;
    std::vector<float> depth;
    float at(int x, int y) const { return (x < 0 || y < 0 || x >= width || y >= height) ? 1.0f : depth[static_cast<size_t>(y) * width + x]; }
};

namespace SoftShaders {
    constexpr int MAX_VARYING = 10;

    struct Env {
        const float* object = nullptr;   // cbuffer Object (b0): 40 floats
        const float* frame = nullptr;    // cbuffer Frame (b1): 148 floats
        const SoftTexture* texture = nullptr;
        const SoftDepthMap* shadow = nullptr;
        float lod = 0.0f;
        bool wrap = true;
    };

    struct VsOut {
        float pos[4] = {};
        float var[MAX_VARYING] = {};
    };

    using VsFn = void (*)(const Env&, const uint8_t* vertex, uint32_t vertexId, VsOut&);
    // Devuelve false si el píxel se descarta (clip).
    using PsFn = bool (*)(const Env&, const float* var, float fragX, float fragY, float* rgba);
}
