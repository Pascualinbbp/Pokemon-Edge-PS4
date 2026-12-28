#pragma once
#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>
#include "imgui.h"
#ifdef __ORBIS__
#include <orbis/CommonDialog.h>
#include <orbis/Sysmodule.h>
#include <orbis/UserService.h>
#endif
#include "../gameState.hpp"
#include "../style/guiCards.hpp"
#include "../style/guiStyle.hpp"
#include "../window/guiInput.hpp"

// Personalización del personaje, antes de generar el mundo de una partida nueva: nombre y chico/chica.
#ifdef __ORBIS__
// Definiciones propias de la ABI del diálogo IME (las cabeceras del SDK varían entre versiones).
namespace ImeAbi {
    struct DialogSetting {
        uint32_t userId; int32_t type; uint64_t supportedLanguages; int32_t enterLabel; int32_t inputMethod;
        void* filter; uint32_t option; uint32_t maxTextLength; wchar_t* inputTextBuffer; float posx; float posy;
        int32_t horizontalAlignment; int32_t verticalAlignment; const wchar_t* placeholder; const wchar_t* title; int8_t reserved[16];
    };
    struct DialogResult { int32_t endstatus; int8_t reserved[12]; };
}
extern "C" {
    int32_t sceImeDialogInit(const ImeAbi::DialogSetting* param, void* paramExtended);
    int32_t sceImeDialogGetStatus();
    int32_t sceImeDialogGetResult(ImeAbi::DialogResult* result);
    int32_t sceImeDialogTerm();
}
#endif
// PC: teclado físico (InputText). PS4: teclado integrado del sistema (diálogo IME).
namespace CharacterComponent {
    inline constexpr int MAX_NAME = 24;

    namespace detail {
        inline char name[MAX_NAME * 2 + 1] = "";
        inline bool female = false;
        inline bool fresh = true;
#ifdef __ORBIS__
        inline bool imeOpen = false;
        inline wchar_t imeBuffer[MAX_NAME + 1];
        inline wchar_t imeText[MAX_NAME + 1];
        inline void openIme() {
            static bool loaded = false;
            if (!loaded) { sceSysmoduleLoadModule(0x0096); sceCommonDialogInitialize(); loaded = true; }
            OrbisUserServiceUserId user = 0;
            sceUserServiceGetInitialUser(&user);
            std::memset(imeBuffer, 0, sizeof(imeBuffer));
            for (int i = 0; name[i] && i < MAX_NAME; ++i) imeBuffer[i] = static_cast<unsigned char>(name[i]) < 0x80 ? static_cast<wchar_t>(name[i]) : L'?';
            std::memset(imeText, 0, sizeof(imeText));
            for (int i = 0; imeBuffer[i]; ++i) imeText[i] = imeBuffer[i];
            static wchar_t title[] = L"Nombre del personaje";
            ImeAbi::DialogSetting setting;
            std::memset(&setting, 0, sizeof(setting));
            setting.userId = static_cast<uint32_t>(user);
            setting.type = 1;
            setting.supportedLanguages = 0;
            setting.enterLabel = 0;
            setting.inputMethod = 0;
            setting.filter = nullptr;
            setting.option = 0;
            setting.maxTextLength = MAX_NAME;
            setting.inputTextBuffer = imeBuffer;
            setting.posx = 480.0f; setting.posy = 270.0f;
            setting.horizontalAlignment = 1;
            setting.verticalAlignment = 1;
            setting.placeholder = nullptr;
            setting.title = title;
            if (sceImeDialogInit(&setting, nullptr) == 0) imeOpen = true;
        }
        // Recoge el resultado del teclado del sistema cuando se cierra.
        inline void pollIme() {
            if (!imeOpen || sceImeDialogGetStatus() != 2) return;
            ImeAbi::DialogResult result;
            std::memset(&result, 0, sizeof(result));
            sceImeDialogGetResult(&result);
            if (result.endstatus == 0) {
                int n = 0;
                for (int i = 0; imeBuffer[i] && n < MAX_NAME * 2; ++i) {
                    const wchar_t c = imeBuffer[i];
                    if (c < 32) continue;
                    char enc[4]; int len = 0;
                    if (c < 0x80) { enc[len++] = static_cast<char>(c); }
                    else if (c < 0x800) { enc[len++] = static_cast<char>(0xC0 | (c >> 6)); enc[len++] = static_cast<char>(0x80 | (c & 0x3F)); }
                    else { enc[len++] = static_cast<char>(0xE0 | (c >> 12)); enc[len++] = static_cast<char>(0x80 | ((c >> 6) & 0x3F)); enc[len++] = static_cast<char>(0x80 | (c & 0x3F)); }
                    if (n + len > MAX_NAME * 2) break;
                    for (int k = 0; k < len; ++k) name[n++] = enc[k];
                }
                name[n] = '\0';
            }
            sceImeDialogTerm();
            imeOpen = false;
        }
#endif
    }

    enum class Result { NONE, CONFIRM };

