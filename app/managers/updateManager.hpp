#pragma once
#include <algorithm>
#include <mutex>
#include <string>
#include "../utils/core/loggerUtil.hpp"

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

    // En PS4 el juego NO busca ni descarga actualizaciones: eso lo hace la propia consola con GoldHEN (apuntando al repositorio de GitHub).
    static void startIfAvailable() {}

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

    static std::mutex& mutex() {
        static std::mutex instance;
        return instance;
    }

    static Snapshot& state() {
        static Snapshot instance;
        return instance;
    }
};
