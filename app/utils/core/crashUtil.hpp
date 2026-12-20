#pragma once
#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "crashScope.hpp"
#include <exception>
#include <string>
#include <thread>
#include <chrono>
#include <fcntl.h>
#include <unistd.h>
#if !defined(__ORBIS__)
#include <execinfo.h>
#endif
#include "pathsUtil.hpp"
#include "../platform/platformIo.hpp"

// Registro de los cierres que no pasan por una excepción de C++ (fallo de acceso a memoria, abort, parámetro inválido, bloqueo): escribe
// en el registro (app/logs/app.log, en PS4 /data/pokemon_edge/logs) qué fallo fue, dónde y qué estaba haciendo el juego (última etapa marcada con stage()), y guarda un
// informe (logs/crash.txt). Un vigilante avisa también cuando el juego deja de responder.
class CrashUtil {
    public:
    // Instalar una sola vez, lo primero de main.
    static void install() {
        Platform::bootLog("CrashUtil::install");
        std::set_terminate(&onTerminate);
        for (const int sig : { SIGABRT, SIGSEGV, SIGFPE, SIGILL, SIGBUS }) std::signal(sig, &onSignal);
        std::thread(&watchdog).detach();
    }

    // Marca lo que está haciendo el juego ahora (literal con vida de todo el programa) y un detalle opcional (posición, hábitat...).
    static void stage(const char* name) { s_stage.store(name, std::memory_order_relaxed); }
    static void detail(const char* format, double a = 0.0, double b = 0.0, double c = 0.0) {
        char text[sizeof(s_detail)];
        std::snprintf(text, sizeof(text), format, a, b, c);
        std::memcpy(s_detail, text, sizeof(s_detail)); // línea corta: una carrera con el informe solo mezcla caracteres
    }

    // Aserción fallida (ImGui): informa y cierra.
    static void assertFailed(const char* expression, const char* file, int line) {
        char extra[400];
        std::snprintf(extra, sizeof(extra), ": %s (%s:%d)", expression, file, line);
        report("Aserción fallida", extra);
        backtrace();
        dump();
        std::_Exit(3);
    }

    // Apunta un hecho reciente (cambio de estado, orden, combate...) en un anillo que se vuelca en el informe del cierre: sirve para saber qué pasó justo antes.
    static void note(const char* format, double a = 0.0, double b = 0.0, double c = 0.0) {
        char text[sizeof(s_notes[0])];
        std::snprintf(text, sizeof(text), format, a, b, c);
        const unsigned i = s_noteNext.fetch_add(1, std::memory_order_relaxed) % NOTES;
        std::memcpy(s_notes[i], text, sizeof(text));
    }

    // Cada vuelta del bucle principal: sin latidos durante WATCHDOG_SECONDS el juego se da por bloqueado.
    static void heartbeat() { s_beat.store(nowMs(), std::memory_order_relaxed); }
    // El bucle espera a propósito (menús sin animación): el vigilante no cuenta ese tiempo.
    static void idle() { s_beat.store(0, std::memory_order_relaxed); }

    private:
    using ULONGLONG = unsigned long long;
    static constexpr ULONGLONG WATCHDOG_MS = 6000;
    static constexpr int MAX_FRAMES = 32;
    static constexpr unsigned NOTES = 24;

