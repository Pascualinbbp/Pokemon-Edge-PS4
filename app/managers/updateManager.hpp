#pragma once
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include "../utils/network/updateUtil.hpp"
#include "../utils/core/loggerUtil.hpp"
#include "../utils/platform/pkgInstaller.hpp"

// Estado de la actualización de la aplicación, compartido entre el hilo que la ejecuta y la pantalla de actualización.
// Quien actualiza solo llama a report(); la interfaz lo muestra sola.
class UpdateManager {
    public:
    enum class Phase { IDLE, DOWNLOADING, READY, FAILED }; // READY: el sistema de la consola ya está instalando el .pkg descargado

    struct Snapshot {
        Phase phase = Phase::IDLE;
        float progress = 0.0f; // avance de la fase actual 0..1; negativo = indeterminado
        float overall = 0.0f;  // avance total 0..1
        std::string message;   // detalle (versión, MB, archivos, error...)
    };

    // Informa del avance. Phase::IDLE da la actualización por terminada y la pantalla se cierra.
    static void report(Phase phase, float progress = -1.0f, const std::string& message = {}) {
        const std::lock_guard<std::mutex> lock(mutex());
        state() = { phase, progress, overall(phase, progress), message };
    }

    static Snapshot snapshot() {
        const std::lock_guard<std::mutex> lock(mutex());
        return state();
    }

    // En PS4 la consola se encarga de instalar: el juego busca una versión nueva en las releases de GitHub UNA vez, en un hilo aparte y
    // pasado un rato desde que arranca (nada de red mientras carga). Si la hay, descarga el .pkg y se lo da al instalador del sistema,
    // que lo muestra en sus Notificaciones y Descargas y deja a GoldHEN instalarlo. No hay que pulsar nada.
    static void startIfAvailable() {
        Logger::logInfo("UPDATE_MANAGER", "PS4: búsqueda de actualización en segundo plano tras el arranque.");
        std::thread([] {
            std::this_thread::sleep_for(std::chrono::seconds(20));
            check();
        }).detach();
    }

    private:
    static void check() {
        try {
            const std::string localVer = UpdateUtil::getLocalVersionString();
            const std::string remoteVer = UpdateUtil::fetchRemoteVersionString();
            if (remoteVer.empty()) { Logger::logInfo("UPDATE_MANAGER", "Sin respuesta de GitHub: se omite la búsqueda."); return; }
            Logger::logInfo("UPDATE_MANAGER", "Versión local: " + localVer + " | Versión remota: " + remoteVer);
            if (localVer == remoteVer) return;

            const std::string version = "v" + localVer + "  ->  v" + remoteVer;
            report(Phase::DOWNLOADING, 0.0f, version);
            install(version); // ya estamos en un hilo aparte
        } catch (const std::exception& e) {
            Logger::logError("UPDATE_MANAGER", std::string("No se pudo verificar la versión: ") + e.what());
        }
    }

    public:
    // La pantalla de actualización solo aparece cuando hay algo que descargar o instalar.
    static bool active() {
        const Phase phase = snapshot().phase;
        return phase != Phase::IDLE;
    }

    private:
    // Peso de cada fase en la barra total.
    static float overall(Phase phase, float progress) {
        const float p = std::clamp(progress, 0.0f, 1.0f);
        switch (phase) {
            case Phase::DOWNLOADING: return p;
            case Phase::READY:       return 1.0f;
            default:                 return 0.0f;
        }
    }

    static std::string megabytes(uint64_t bytes) {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%.1f MB", static_cast<double>(bytes) / (1024.0 * 1024.0));
        return buffer;
    }

    static void fail(const std::string& message) {
        Logger::logError("UPDATE_MANAGER", message);
        report(Phase::FAILED, -1.0f, message);
    }

    // Descarga el .pkg (en su propio hilo), informando de cada bloque.
    static void install(std::string version) {
        const bool downloaded = UpdateUtil::downloadPackage([&](uint64_t done, uint64_t total) {
            const std::string text = total ? megabytes(done) + " / " + megabytes(total) : megabytes(done);
            report(Phase::DOWNLOADING, total ? static_cast<float>(done) / static_cast<float>(total) : -1.0f, text);
        });
        if (!downloaded) return fail("No se pudo descargar la actualización.");
        Logger::logInfo("UPDATE_MANAGER", "Paquete descargado en " + PathsUtil::TEMP_PKG_PATH.string());
        std::string error;
        if (!PkgInstaller::install(PathsUtil::TEMP_PKG_PATH.string(), error)) return fail(error + " El paquete queda en " + PathsUtil::TEMP_PKG_PATH.string() + ".");
        Logger::logInfo("UPDATE_MANAGER", "Instalación entregada al sistema de la PS4.");
        report(Phase::READY, 1.0f, version);
    }

    static std::mutex& mutex() {
        static std::mutex instance;
        return instance;
    }

    static Snapshot& state() {
        static Snapshot instance;
        return instance;
    }
};
