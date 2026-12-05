#pragma once
#include <cstddef>
#include <fstream>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>
#include "loggerUtil.hpp"
#include "pathsUtil.hpp"

// Ficheros de datos del juego. En PS4 viven dentro del .pkg (/app0/assets y /app0/data); se leen una vez y se guardan en memoria.
namespace ResourceUtil {
    struct Blob {
        const unsigned char* data = nullptr;
        size_t size = 0;
        explicit operator bool() const { return data != nullptr && size > 0; }
    };

    namespace detail {
        inline Blob loadFile(const fs::path& path) {
            static std::mutex mutex;
            static std::unordered_map<std::string, std::vector<unsigned char>> cache; // los vectores no se mueven: los Blob siguen válidos
            std::lock_guard<std::mutex> lock(mutex);
            const std::string key = path.string();
            auto it = cache.find(key);
            if (it == cache.end()) {
                std::ifstream file(path, std::ios::binary | std::ios::ate);
                if (!file) return {};
                const std::streamsize size = file.tellg();
                file.seekg(0);
                std::vector<unsigned char> bytes(static_cast<size_t>(size));
                if (size > 0) file.read(reinterpret_cast<char*>(bytes.data()), size);
                it = cache.emplace(key, std::move(bytes)).first;
            }
            return { it->second.data(), it->second.size() };
        }
    }

    // Base de datos del juego (SQLite, se genera en CI y se empaqueta).
    inline Blob loadDatabase() {
        const Blob blob = detail::loadFile(PathsUtil::DATABASE_PATH);
        if (!blob) Logger::logError("ASSETS", "No se encuentra la base de datos: " + PathsUtil::DATABASE_PATH.string());
        return blob;
    }

    // Fichero de assets/ pedido por su ruta dentro de assets/ ("types/1.png", "logos/logo.png"...).
    inline Blob loadAsset(const std::string& path) {
        const Blob blob = detail::loadFile(PathsUtil::ASSET_DIR / path);
        if (!blob) Logger::logError("ASSETS", "Asset no encontrado: " + path);
        return blob;
    }
}