    static ULONGLONG nowMs() {
        return static_cast<ULONGLONG>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()) + 1;
    }

    // Escritura directa al archivo: no usa el Logger (su cerrojo o su buffer pueden ser lo que falla).
    static void writeTo(const char* path, const char* text, bool append) {
        const int fd = ::open(path, O_WRONLY | O_CREAT | (append ? O_APPEND : O_TRUNC), 0644);
        if (fd < 0) return;
        const ssize_t ignored = ::write(fd, text, std::strlen(text));
        (void)ignored;
        ::close(fd);
    }
    static void write(const char* text) {
        static const std::string log = PathsUtil::LOG_FILE_PATH.string();
        writeTo(log.c_str(), text, true);
        std::fputs(text, stderr);
    }

    static void report(const char* title, const char* extra) {
        char text[1024];
        std::snprintf(text, sizeof(text), "[ERROR][CRASH] %s%s\n[ERROR][CRASH] Etapa: %s | %s\n", title, extra, s_stage.load() ? s_stage.load() : "?", s_detail);
        write(text);
        write("[ERROR][CRASH] Funciones activas (de fuera hacia dentro, con la línea por la que iba cada una):\n");
        for (int d = 0; d < CrashScope::depth && d < CrashScope::MAX; ++d) {
            char line[200];
            std::snprintf(line, sizeof(line), "[ERROR][CRASH]   > %s (línea %d)\n", CrashScope::names[d], CrashScope::lines[d]);
            write(line);
        }
        const unsigned next = s_noteNext.load(std::memory_order_relaxed);
        write("[ERROR][CRASH] Últimos hechos (del más antiguo al más reciente):\n");
        for (unsigned k = 0; k < NOTES; ++k) {
            const char* note = s_notes[(next + k) % NOTES];
            if (!*note) continue;
            char line[sizeof(s_notes[0]) + 24];
            std::snprintf(line, sizeof(line), "[ERROR][CRASH]   - %s\n", note);
            write(line);
        }
    }

    static void backtrace() {
#if !defined(__ORBIS__)
        void* frames[MAX_FRAMES];
        const int count = ::backtrace(frames, MAX_FRAMES);
        for (int i = 0; i < count; ++i) {
            char line[64];
            std::snprintf(line, sizeof(line), "[ERROR][CRASH]   #%d %p\n", i, frames[i]);
            write(line);
        }
#endif
    }

    // Informe del último cierre inesperado (la etapa, el detalle y los hechos recientes ya están en el registro).
    static void dump() {
        static std::atomic<bool> done{ false };
        if (done.exchange(true)) return;
        char text[512];
        std::snprintf(text, sizeof(text), "Cierre inesperado.\nEtapa: %s\nDetalle: %s\nConsulta logs/app.log.\n", s_stage.load() ? s_stage.load() : "?", s_detail);
        static const std::string path = PathsUtil::CRASH_DUMP_PATH.string();
        writeTo(path.c_str(), text, false);
    }

    static void onTerminate() {
        report("std::terminate (excepción de C++ sin capturar)", "");
        backtrace();
        dump();
        std::abort();
    }

    static void onSignal(int signal) {
        static std::atomic<bool> inside{ false };
        if (inside.exchange(true)) std::_Exit(3);
        char extra[32];
        std::snprintf(extra, sizeof(extra), " (señal %d)", signal);
        report("Señal fatal", extra);
        backtrace();
        dump();
        std::_Exit(3);
    }

    // Avisa una vez cuando el bucle principal lleva WATCHDOG_MS sin latir (bucle infinito o espera eterna).
    static void watchdog() {
        heartbeat();
        bool warned = false;
        for (;;) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
            const ULONGLONG beat = s_beat.load(std::memory_order_relaxed);
            const ULONGLONG silent = beat == 0 ? 0 : nowMs() - beat;
            if (silent < WATCHDOG_MS) {
                warned = false;
                continue;
            }
            if (warned) continue;
            warned = true;
            char extra[64];
            std::snprintf(extra, sizeof(extra), " (%llu s sin responder)", static_cast<unsigned long long>(silent / 1000));
            report("El juego no responde", extra);
            dump();
        }
    }

    inline static std::atomic<const char*> s_stage{ "inicio" };
    inline static std::atomic<ULONGLONG> s_beat{ 0 };
    inline static char s_detail[160] = "";
    inline static char s_notes[NOTES][160] = {};
    inline static std::atomic<unsigned> s_noteNext{ 0 };
};
