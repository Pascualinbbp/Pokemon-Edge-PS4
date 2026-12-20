#pragma once
// Vídeo, mando y bucle de eventos de la plataforma. PS4 (OpenOrbis): sceVideoOut + scePad. Host (desarrollo y CI): SDL2 si se define
// POKEMON_EDGE_SDL; si no, una salida "vacía" que puede volcar el fotograma a un PPM (pruebas sin pantalla).
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "platform.hpp"
#include "../input/gamepadState.hpp"

#if defined(__ORBIS__)
#include <orbis/libkernel.h>
#include <orbis/VideoOut.h>
#include <orbis/Pad.h>
#include <orbis/UserService.h>
#include <sys/stat.h>
#elif defined(POKEMON_EDGE_SDL)
#include <SDL.h>
#endif

namespace Platform {
    // Registro de arranque: /data/pokemon_edge/boot.log (la carpeta se crea aquí mismo si no existe).
    // Se escribe línea a línea con volcado inmediato, así queda constancia hasta del último paso antes de un cierre.
    inline void bootLog(const char* text) {
#if defined(__ORBIS__)
        static FILE* file = nullptr; static bool tried = false;
        static const auto start = std::chrono::steady_clock::now();
        if (!tried) { tried = true; mkdir("/data/pokemon_edge", 0777); file = std::fopen("/data/pokemon_edge/boot.log", "a"); if (file) std::fprintf(file, "\n===== arranque =====\n"); }
        if (!file) return;
        const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
        std::fprintf(file, "[%8.3f] %s\n", s, text);
        std::fflush(file);
#else
        (void)text;
#endif
    }
    inline void bootLog(const char* text, long long code) { char line[200]; std::snprintf(line, sizeof(line), "%s (código %lld / 0x%llx)", text, code, static_cast<unsigned long long>(code)); bootLog(line); }

    inline constexpr int RENDER_WIDTH = 960;   // resolución interna (el rasterizador por software); la pantalla se rellena al presentar
    inline constexpr int RENDER_HEIGHT = 540;

#if defined(__ORBIS__)
    namespace detail {
        inline constexpr int OUT_WIDTH = 1920, OUT_HEIGHT = 1080, BUFFERS = 2;
        inline int video = -1, pad = -1, frame = 0, flipArg = 0;
        inline char* buffers[BUFFERS] = {};
        inline size_t directSize = 0;
        inline off_t directOffset = 0;
        inline void* directBase = nullptr;
        inline OrbisKernelEqueue flipQueue = 0;
        inline bool quit = false;
    }