    // Devuelve CONFIRM al pulsar COMENZAR con un nombre válido (outName y outFemale ya rellenos).
    inline Result render(GameState& state, std::string& outName, bool& outFemale) {
        using namespace detail;
        if (fresh) { fresh = false; name[0] = '\0'; female = false; }
        const ImVec2 screen = ImGui::GetIO().DisplaySize;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        constexpr float MARGIN = 48.0f;
        #ifdef __ORBIS__
        const bool ime = imeOpen;
#else
        const bool ime = false;
#endif
        if (GuiCards::backButton(ImVec2(MARGIN, MARGIN - 8.0f)) || (!ime && GuiInput::backPressed())) { fresh = true; state = GameState::MAIN_MENU; return Result::NONE; }
        GuiCards::text(dl, ImVec2(MARGIN + 140.0f, MARGIN - 6.0f), IM_COL32(255, 255, 255, 255), "TU PERSONAJE", 1.6f);

        const float width = (std::min)(700.0f, screen.x - MARGIN * 2.0f);
        const ImVec2 a((screen.x - width) * 0.5f, MARGIN + 56.0f), b(a.x + width, screen.y - MARGIN * 0.6f);
        GuiCards::panel(dl, a, b);
        // Todo se encoge si la pantalla es baja, para que el teclado entre siempre en el panel.
        const float f = (std::min)(1.0f, (b.y - a.y) / 470.0f);
        float y = a.y + 14.0f * f;

        GuiCards::text(dl, ImVec2(a.x + 24.0f, y), IM_COL32(255, 215, 90, 255), "Nombre", 1.1f);
        y += 28.0f * f;
        ImGui::SetCursorScreenPos(ImVec2(a.x + 24.0f, y));
#ifdef __ORBIS__
        pollIme();
        if (GuiCards::button("##charName", name[0] ? name : "PULSA PARA ESCRIBIR TU NOMBRE", ImVec2(width - 48.0f, 34.0f * f), !imeOpen, IM_COL32(60, 64, 90, 255))) openIme();
#else
        ImGui::SetNextItemWidth(width - 48.0f);
        ImGui::InputTextWithHint("##charName", "Escribe tu nombre", name, sizeof(name), 0);
#endif
        y += 44.0f * f;

        {
            // Dos botones circulares con su símbolo: ♂ (azul) y ♀ (rosa).
            const float d = 84.0f * f, gap = 48.0f;
            const float x0 = a.x + (width - d * 2.0f - gap) * 0.5f;
            for (int i = 0; i < 2; ++i) {
                const bool girl = i == 1, selected = female == girl;
                const ImVec2 tl(x0 + i * (d + gap), y);
                ImGui::SetCursorScreenPos(tl);
                if (ImGui::InvisibleButton(girl ? "##charGirl" : "##charBoy", ImVec2(d, d))) female = girl;
                const bool hover = ImGui::IsItemHovered();
                const ImVec2 c(tl.x + d * 0.5f, tl.y + d * 0.5f);
                const ImU32 tone = girl ? IM_COL32(230, 100, 160, 255) : IM_COL32(70, 130, 235, 255);
                dl->AddCircleFilled(c, d * 0.5f, selected ? tone : IM_COL32(60, 62, 82, 255), 48);
                if (selected || hover) dl->AddCircle(c, d * 0.5f + 3.0f, IM_COL32(255, 255, 255, selected ? 255 : 140), 48, 3.0f);
                const ImU32 ink = selected ? IM_COL32(255, 255, 255, 255) : IM_COL32(190, 190, 205, 255);
                const float r = d * 0.20f, w = (std::max)(3.0f, d * 0.055f);
                if (girl) { // círculo con cruz debajo
                    const ImVec2 cc(c.x, c.y - d * 0.07f);
                    dl->AddCircle(cc, r, ink, 32, w);
                    dl->AddLine(ImVec2(cc.x, cc.y + r), ImVec2(cc.x, cc.y + r + d * 0.24f), ink, w);
                    dl->AddLine(ImVec2(cc.x - d * 0.10f, cc.y + r + d * 0.12f), ImVec2(cc.x + d * 0.10f, cc.y + r + d * 0.12f), ink, w);
                } else {    // círculo con flecha arriba a la derecha
                    const ImVec2 cc(c.x - d * 0.06f, c.y + d * 0.06f);
                    dl->AddCircle(cc, r, ink, 32, w);
                    const float k = r * 0.7071f;
                    const ImVec2 from(cc.x + k, cc.y - k), to(c.x + d * 0.24f, c.y - d * 0.24f);
                    dl->AddLine(from, to, ink, w);
                    dl->AddLine(to, ImVec2(to.x - d * 0.15f, to.y), ink, w);
                    dl->AddLine(to, ImVec2(to.x, to.y + d * 0.15f), ink, w);
                }
            }
        }
        y += 96.0f * f;

        // Última fila: espacio, borrar y comenzar.
        std::string trimmed = name;
        while (!trimmed.empty() && trimmed.back() == ' ') trimmed.pop_back();
        size_t lead = 0;
        while (lead < trimmed.size() && trimmed[lead] == ' ') ++lead;
        trimmed = trimmed.substr(lead);
        y += 16.0f * f;
        ImGui::SetCursorScreenPos(ImVec2(a.x + 24.0f, y));
        if (GuiCards::button("##charOk", "COMENZAR", ImVec2(width - 48.0f, 46.0f * f), !trimmed.empty(), IM_COL32(40, 150, 120, 255))) {
            outName = trimmed;
            outFemale = female;
            fresh = true;
            return Result::CONFIRM;
        }
        return Result::NONE;
    }
}
