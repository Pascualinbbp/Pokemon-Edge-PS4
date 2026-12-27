#pragma once
// Rasterizador por software con hilos: recibe triángulos ya transformados por los shaders de vértice (softShaders.hpp),
// los reparte en franjas horizontales y las pinta en paralelo. PS4 no puede compilar shaders propios (Piglet solo acepta
// binarios PSSL precompilados), así que todo el dibujado 3D se hace en la CPU.
#include <atomic>
#include <condition_variable>
#include <cstring>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>
#include "softShaders.hpp"

namespace Soft {
    using namespace SoftShaders;

    struct Target {
        uint32_t* color = nullptr;   // 0xAARRGGBB (nullptr: solo profundidad)
        float* depth = nullptr;
        int width = 0, height = 0;
    };

    enum class Cmp { NEVER = 1, LESS, EQUAL, LESS_EQUAL, GREATER, NOT_EQUAL, GREATER_EQUAL, ALWAYS };
    enum class Cull { NONE = 1, FRONT, BACK };
    // Factores de mezcla (mismos valores que D3D11_BLEND).
    struct Blend { bool enable = false; int src = 2, dst = 1, srcA = 2, dstA = 1; };

    struct DrawState {
        VsFn vs = nullptr; PsFn ps = nullptr;
        float object[40] = {};
        std::shared_ptr<const std::vector<float>> frame;
        const SoftTexture* texture = nullptr; const SoftDepthMap* shadow = nullptr; bool wrap = true;
        Blend blend; bool depthTest = true, depthWrite = true; Cmp depthFunc = Cmp::LESS;
        Cull cull = Cull::BACK; bool frontCcw = false; float slopeBias = 0.0f;
        int numVarying = 0;
    };

    struct Tri {
        float edge[3][3];
        float z[3], iw[3];
        float var[MAX_VARYING][3];
        float lod;
        int x0, x1, y0, y1;
        uint32_t state;
    };

    struct Viewport { float x = 0, y = 0, w = 0, h = 0, minZ = 0, maxZ = 1; };

    class Rasterizer {
        public:
        static constexpr int BAND_HEIGHT = 16;

        Rasterizer() {
            unsigned n = std::thread::hardware_concurrency();
            if (n == 0) n = 2;
            m_workerCount = static_cast<int>((std::min)(n, 8u)) - 1;
            for (int i = 0; i < m_workerCount; ++i) m_workers.emplace_back([this] { workerLoop(); });
        }
        ~Rasterizer() {
            { std::lock_guard<std::mutex> lock(m_mutex); m_quit = true; ++m_generation; }
            m_wake.notify_all();
            for (auto& t : m_workers) t.join();
        }

        void setTarget(const Target& t) { flush(); m_target = t; }
        const Target& target() const { return m_target; }
        void setViewport(const Viewport& v) { m_viewport = v; }
        const Viewport& viewport() const { return m_viewport; }

        void clearColor(uint32_t argb) { flush(); if (m_target.color) std::fill(m_target.color, m_target.color + static_cast<size_t>(m_target.width) * m_target.height, argb); }
        void clearDepth(float z) { flush(); if (m_target.depth) std::fill(m_target.depth, m_target.depth + static_cast<size_t>(m_target.width) * m_target.height, z); }

        // Vértices de un triángulo ya pasados por el shader de vértice.
        struct Vertex { VsOut v; };

        // Prepara el estado de un Draw; devuelve su índice (las funciones addTriangle lo usan).
        uint32_t beginDraw(const DrawState& s) {
            m_states.push_back(s);
            return static_cast<uint32_t>(m_states.size() - 1);
        }