    inline bool init() {
        using namespace detail;
        video = sceVideoOutOpen(ORBIS_VIDEO_USER_MAIN, ORBIS_VIDEO_OUT_BUS_MAIN, 0, nullptr);
        if (video < 0) { bootLog("sceVideoOutOpen falló", video); return false; }
        bootLog("sceVideoOutOpen correcto");
        if (const int r = sceKernelCreateEqueue(&flipQueue, "pokemon edge flip"); r < 0) { bootLog("sceKernelCreateEqueue falló", r); return false; }
        sceVideoOutAddFlipEvent(flipQueue, video, nullptr);

        const size_t frameBytes = static_cast<size_t>(OUT_WIDTH) * OUT_HEIGHT * 4;
        constexpr size_t ALIGN = 0x200000;
        directSize = (frameBytes * BUFFERS + ALIGN - 1) / ALIGN * ALIGN;
        if (const int r = sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), directSize, ALIGN, 3, &directOffset); r < 0) { bootLog("sceKernelAllocateDirectMemory falló", r); return false; }
        if (const int r = sceKernelMapDirectMemory(&directBase, directSize, 0x33, 0, directOffset, ALIGN); r < 0) { bootLog("sceKernelMapDirectMemory falló", r); return false; }
        bootLog("memoria de vídeo reservada");
        for (int i = 0; i < BUFFERS; ++i) buffers[i] = static_cast<char*>(directBase) + frameBytes * i;
        OrbisVideoOutBufferAttribute attr;
        sceVideoOutSetBufferAttribute(&attr, 0x80000000, 1, 0, OUT_WIDTH, OUT_HEIGHT, OUT_WIDTH);
        if (const int r = sceVideoOutRegisterBuffers(video, 0, reinterpret_cast<void* const*>(buffers), BUFFERS, &attr); r != 0) { bootLog("sceVideoOutRegisterBuffers falló", r); return false; }
        bootLog("búferes de vídeo registrados");
        sceVideoOutSetFlipRate(video, 0);

        OrbisUserServiceInitializeParams params;
        params.priority = ORBIS_KERNEL_PRIO_FIFO_LOWEST;
        sceUserServiceInitialize(&params);
        int userId = 0;
        sceUserServiceGetInitialUser(&userId);
        scePadInit();
        pad = scePadOpen(userId, 0, 0, nullptr);
        bootLog("usuario", userId); bootLog("scePadOpen", pad);
        return true;
    }

    inline void shutdown() {}
    inline void pumpEvents() {}
    inline bool quitRequested() { return detail::quit; }

    // 'argb' = 0xAARRGGBB de RENDER_WIDTH x RENDER_HEIGHT; se duplica al doble (1920x1080) con el formato de la consola (A8B8G8R8).
    inline void present(const uint32_t* argb, int width, int height) {
        using namespace detail;
        uint32_t* out = reinterpret_cast<uint32_t*>(buffers[frame]);
        const int sx = OUT_WIDTH / width, sy = OUT_HEIGHT / height;
        for (int y = 0; y < height; ++y) {
            uint32_t* row = out + static_cast<size_t>(y) * sy * OUT_WIDTH;
            for (int x = 0; x < width; ++x) {
                const uint32_t c = argb[static_cast<size_t>(y) * width + x];
                const uint32_t v = (c & 0xFF00FF00u) | ((c >> 16) & 0xFFu) | ((c & 0xFFu) << 16);
                for (int k = 0; k < sx; ++k) row[x * sx + k] = v;
            }
            for (int k = 1; k < sy; ++k) std::memcpy(row + static_cast<size_t>(k) * OUT_WIDTH, row, static_cast<size_t>(OUT_WIDTH) * 4);
        }
        sceVideoOutSubmitFlip(video, frame, ORBIS_VIDEO_OUT_FLIP_VSYNC, ++flipArg);
        for (;;) { // espera a que el fotograma se haya mostrado antes de reutilizar el búfer
            OrbisVideoOutFlipStatus status;
            sceVideoOutGetFlipStatus(video, &status);
            if (status.flipArg == flipArg) break;
            OrbisKernelEvent ev; int count = 0;
            if (sceKernelWaitEqueue(flipQueue, &ev, 1, &count, nullptr) != 0) break;
        }
        frame = (frame + 1) % BUFFERS;
    }

    // Pantalla de arranque: una barra de progreso (sin texto, no hace falta ninguna fuente) para ver desde fuera hasta dónde llega la carga.
    inline void bootScreen(int step, int total) {
        using namespace detail;
        if (video < 0 || !buffers[0]) return;
        static std::vector<uint32_t> img;
        constexpr int W = RENDER_WIDTH, H = RENDER_HEIGHT;
        img.assign(static_cast<size_t>(W) * H, 0xFF101820u);
        const int x0 = 180, x1 = W - 180, y0 = H / 2 - 18, y1 = H / 2 + 18;
        for (int y = y0 - 3; y < y1 + 3; ++y) for (int x = x0 - 3; x < x1 + 3; ++x) img[static_cast<size_t>(y) * W + x] = 0xFF2A3A4Cu;
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x1; ++x) img[static_cast<size_t>(y) * W + x] = 0xFF101820u;
        const int fill = (x1 - x0) * (std::min)(step, total) / (std::max)(1, total);
        for (int y = y0; y < y1; ++y) for (int x = x0; x < x0 + fill; ++x) img[static_cast<size_t>(y) * W + x] = 0xFF4CC38Au;
        present(img.data(), W, H);
    }

    // Estado del mando principal. false si no está conectado.
    inline bool readPad(GamepadState& out) {
        using namespace detail;
        if (pad < 0) return false;
        OrbisPadData data;
        if (scePadReadState(pad, &data) != 0 || !data.connected) return false;
        struct Map { uint32_t from; uint16_t to; };
        static constexpr Map MAP[] = {
            { ORBIS_PAD_BUTTON_CROSS, Gamepad::SOUTH }, { ORBIS_PAD_BUTTON_CIRCLE, Gamepad::EAST }, { ORBIS_PAD_BUTTON_SQUARE, Gamepad::WEST },
            { ORBIS_PAD_BUTTON_TRIANGLE, Gamepad::NORTH }, { ORBIS_PAD_BUTTON_L1, Gamepad::L1 }, { ORBIS_PAD_BUTTON_R1, Gamepad::R1 },
            { ORBIS_PAD_BUTTON_L3, Gamepad::L3 }, { ORBIS_PAD_BUTTON_R3, Gamepad::R3 }, { ORBIS_PAD_BUTTON_OPTIONS, Gamepad::START },
            { ORBIS_PAD_BUTTON_TOUCH_PAD, Gamepad::BACK }, { ORBIS_PAD_BUTTON_UP, Gamepad::DPAD_UP }, { ORBIS_PAD_BUTTON_DOWN, Gamepad::DPAD_DOWN },
            { ORBIS_PAD_BUTTON_LEFT, Gamepad::DPAD_LEFT }, { ORBIS_PAD_BUTTON_RIGHT, Gamepad::DPAD_RIGHT } };
        out = {};
        for (const Map& m : MAP) if (data.buttons & m.from) out.buttons |= m.to;
        auto axis = [](uint8_t v) { return (static_cast<float>(v) - 127.5f) / 127.5f; };
        out.lx = axis(data.leftStick.x); out.ly = -axis(data.leftStick.y);
        out.rx = axis(data.rightStick.x); out.ry = -axis(data.rightStick.y);
        out.lt = data.analogButtons.l2 / 255.0f; out.rt = data.analogButtons.r2 / 255.0f;
        return true;
    }

