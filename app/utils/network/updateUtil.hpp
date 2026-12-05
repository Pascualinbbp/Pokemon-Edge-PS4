#pragma once
#include <string>
#include "httpUtil.hpp"
#include "../core/fileUtil.hpp"
#include "../core/loggerUtil.hpp"
#include "../core/pathsUtil.hpp"
#include "../data/jsonUtil.hpp"

// Actualización en PS4: una app instalada no puede reemplazarse a sí misma, así que se descarga el .pkg de la última release a /data/pkg
// y el jugador lo instala desde GoldHEN (Ajustes de depuración > Instalador de paquetes). Luego se reinicia el juego.
class UpdateUtil {
    public:
    // Devuelve "" si no se pudo obtener la versión remota.
    static std::string fetchRemoteVersionString() {
        const std::string response = HttpUtil::get(PathsUtil::REMOTE_VERSION_JSON_URL);
        if (response.empty()) return "";
        return readVersion(JsonUtil::parseString(response), "");
    }

    static std::string getLocalVersionString() {
        if (!FileUtil::exists(PathsUtil::VERSION_JSON_PATH)) return "0.0.0";
        return readVersion(JsonUtil::loadFromFile(PathsUtil::VERSION_JSON_PATH), "0.0.0");
    }

    // Descarga el .pkg de la última versión a la carpeta del instalador de paquetes. progress(descargado, total).
    static bool downloadPackage(const HttpUtil::Progress& progress) {
        FileUtil::remove(PathsUtil::TEMP_PKG_PATH);
        return HttpUtil::download(PathsUtil::LATEST_PKG_URL, PathsUtil::TEMP_PKG_PATH, progress);
    }

    private:
    static std::string readVersion(const json& j, const std::string& fallback) {
        return JsonUtil::find<std::string>(j, { "version" }).value_or(fallback);
    }
};