        void addTriangle(uint32_t state, const VsOut& a, const VsOut& b, const VsOut& c) {
            if (!m_target.width) return;
            const DrawState& st = m_states[state];
            // Códigos de recorte: z<0, z>w, y bandas de guarda para x/y.
            constexpr float G = 6.0f;
            auto code = [](const VsOut& v) {
                const float w = v.pos[3];
                int c = 0;
                if (v.pos[2] < 0.0f) c |= 1;
                if (v.pos[2] > w) c |= 2;
                if (v.pos[0] < -G * w) c |= 4;
                if (v.pos[0] > G * w) c |= 8;
                if (v.pos[1] < -G * w) c |= 16;
                if (v.pos[1] > G * w) c |= 32;
                return c;
            };
            const int ca = code(a), cb = code(b), cc = code(c);
            if ((ca & cb & cc) != 0) return;
            if ((ca | cb | cc) == 0) { setupTriangle(state, st, a, b, c); return; }

            // Sutherland-Hodgman contra los 6 planos.
            VsOut poly[2][16];
            int n = 3, cur = 0;
            poly[0][0] = a; poly[0][1] = b; poly[0][2] = c;
            for (int plane = 0; plane < 6 && n >= 3; ++plane) {
                int m = 0;
                auto dist = [&](const VsOut& v) {
                    const float w = v.pos[3];
                    switch (plane) {
                        case 0: return v.pos[2];
                        case 1: return w - v.pos[2];
                        case 2: return v.pos[0] + G * w;
                        case 3: return G * w - v.pos[0];
                        case 4: return v.pos[1] + G * w;
                        default: return G * w - v.pos[1];
                    }
                };
                for (int i = 0; i < n; ++i) {
                    const VsOut& p = poly[cur][i];
                    const VsOut& q = poly[cur][(i + 1) % n];
                    const float dp = dist(p), dq = dist(q);
                    if (dp >= 0.0f) poly[1 - cur][m++] = p;
                    if ((dp >= 0.0f) != (dq >= 0.0f)) {
                        const float t = dp / (dp - dq);
                        VsOut r;
                        for (int k = 0; k < 4; ++k) r.pos[k] = p.pos[k] + (q.pos[k] - p.pos[k]) * t;
                        for (int k = 0; k < st.numVarying; ++k) r.var[k] = p.var[k] + (q.var[k] - p.var[k]) * t;
                        if (m < 15) poly[1 - cur][m++] = r;
                    }
                }
                n = m; cur = 1 - cur;
            }
            for (int i = 1; i + 1 < n; ++i) setupTriangle(state, st, poly[cur][0], poly[cur][i], poly[cur][i + 1]);
        }

        // Pinta todo lo pendiente (franjas en paralelo) y deja la cola vacía.
        void flush() {
            if (m_tris.empty()) { m_states.clear(); return; }
            m_job = true;
            m_nextBand.store(0);
            { std::lock_guard<std::mutex> lock(m_mutex); ++m_generation; m_busy = m_workerCount; }
            m_wake.notify_all();
            runBands();
            { std::unique_lock<std::mutex> lock(m_mutex); m_done.wait(lock, [this] { return m_busy == 0; }); }
            m_tris.clear(); m_states.clear();
            for (auto& band : m_bands) band.clear();
            m_job = false;
        }

        private:
        Target m_target;
        Viewport m_viewport;
        std::vector<DrawState> m_states;
        std::vector<Tri> m_tris;
        std::vector<std::vector<uint32_t>> m_bands;
        
        std::vector<std::thread> m_workers;
        int m_workerCount = 0;
        std::mutex m_mutex;
        std::condition_variable m_wake, m_done;
        unsigned long m_generation = 0;
        int m_busy = 0;
        bool m_quit = false, m_job = false;
        std::atomic<int> m_nextBand{ 0 };

        void workerLoop() {
            unsigned long seen = 0;
            for (;;) {
                {
                    std::unique_lock<std::mutex> lock(m_mutex);
                    m_wake.wait(lock, [&] { return m_generation != seen; });
                    seen = m_generation;
                    if (m_quit) return;
                }
                runBands();
                { std::lock_guard<std::mutex> lock(m_mutex); if (--m_busy == 0) m_done.notify_one(); }
            }
        }

        void runBands() {
            const int bands = static_cast<int>(m_bands.size());
            for (;;) {
                const int b = m_nextBand.fetch_add(1);
                if (b >= bands) break;
                if (!m_bands[b].empty()) renderBand(b);
            }
        }

        void setupTriangle(uint32_t stateIndex, const DrawState& st, const VsOut& a, const VsOut& b, const VsOut& c) {
            const VsOut* v[3] = { &a, &b, &c };
            float sx[3], sy[3], sz[3], iw[3];
            for (int i = 0; i < 3; ++i) {
                const float w = v[i]->pos[3];
                if (w <= 1e-9f) return;
                iw[i] = 1.0f / w;
                sx[i] = (v[i]->pos[0] * iw[i] * 0.5f + 0.5f) * m_viewport.w + m_viewport.x;
                sy[i] = (-v[i]->pos[1] * iw[i] * 0.5f + 0.5f) * m_viewport.h + m_viewport.y;
                sz[i] = m_viewport.minZ + v[i]->pos[2] * iw[i] * (m_viewport.maxZ - m_viewport.minZ);
            }
            float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]); // > 0: horario en pantalla
            if (std::fabs(area) < 1e-6f) return;
            const bool front = st.frontCcw ? area < 0.0f : area > 0.0f;
            if (st.cull == Cull::BACK && !front) return;
            if (st.cull == Cull::FRONT && front) return;