#elif defined(POKEMON_EDGE_SDL)
    inline void bootScreen(int, int) {}
    namespace detail {
        inline SDL_Window* window = nullptr; inline SDL_Renderer* renderer = nullptr; inline SDL_Texture* texture = nullptr;
        inline SDL_GameController* controller = nullptr; inline bool quit = false;
    }
    inline bool init() {
        using namespace detail;
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) return false;
        window = SDL_CreateWindow("Pokemon Edge (PS4 host)", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, RENDER_WIDTH, RENDER_HEIGHT, SDL_WINDOW_RESIZABLE);
        if (!window) return false;
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_PRESENTVSYNC);
        if (!renderer) return false;
        SDL_RenderSetLogicalSize(renderer, RENDER_WIDTH, RENDER_HEIGHT);
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, RENDER_WIDTH, RENDER_HEIGHT);
        for (int i = 0; i < SDL_NumJoysticks(); ++i) if (SDL_IsGameController(i)) { controller = SDL_GameControllerOpen(i); break; }
        return texture != nullptr;
    }
    inline void shutdown() { SDL_Quit(); }
    inline void pumpEvents() { SDL_Event e; while (SDL_PollEvent(&e)) if (e.type == SDL_QUIT) detail::quit = true; }
    inline bool quitRequested() { return detail::quit; }
    inline void present(const uint32_t* argb, int width, int) {
        SDL_UpdateTexture(detail::texture, nullptr, argb, width * 4);
        SDL_RenderClear(detail::renderer); SDL_RenderCopy(detail::renderer, detail::texture, nullptr, nullptr); SDL_RenderPresent(detail::renderer);
    }
    // Sin mando: el teclado hace de mando (flechas = stick izquierdo, IJKL = stick derecho, Z/X/C/V = ✕/○/□/△, Enter = Options).
    inline bool readPad(GamepadState& out) {
        out = {};
        if (detail::controller) {
            auto b = [](SDL_GameControllerButton btn) { return SDL_GameControllerGetButton(detail::controller, btn) != 0; };
            auto axis = [](SDL_GameControllerAxis a) { return SDL_GameControllerGetAxis(detail::controller, a) / 32767.0f; };
            const struct { SDL_GameControllerButton from; uint16_t to; } M[] = {
                { SDL_CONTROLLER_BUTTON_A, Gamepad::SOUTH }, { SDL_CONTROLLER_BUTTON_B, Gamepad::EAST }, { SDL_CONTROLLER_BUTTON_X, Gamepad::WEST }, { SDL_CONTROLLER_BUTTON_Y, Gamepad::NORTH },
                { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, Gamepad::L1 }, { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, Gamepad::R1 }, { SDL_CONTROLLER_BUTTON_LEFTSTICK, Gamepad::L3 },
                { SDL_CONTROLLER_BUTTON_RIGHTSTICK, Gamepad::R3 }, { SDL_CONTROLLER_BUTTON_START, Gamepad::START }, { SDL_CONTROLLER_BUTTON_BACK, Gamepad::BACK },
                { SDL_CONTROLLER_BUTTON_DPAD_UP, Gamepad::DPAD_UP }, { SDL_CONTROLLER_BUTTON_DPAD_DOWN, Gamepad::DPAD_DOWN }, { SDL_CONTROLLER_BUTTON_DPAD_LEFT, Gamepad::DPAD_LEFT }, { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, Gamepad::DPAD_RIGHT } };
            for (const auto& m : M) if (b(m.from)) out.buttons |= m.to;
            out.lx = axis(SDL_CONTROLLER_AXIS_LEFTX); out.ly = -axis(SDL_CONTROLLER_AXIS_LEFTY);
            out.rx = axis(SDL_CONTROLLER_AXIS_RIGHTX); out.ry = -axis(SDL_CONTROLLER_AXIS_RIGHTY);
            out.lt = axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT); out.rt = axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
            return true;
        }
        const Uint8* k = SDL_GetKeyboardState(nullptr);
        out.lx = float(k[SDL_SCANCODE_RIGHT]) - float(k[SDL_SCANCODE_LEFT]); out.ly = float(k[SDL_SCANCODE_UP]) - float(k[SDL_SCANCODE_DOWN]);
        out.rx = float(k[SDL_SCANCODE_L]) - float(k[SDL_SCANCODE_J]); out.ry = float(k[SDL_SCANCODE_I]) - float(k[SDL_SCANCODE_K]);
        if (k[SDL_SCANCODE_Z]) out.buttons |= Gamepad::SOUTH; if (k[SDL_SCANCODE_X]) out.buttons |= Gamepad::EAST;
        if (k[SDL_SCANCODE_C]) out.buttons |= Gamepad::WEST; if (k[SDL_SCANCODE_V]) out.buttons |= Gamepad::NORTH;
        if (k[SDL_SCANCODE_RETURN]) out.buttons |= Gamepad::START; if (k[SDL_SCANCODE_Q]) out.buttons |= Gamepad::L1; if (k[SDL_SCANCODE_E]) out.buttons |= Gamepad::R1;
        if (k[SDL_SCANCODE_W]) out.buttons |= Gamepad::DPAD_UP; if (k[SDL_SCANCODE_S]) out.buttons |= Gamepad::DPAD_DOWN;
        if (k[SDL_SCANCODE_A]) out.buttons |= Gamepad::DPAD_LEFT; if (k[SDL_SCANCODE_D]) out.buttons |= Gamepad::DPAD_RIGHT;
        if (k[SDL_SCANCODE_SPACE]) out.rt = 1.0f; if (k[SDL_SCANCODE_LSHIFT]) out.lt = 1.0f;
        return true;
    }
