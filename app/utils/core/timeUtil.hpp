#pragma once
#include <algorithm>
#include <chrono>
#include <ctime>
#include <string>

namespace TimeUtil {
    // Fecha y hora local con formato "03/10/2026 02:14". Devuelve "" si no hay fecha válida.
    inline std::string formatLocal(std::time_t time) {
        if (time <= 0) return {};

        std::tm local = {};
        if (localtime_r(&time, &local) == nullptr) return {};

        char buffer[32];
        const size_t length = std::strftime(buffer, sizeof(buffer), "%d/%m/%Y %H:%M", &local);
        return std::string(buffer, length);
    }

    // Cronómetro de frames con el reloj monotónico.
    class FrameTimer {
        public:
        FrameTimer() { reset(); }

        // Reinicia la cuenta (por ejemplo, tras una espera en la que no se dibujó nada).
        void reset() { m_last = Clock::now(); }

        // Segundos desde la última llamada, limitados a maxSeconds para que una pausa larga no dispare la simulación.
        float tick(float maxSeconds) {
            const Clock::time_point now = Clock::now();
            const float seconds = std::chrono::duration<float>(now - m_last).count();
            m_last = now;
            return (std::min)(seconds, maxSeconds);
        }

        private:
        using Clock = std::chrono::steady_clock;
        Clock::time_point m_last;
    };
}
