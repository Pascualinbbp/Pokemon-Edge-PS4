#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <thread>
#include <vector>
#if defined(__ORBIS__)
#include <orbis/AudioOut.h>
#include <orbis/UserService.h>
#endif

namespace Audio {
    // Salida de sonido del sistema (sceAudioOut en PS4): un hilo mantiene unos pocos búferes pequeños en cola y pide a 'fill' más
    // muestras estéreo de 16 bits cada vez que uno termina. Fuera de la consola no hace nada (pruebas).
    class AudioDevice {
        public:
        using Fill = std::function<void(int16_t* out, int frames)>;
        static constexpr int BUFFERS = 6; // ~140 ms en cola: aguanta un tropiezo del juego sin cortar el sonido
        static constexpr int FRAMES = 1024; // ~23 ms por búfer a 44 100 Hz: poca latencia sin cortes

        // Para los logs: veces que un búfer llevaba más de un periodo terminado cuando se rellenó (el hilo llegó tarde) y el mayor tiempo que estuvo así.
        uint32_t lateRefills() const { return m_late.load(std::memory_order_relaxed); }
        uint32_t maxGapMs() { return m_maxGap.exchange(0, std::memory_order_relaxed); }

#if defined(__ORBIS__)
        // sceAudioOut solo admite 48 000 Hz: el hilo pide 'fill' a la frecuencia del mezclador y re-muestrea linealmente.
        bool start(int rate, Fill fill) {
            if (m_running) return true;
            m_fill = std::move(fill);
            sceAudioOutInit();
            m_port = sceAudioOutOpen(ORBIS_USER_SERVICE_USER_ID_SYSTEM, ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0, FRAMES, OUT_RATE, ORBIS_AUDIO_OUT_PARAM_FORMAT_S16_STEREO);
            if (m_port < 0) return false;
            m_running = true;
            m_thread = std::thread([this, rate] {
                std::vector<int16_t> source(static_cast<size_t>(FRAMES) * 2 * 2), out(static_cast<size_t>(FRAMES) * 2);
                int have = 0;           // fotogramas válidos en 'source'
                double pos = 0.0;       // posición de lectura (en fotogramas de origen)
                const double step = static_cast<double>(rate) / OUT_RATE;
                auto last = std::chrono::steady_clock::now();
                while (m_running) {
                    for (int i = 0; i < FRAMES; ++i) {
                        while (pos + 1.0 >= have) { // faltan datos de origen: se descarta lo ya usado y se pide más
                            const int used = static_cast<int>(pos);
                            if (used > 0) { std::copy(source.begin() + static_cast<size_t>(used) * 2, source.begin() + static_cast<size_t>(have) * 2, source.begin()); have -= used; pos -= used; }
                            if (have + FRAMES > FRAMES * 2) break;
                            m_fill(source.data() + static_cast<size_t>(have) * 2, FRAMES);
                            have += FRAMES;
                        }
                        const int i0 = static_cast<int>(pos);
                        const float f = static_cast<float>(pos - i0);
                        for (int c = 0; c < 2; ++c) {
                            const float a = source[static_cast<size_t>(i0) * 2 + c], b = source[static_cast<size_t>(i0 + 1) * 2 + c];
                            out[static_cast<size_t>(i) * 2 + c] = static_cast<int16_t>(a + (b - a) * f);
                        }
                        pos += step;
                    }
                    sceAudioOutOutput(m_port, out.data()); // bloquea hasta que el búfer anterior termina
                    const auto now = std::chrono::steady_clock::now();
                    const uint32_t gap = static_cast<uint32_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count());
                    last = now;
                    if (gap > 2u * FRAMES * 1000u / OUT_RATE) {
                        m_late.fetch_add(1, std::memory_order_relaxed);
                        uint32_t seen = m_maxGap.load(std::memory_order_relaxed);
                        while (gap > seen && !m_maxGap.compare_exchange_weak(seen, gap, std::memory_order_relaxed)) {}
                    }
                }
            });
            return true;
        }

        void stop() {
            if (!m_running) return;
            m_running = false;
            if (m_thread.joinable()) m_thread.join();
            sceAudioOutClose(m_port);
            m_port = -1;
        }

        private:
        static constexpr uint32_t OUT_RATE = 48000;
        int m_port = -1;
#else
        bool start(int, Fill) { return false; }
        void stop() {}
        private:
#endif
        std::atomic<uint32_t> m_late{ 0 }, m_maxGap{ 0 };
        Fill m_fill;
        std::thread m_thread;
        std::atomic<bool> m_running{ false };
    };
}