#else
    inline void bootScreen(int, int) {}
    // Salida vacía (sin ventana): para pruebas automáticas. POKEMON_EDGE_DUMP=<carpeta> guarda cada fotograma que se presenta como PPM.
    // POKEMON_EDGE_PAD=<fichero>: mando "virtual" con un guion. Cada línea: <desde_fotograma> <botones> <lx> <ly> <rx> <ry> <lt> <rt>
    // (botones = máscara de Gamepad::Button); el "fotograma" cuenta lecturas del mando (una por vuelta del bucle, también cuando no se dibuja).
    namespace detail {
        struct PadLine { int from; unsigned buttons; float v[6]; };
        inline int frames = 0; inline int maxFrames = -1; inline int reads = 0;
        inline std::vector<PadLine> script;
    }
    inline bool init() {
        if (const char* n = std::getenv("POKEMON_EDGE_FRAMES")) detail::maxFrames = std::atoi(n);
        if (const char* path = std::getenv("POKEMON_EDGE_PAD")) {
            if (FILE* f = std::fopen(path, "r")) {
                detail::PadLine l{};
                while (std::fscanf(f, "%d %u %f %f %f %f %f %f", &l.from, &l.buttons, &l.v[0], &l.v[1], &l.v[2], &l.v[3], &l.v[4], &l.v[5]) == 8) detail::script.push_back(l);
                std::fclose(f);
            }
        }
        return true;
    }
    inline void shutdown() {}
    inline void pumpEvents() {}
    inline bool quitRequested() { return detail::maxFrames >= 0 && detail::frames >= detail::maxFrames; }
    inline void present(const uint32_t* argb, int width, int height) {
        if (const char* dir = std::getenv("POKEMON_EDGE_DUMP")) {
            char path[512];
            std::snprintf(path, sizeof(path), "%s/frame%04d.ppm", dir, detail::frames);
            if (FILE* f = std::fopen(path, "wb")) {
                std::fprintf(f, "P6\n%d %d\n255\n", width, height);
                for (int i = 0; i < width * height; ++i) { const unsigned char px[3] = { static_cast<unsigned char>(argb[i] >> 16), static_cast<unsigned char>(argb[i] >> 8), static_cast<unsigned char>(argb[i]) }; std::fwrite(px, 1, 3, f); }
                std::fclose(f);
            }
        }
        ++detail::frames;
    }
    inline bool readPad(GamepadState& out) {
        out = {};
        if (detail::script.empty()) return false;
        ++detail::reads;
        const detail::PadLine* use = nullptr;
        for (const detail::PadLine& l : detail::script) if (l.from <= detail::reads) use = &l;
        if (!use) return true;
        out.buttons = static_cast<uint16_t>(use->buttons);
        out.lx = use->v[0]; out.ly = use->v[1]; out.rx = use->v[2]; out.ry = use->v[3]; out.lt = use->v[4]; out.rt = use->v[5];
        return true;
    }
#endif
}