            Tri t;
            const float minx = (std::min)({ sx[0], sx[1], sx[2] }), maxx = (std::max)({ sx[0], sx[1], sx[2] });
            const float miny = (std::min)({ sy[0], sy[1], sy[2] }), maxy = (std::max)({ sy[0], sy[1], sy[2] });
            const int clipX0 = (std::max)(0, static_cast<int>(std::floor(m_viewport.x))), clipX1 = (std::min)(m_target.width, static_cast<int>(std::ceil(m_viewport.x + m_viewport.w)));
            const int clipY0 = (std::max)(0, static_cast<int>(std::floor(m_viewport.y))), clipY1 = (std::min)(m_target.height, static_cast<int>(std::ceil(m_viewport.y + m_viewport.h)));
            t.x0 = (std::max)(clipX0, static_cast<int>(std::floor(minx))); t.x1 = (std::min)(clipX1, static_cast<int>(std::ceil(maxx)) + 1);
            t.y0 = (std::max)(clipY0, static_cast<int>(std::floor(miny))); t.y1 = (std::min)(clipY1, static_cast<int>(std::ceil(maxy)) + 1);
            if (t.x0 >= t.x1 || t.y0 >= t.y1) return;

            const float sign = area > 0.0f ? 1.0f : -1.0f;
            for (int i = 0; i < 3; ++i) {
                const int j = (i + 1) % 3;
                const float dx = sx[j] - sx[i], dy = sy[j] - sy[i];
                t.edge[i][0] = -dy * sign; t.edge[i][1] = dx * sign; t.edge[i][2] = (-dx * sy[i] + dy * sx[i]) * sign;
            }
            const float inv = 1.0f / area;
            auto plane = [&](float f0, float f1, float f2, float* out) {
                const float A = ((f1 - f0) * (sy[2] - sy[0]) - (f2 - f0) * (sy[1] - sy[0])) * inv;
                const float B = ((f2 - f0) * (sx[1] - sx[0]) - (f1 - f0) * (sx[2] - sx[0])) * inv;
                out[0] = A; out[1] = B; out[2] = f0 - A * sx[0] - B * sy[0];
            };
            plane(sz[0], sz[1], sz[2], t.z);
            if (st.slopeBias != 0.0f) t.z[2] += st.slopeBias * (std::max)(std::fabs(t.z[0]), std::fabs(t.z[1]));
            plane(iw[0], iw[1], iw[2], t.iw);
            for (int k = 0; k < st.numVarying; ++k) plane(a.var[k] * iw[0], b.var[k] * iw[1], c.var[k] * iw[2], t.var[k]);

            t.lod = 0.0f;
            if (st.texture && st.ps) { // nivel de mipmap por triángulo: área en texeles / área en píxeles
                const int u = MODEL_UV_VARYING;
                const float tw = static_cast<float>(st.texture->width), th = static_cast<float>(st.texture->height);
                const float uvArea = std::fabs((b.var[u] - a.var[u]) * (c.var[u + 1] - a.var[u + 1]) - (c.var[u] - a.var[u]) * (b.var[u + 1] - a.var[u + 1])) * tw * th;
                const float ratio = uvArea / std::fabs(area);
                t.lod = ratio > 1.0f ? 0.5f * std::log2(ratio) : 0.0f;
            }
            t.state = stateIndex;

