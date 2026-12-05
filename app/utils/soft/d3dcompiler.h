#pragma once
// "Compilador" de shaders de la capa de compatibilidad: los shaders ya están portados a C++ (softShaders.hpp); aquí solo se comprueba que
// existe el punto de entrada pedido y se devuelve un blob con su nombre, que luego usan CreateVertexShader / CreatePixelShader.
#include <cstring>
#include "d3d11.h"

inline HRESULT D3DCompile(const void*, size_t, const char*, const void*, const void*, const char* entry, const char* target, UINT, UINT, ID3DBlob** code, ID3DBlob** errors) {
    if (errors) *errors = nullptr;
    const bool vs = target && target[0] == 'v';
    const bool ok = vs ? SoftShaders::findVs(entry) != nullptr : SoftShaders::findPs(entry) != nullptr;
    if (!ok) {
        if (errors) { auto* e = new ID3DBlob(); e->entry = std::string("Punto de entrada sin portar a C++: ") + entry; *errors = e; }
        return E_FAIL;
    }
    auto* b = new ID3DBlob(); b->entry = entry; b->vertex = vs; *code = b; return S_OK;
}
