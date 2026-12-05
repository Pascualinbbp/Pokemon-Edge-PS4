#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "../platform/platform.hpp"

namespace fs = std::filesystem;

// Único sitio donde se declaran las rutas, URLs y ejecutables externos de la aplicación.
// Si hay que cambiar una ruta, se cambia aquí y en ningún otro archivo.
class PathsUtil {
    public:
    // --- Carpetas ---
    // Solo lectura (dentro del .pkg en PS4: /app0): eboot, assets/ y la base de datos.
    inline static const fs::path BASE_DIR = Platform::readOnlyRoot();
    inline static const fs::path EXE_PATH = BASE_DIR / "eboot.bin";
    inline static const fs::path ASSET_DIR = BASE_DIR / "assets";
    inline static const fs::path DATABASE_PATH = BASE_DIR / "data" / "pokemonEdge.db";
    // Escritura (en PS4: /data/pokemon_edge): registro, partidas y descargas.
    inline static const fs::path APP_DIR = Platform::writableRoot();
    inline static const fs::path DATA_DIR = APP_DIR / "data";
    inline static const fs::path LOG_DIR = APP_DIR / "logs";
    inline static const fs::path SAVE_DIR = APP_DIR / "saves";
    inline static const fs::path DOWNLOAD_FOLDER = Platform::packageInstallDir();

    // --- Archivos ---
    inline static const fs::path VERSION_JSON_PATH = BASE_DIR / "data" / "version.json";
    inline static const fs::path LOG_FILE_PATH = LOG_DIR / "app.log";
    inline static const fs::path CRASH_DUMP_PATH = LOG_DIR / "crash.txt"; // volcado del último cierre inesperado (CrashUtil)
    inline static const fs::path TEMP_PKG_PATH = DOWNLOAD_FOLDER / "PokemonEdge.pkg";

    // Carpetas con datos del usuario que la actualización no debe borrar.
    inline static const std::vector<fs::path> USER_DATA_DIRS = { LOG_DIR, SAVE_DIR };

    // --- URLs y programas externos ---
    static constexpr const char* REMOTE_VERSION_JSON_URL = "https://github.com/Pascualinbbp/Pokemon-Edge-PS4/releases/latest/download/version.json";
    static constexpr const char* LATEST_PKG_URL = "https://github.com/Pascualinbbp/Pokemon-Edge-PS4/releases/latest/download/PokemonEdge.pkg";

    // --- Assets (ficheros dentro del .pkg) (rutas dentro de assets/) ---
    static constexpr const char* MODELS_ASSET_DIR = "models";
    // Modelo 3D por nombre: assets/models/<nombre>/<nombre>.glb o, si el nombre lleva carpeta ("pokeball/starterball"), assets/models/<nombre>.glb
    // Animación de un modelo con huesos: assets/models/<modelo>_<animación>.json
    static std::string modelClipPath(const std::string& name, const std::string& clip) {
        return std::string(MODELS_ASSET_DIR) + "/" + name + "_" + clip + ".json";
    }

    static std::string modelAssetPath(const std::string& name) {
        if (name.find('/') != std::string::npos) return std::string(MODELS_ASSET_DIR) + "/" + name + ".glb";
        return std::string(MODELS_ASSET_DIR) + "/" + name + "/" + name + ".glb";
    }

    // Archivo de una ranura de partida (slot empieza en 0): slot1.json, slot2.json...
    static fs::path saveSlotPath(int slot) {
        return SAVE_DIR / ("slot" + std::to_string(slot + 1) + ".json");
    }
};
