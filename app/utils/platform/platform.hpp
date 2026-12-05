#pragma once
// Única capa que distingue entre la consola (__ORBIS__, OpenOrbis) y el equipo de desarrollo/CI (host Linux con SDL2).
// Todo lo demás del proyecto es el mismo código que la versión de Windows.
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <string>

namespace Platform {
#if defined(__ORBIS__)
    inline std::filesystem::path readOnlyRoot() { return "/app0"; }
    inline std::filesystem::path writableRoot() { return "/data/pokemon_edge"; }
    inline std::filesystem::path packageInstallDir() { return "/data/pkg"; } // aquí lo recoge Debug Settings > Package Installer (GoldHEN)
#else
    inline std::filesystem::path hostRoot() {
        const char* env = std::getenv("POKEMON_EDGE_ROOT");
        return env ? std::filesystem::path(env) : std::filesystem::current_path();
    }
    inline std::filesystem::path readOnlyRoot() { return hostRoot(); }
    inline std::filesystem::path writableRoot() { return hostRoot() / "app"; }
    inline std::filesystem::path packageInstallDir() { return hostRoot() / "temp_download"; }
#endif
    inline bool isConsole() {
#if defined(__ORBIS__)
        return true;
#else
        return false;
#endif
    }
}