            const size_t index = m_tris.size();
            m_tris.push_back(t);
            const int bandCount = (m_target.height + BAND_HEIGHT - 1) / BAND_HEIGHT;
            if (static_cast<int>(m_bands.size()) != bandCount) m_bands.assign(bandCount, {});
            for (int band = t.y0 / BAND_HEIGHT; band <= (t.y1 - 1) / BAND_HEIGHT; ++band) m_bands[band].push_back(static_cast<uint32_t>(index));
        }

        static inline bool depthPass(Cmp f, float z, float stored) {
            switch (f) {
                case Cmp::NEVER: return false; case Cmp::LESS: return z < stored; case Cmp::EQUAL: return z == stored;
                case Cmp::LESS_EQUAL: return z <= stored; case Cmp::GREATER: return z > stored; case Cmp::NOT_EQUAL: return z != stored;
                case Cmp::GREATER_EQUAL: return z >= stored; default: return true;
            }
        }
        static inline float factor(int f, const float* s, const float* d, int ch) { // ch: 0..2 = rgb, 3 = alfa
            switch (f) {
                case 1: return 0.0f; case 2: return 1.0f;
                case 3: return s[ch]; case 4: return 1.0f - s[ch];
                case 5: return s[3]; case 6: return 1.0f - s[3];
                case 7: return d[3]; case 8: return 1.0f - d[3];
                case 9: return d[ch]; default: return 1.0f - d[ch];
            }
        }
        static inline uint8_t to8(float v) { return static_cast<uint8_t>(v <= 0.0f ? 0.0f : (v >= 1.0f ? 255.0f : v * 255.0f + 0.5f)); }

        void renderBand(int band) {
            const int by0 = band * BAND_HEIGHT, by1 = (std::min)(m_target.height, by0 + BAND_HEIGHT);
            Env env;
            float var[MAX_VARYING], rgba[4];
            for (const uint32_t index : m_bands[band]) {
                const Tri& t = m_tris[index];
                const DrawState& st = m_states[t.state];
                const float* frame = st.frame ? st.frame->data() : nullptr;
                env.object = st.object; env.frame = frame; env.texture = st.texture; env.shadow = st.shadow; env.lod = t.lod; env.wrap = st.wrap;
                const int ya = (std::max)(t.y0, by0), yb = (std::min)(t.y1, by1);
                for (int y = ya; y < yb; ++y) {
                    const float yc = y + 0.5f;
                    float xmin = static_cast<float>(t.x0), xmax = static_cast<float>(t.x1 - 1);
                    bool empty = false;
                    for (int e = 0; e < 3 && !empty; ++e) {
                        const float A = t.edge[e][0], rest = t.edge[e][1] * yc + t.edge[e][2];
                        if (std::fabs(A) < 1e-12f) { if (rest < 0.0f) empty = true; continue; }
                        const float x = -rest / A - 0.5f; // x + 0.5 >= -rest / A
                        if (A > 0.0f) xmin = (std::max)(xmin, ceilf(x)); else xmax = (std::min)(xmax, floorf(x));
                    }
                    if (empty || xmin > xmax) continue;
                    const int xs = static_cast<int>(xmin), xe = static_cast<int>(xmax);
                    uint32_t* colorRow = m_target.color ? m_target.color + static_cast<size_t>(y) * m_target.width : nullptr;
                    float* depthRow = m_target.depth ? m_target.depth + static_cast<size_t>(y) * m_target.width : nullptr;
                    for (int x = xs; x <= xe; ++x) {
                        const float px = x + 0.5f;
                        const float z = t.z[0] * px + t.z[1] * yc + t.z[2];
                        if (st.depthTest && depthRow && !depthPass(st.depthFunc, z, depthRow[x])) continue;
                        if (!st.ps) { // solo profundidad
                            if (st.depthWrite && depthRow) depthRow[x] = z;
                            continue;
                        }
                        const float w = 1.0f / (t.iw[0] * px + t.iw[1] * yc + t.iw[2]);
                        for (int k = 0; k < st.numVarying; ++k) var[k] = (t.var[k][0] * px + t.var[k][1] * yc + t.var[k][2]) * w;
                        if (!st.ps(env, var, px, yc, rgba)) continue;
                        if (st.depthWrite && depthRow) depthRow[x] = z;
                        if (!colorRow) continue;
                        uint32_t& dst = colorRow[x];
                        if (!st.blend.enable) {
                            dst = 0xFF000000u | (static_cast<uint32_t>(to8(rgba[0])) << 16) | (static_cast<uint32_t>(to8(rgba[1])) << 8) | to8(rgba[2]);
                        } else {
                            const float d[4] = { ((dst >> 16) & 255) / 255.0f, ((dst >> 8) & 255) / 255.0f, (dst & 255) / 255.0f, 1.0f };
                            float o[3];
                            for (int ch = 0; ch < 3; ++ch) o[ch] = rgba[ch] * factor(st.blend.src, rgba, d, ch) + d[ch] * factor(st.blend.dst, rgba, d, ch);
                            dst = 0xFF000000u | (static_cast<uint32_t>(to8(o[0])) << 16) | (static_cast<uint32_t>(to8(o[1])) << 8) | to8(o[2]);
                        }
                    }
                }
            }
        }
    };
}
