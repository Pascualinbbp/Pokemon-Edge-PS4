#pragma once
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <string>
#include <thread>
#include "../utils/network/updateUtil.hpp"
#include "../utils/core/loggerUtil.hpp"

// Estado de la actualización de la aplicación, compartido entre el hilo que la ejecuta y la pantalla de actualización.
// Quien actualiza solo llama a report(); la interfaz lo muestra sola.
class UpdateManager {
    public:
    enum class Phase { IDLE, CHECKING, DOWNLOADING, READY, LATEST, FAILED }; // READY: el .pkg ya está en /data/pkg esperando a que se instale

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

    // Comprueba la versión remota (bloquea unos instantes, con tiempo límite de red). Si hay una nueva, lanza la descarga en un
    // hilo aparte y deja el estado en DOWNLOADING: la ventana arranca mostrando solo la pantalla de actualización.
    // En PS4 el juego no se actualiza solo al arrancar (ni usa la red): la comprobación la pide el jugador con "BUSCAR ACTUALIZACIÓN".
    static void startIfAvailable() {
        Logger::logInfo("UPDATE_MANAGER", "PS4: sin comprobación automática al arrancar; se busca desde el menú.");
    }

    // Busca una versión nueva en las releases de GitHub (en un hilo aparte) y, si la hay, descarga el .pkg a /data/pkg.
    static void checkNow() {
        if (snapshot().phase != Phase::IDLE) return;
        report(Phase::CHECKING, -1.0f, "Consultando las releases de GitHub...");
        std::thread(&UpdateManager::check).detach();
    }

    private:
    static void check() {
        try {
            const std::string localVer = UpdateUtil::getLocalVersionString();
            const std::string remoteVer = UpdateUtil::fetchRemoteVersionString();
            if (remoteVer.empty()) return fail("No se pudo consultar GitHub. Comprueba la conexión de la consola.");
            Logger::logInfo("UPDATE_MANAGER", "Versión local: " + localVer + " | Versión remota: " + remoteVer);
            if (localVer == remoteVer) { report(Phase::LATEST, 1.0f, "Versión instalada: v" + localVer); return; }

            const std::string version = "v" + localVer + "  ->  v" + remoteVer;
            report(Phase::DOWNLOADING, 0.0f, version);
            install(version); // ya estamos en un hilo aparte
        } catch (const std::exception& e) {
            fail(std::string("No se pudo verificar la versión: ") + e.what());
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
            case Phase::LATEST:      return 1.0f;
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
