#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>
#include "imgui.h"
#include "../gameState.hpp"
#include "../window/graphicsDevice.hpp"
#include "../window/guiInput.hpp"
#include "../../utils/core/resourceUtil.hpp"
#include "../../utils/core/loggerUtil.hpp"

// Vídeo de introducción, antes de la pantalla de título. Está en assets/video/intro.pev: una cabecera ('PEVD', nº de fotogramas, fotogramas por
// segundo, 0), una tabla (posición y tamaño de cada JPEG) y los JPEG uno detrás de otro. El sonido (assets/audio/intro.wav) lo lanza quien llama.
namespace IntroComponent {
    namespace detail {
        inline Texture frame;
        inline int shown = -1;
        inline double startedAt = -1.0;
        inline bool failed = false;
        inline uint32_t u32(const unsigned char* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<uint32_t>(p[3]) << 24); }
    }

    inline constexpr float SKIP_AFTER = 0.8f; // segundos antes de poder saltarla

    // Segundos que lleva sonando (negativo = aún no ha empezado).
    inline double elapsed() { return detail::startedAt < 0.0 ? -1.0 : ImGui::GetTime() - detail::startedAt; }

    inline void release() { detail::frame.srv.Reset(); detail::shown = -1; detail::startedAt = -1.0; }

    // Dibuja el fotograma que toca. 'started' se pone a true en el primer fotograma bueno (momento de lanzar el audio).
    // Devuelve true cuando termina o se salta (state ya vale TITLE_SCREEN).
    inline bool render(GameState& state, bool& started) {
        using namespace detail;
        started = false;
        const ResourceUtil::Blob blob = failed ? ResourceUtil::Blob{} : ResourceUtil::loadAsset("video/intro.pev");
        if (!blob || blob.size < 16 || std::memcmp(blob.data, "PEVD", 4) != 0) {
            failed = true;
            state = GameState::TITLE_SCREEN; // sin vídeo se pasa directamente al título
            return true;
        }
        const uint32_t count = u32(blob.data + 4), fps = (std::max)(1u, u32(blob.data + 8));
        if (startedAt < 0.0) { startedAt = ImGui::GetTime(); started = true; }
        const double t = ImGui::GetTime() - startedAt;
        const bool skip = t > SKIP_AFTER && (ImGui::IsKeyPressed(ImGuiKey_Enter) || ImGui::IsKeyPressed(ImGuiKey_Space) || ImGui::IsKeyPressed(ImGuiKey_Escape) ||
                                              ImGui::IsMouseClicked(0) || GuiInput::anyButtonPressed());
        const int index = static_cast<int>(t * fps);
        if (skip || index >= static_cast<int>(count)) {
            release();
            state = GameState::TITLE_SCREEN;
            return true;
        }
        if (index != shown) {
            const unsigned char* entry = blob.data + 16 + static_cast<size_t>(index) * 8;
            const size_t offset = u32(entry), size = u32(entry + 4);
            if (offset + size <= blob.size) {
                std::vector<unsigned char> jpeg(blob.data + offset, blob.data + offset + size);
                if (GraphicsDevice::loadTexture(jpeg, "intro", frame)) shown = index;
            }
        }
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        ImDrawList* dl = ImGui::GetForegroundDrawList();
        dl->AddRectFilled(ImVec2(0, 0), screen, IM_COL32(0, 0, 0, 255));
        if (frame.srv && frame.width > 0 && frame.height > 0) {
            const float scale = (std::min)(screen.x / static_cast<float>(frame.width), screen.y / static_cast<float>(frame.height));
            const float w = frame.width * scale, h = frame.height * scale;
            const ImVec2 a((screen.x - w) * 0.5f, (screen.y - h) * 0.5f);
            dl->AddImage((ImTextureID)(intptr_t)frame.srv.Get(), a, ImVec2(a.x + w, a.y + h));
        }
        return false;
    }
}
