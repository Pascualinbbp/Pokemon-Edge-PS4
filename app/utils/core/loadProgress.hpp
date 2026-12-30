#pragma once
#include <algorithm>
#include <atomic>

// Progreso REAL de la carga del mundo (0..1): lo escribe el hilo que construye la escena y lo lee la pantalla de carga.
namespace LoadProgress {
    inline std::atomic<float> value{ 0.0f };
    inline void reset() { value.store(0.0f); }
    // Sube a `from + (to - from) * step / steps`; nunca baja.
    inline void set(float v) { const float c = (std::min)(1.0f, (std::max)(0.0f, v)); if (c > value.load()) value.store(c); }
    inline float get() { return value.load(); }
}
