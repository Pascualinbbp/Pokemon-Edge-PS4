#pragma once
// Backend de ImGui por software (sustituye a imgui_impl_win32 + imgui_impl_dx11): dibuja las listas de ImGui directamente en el búfer
// de pantalla de la CPU (0xAARRGGBB). Admite las texturas dinámicas de ImGui (atlas de la fuente) y texturas propias (D3D11 SRV).
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <unordered_set>
#include <vector>
#include "imgui.h"
#include "graphicsDevice.hpp"

namespace ImGuiSoft {
    struct FontTexture { int width = 0, height = 0; bool alphaOnly = false; std::vector<uint8_t> pixels; };

    namespace detail {
        inline std::unordered_set<const void*> fontTextures;
        inline std::chrono::steady_clock::time_point last;
        inline bool haveLast = false;

        // Color de una textura en (u, v) como 0xAABBGGRR (formato de los vértices de ImGui). bilinear solo para imágenes del usuario.
        inline uint32_t sample(const void* id, float u, float v, bool bilinear) {
            if (fontTextures.count(id)) {
                const FontTexture* t = static_cast<const FontTexture*>(id);
                const int x = (std::clamp)(static_cast<int>(u * t->width), 0, t->width - 1), y = (std::clamp)(static_cast<int>(v * t->height), 0, t->height - 1);
                if (t->alphaOnly) return (static_cast<uint32_t>(t->pixels[static_cast<size_t>(y) * t->width + x]) << 24) | 0x00FFFFFFu;
                uint32_t c; std::memcpy(&c, &t->pixels[(static_cast<size_t>(y) * t->width + x) * 4], 4); return c;
            }
            const ID3D11ShaderResourceView* srv = static_cast<const ID3D11ShaderResourceView*>(id);
            const SoftTexture& t = srv->texture->color;
            const std::vector<uint32_t>& m = t.mips[0];
            auto at = [&](int x, int y) { return m[static_cast<size_t>((std::clamp)(y, 0, t.height - 1)) * t.width + (std::clamp)(x, 0, t.width - 1)]; };
            if (!bilinear) return at(static_cast<int>(u * t.width), static_cast<int>(v * t.height));
            const float fx = u * t.width - 0.5f, fy = v * t.height - 0.5f;
            const int x0 = static_cast<int>(std::floor(fx)), y0 = static_cast<int>(std::floor(fy));
            const float ax = fx - x0, ay = fy - y0;
            const uint32_t c[4] = { at(x0, y0), at(x0 + 1, y0), at(x0, y0 + 1), at(x0 + 1, y0 + 1) };
            uint32_t out = 0;
            for (int ch = 0; ch < 4; ++ch) {
                const int s = ch * 8;
                const float top = ((c[0] >> s) & 255) * (1 - ax) + ((c[1] >> s) & 255) * ax, bot = ((c[2] >> s) & 255) * (1 - ax) + ((c[3] >> s) & 255) * ax;
                out |= static_cast<uint32_t>(top * (1 - ay) + bot * ay + 0.5f) << s;
            }
            return out;
        }

        inline void blend(uint32_t& dst, uint32_t abgr, int alphaScale = 255) {
            const uint32_t a = (((abgr >> 24) & 255) * alphaScale) / 255;
            if (a == 0) return;
            const uint32_t r = abgr & 255, g = (abgr >> 8) & 255, b = (abgr >> 16) & 255;
            if (a == 255) { dst = 0xFF000000u | (r << 16) | (g << 8) | b; return; }
            const uint32_t dr = (dst >> 16) & 255, dg = (dst >> 8) & 255, db = dst & 255, ia = 255 - a;
            dst = 0xFF000000u | (((r * a + dr * ia) / 255) << 16) | (((g * a + dg * ia) / 255) << 8) | ((b * a + db * ia) / 255);
        }

        inline void updateTextures(ImDrawData* data) {
            if (!data->Textures) return;
            for (ImTextureData* tex : *data->Textures) {
                if (tex->Status == ImTextureStatus_WantCreate) {
                    FontTexture* t = new FontTexture();
                    t->width = tex->Width; t->height = tex->Height; t->alphaOnly = tex->Format == ImTextureFormat_Alpha8;
                    t->pixels.assign(static_cast<size_t>(tex->Width) * tex->Height * tex->BytesPerPixel, 0);
                    fontTextures.insert(t);
                    tex->SetTexID(reinterpret_cast<ImTextureID>(t));
                    tex->BackendUserData = t;
                }
                if (tex->Status == ImTextureStatus_WantCreate || tex->Status == ImTextureStatus_WantUpdates) {
                    FontTexture* t = static_cast<FontTexture*>(tex->BackendUserData);
                    // Se copia el atlas entero: es pequeño y evita errores con las regiones parciales.
                    std::memcpy(t->pixels.data(), tex->GetPixels(), t->pixels.size());
                    tex->SetStatus(ImTextureStatus_OK);
                }
                if (tex->Status == ImTextureStatus_WantDestroy && tex->UnusedFrames > 0) {
                    FontTexture* t = static_cast<FontTexture*>(tex->BackendUserData);
                    fontTextures.erase(t); delete t;
                    tex->SetTexID(ImTextureID_Invalid); tex->BackendUserData = nullptr;
                    tex->SetStatus(ImTextureStatus_Destroyed);
                }
            }
        }

        // Rectángulo alineado con los ejes (la inmensa mayoría de lo que dibuja ImGui: fondos, botones, texto): recorre filas enteras sin
        // calcular coordenadas baricéntricas. Devuelve false si los 6 índices no forman uno (entonces se dibujan como triángulos).
        inline bool drawQuad(uint32_t* pixels, int W, int H, const ImDrawVert* v, const ImDrawIdx* idx, const ImVec4& clip, const void* tex, bool bilinear) {
            if (idx[3] != idx[0] || idx[4] != idx[2]) return false;
            const ImDrawVert& v0 = v[idx[0]]; const ImDrawVert& v1 = v[idx[1]]; const ImDrawVert& v2 = v[idx[2]]; const ImDrawVert& v3 = v[idx[5]];
            const bool a = v0.pos.x == v1.pos.x && v1.pos.y == v2.pos.y && v2.pos.x == v3.pos.x && v3.pos.y == v0.pos.y;
            const bool b = v0.pos.y == v1.pos.y && v1.pos.x == v2.pos.x && v2.pos.y == v3.pos.y && v3.pos.x == v0.pos.x;
            if (!a && !b) return false;
            if (v0.col != v1.col || v0.col != v2.col || v0.col != v3.col) return false; // degradados: camino general
            const ImDrawVert* lo = &v0; const ImDrawVert* hi = &v0;
            for (const ImDrawVert* q : { &v1, &v2, &v3 }) {
                if (q->pos.x + q->pos.y < lo->pos.x + lo->pos.y) lo = q;
                if (q->pos.x + q->pos.y > hi->pos.x + hi->pos.y) hi = q;
            }
            const float x0 = lo->pos.x, y0 = lo->pos.y, x1 = hi->pos.x, y1 = hi->pos.y;
            if (x1 <= x0 || y1 <= y0) return true;
            const int xs = (std::max)(static_cast<int>(std::ceil((std::max)(x0, clip.x) - 0.5f)), 0), xe = (std::min)(static_cast<int>(std::ceil((std::min)(x1, clip.z) - 0.5f)), W);
            const int ys = (std::max)(static_cast<int>(std::ceil((std::max)(y0, clip.y) - 0.5f)), 0), ye = (std::min)(static_cast<int>(std::ceil((std::min)(y1, clip.w) - 0.5f)), H);
            if (xs >= xe || ys >= ye) return true;
            const bool flat = lo->uv.x == hi->uv.x && lo->uv.y == hi->uv.y;
            auto mul = [](uint32_t p, uint32_t q) { return (p * q + 127) / 255; };
            auto tinted = [&](uint32_t t) {
                const uint32_t c = v0.col;
                return (mul((c >> 24) & 255, (t >> 24) & 255) << 24) | (mul((c >> 16) & 255, (t >> 16) & 255) << 16) | (mul((c >> 8) & 255, (t >> 8) & 255) << 8) | mul(c & 255, t & 255);
            };
            const float du = (hi->uv.x - lo->uv.x) / (x1 - x0), dv = (hi->uv.y - lo->uv.y) / (y1 - y0);
            const uint32_t flatColor = flat ? tinted(sample(tex, lo->uv.x, lo->uv.y, bilinear)) : 0;
            const uint32_t fa = (flatColor >> 24) & 255;
            const uint32_t fpix = 0xFF000000u | ((flatColor & 255) << 16) | (flatColor & 0xFF00u) | ((flatColor >> 16) & 255);
            for (int y = ys; y < ye; ++y) {
                uint32_t* row = pixels + static_cast<size_t>(y) * W;
                if (flat) {
                    if (fa == 0) continue;
                    if (fa == 255) { for (int x = xs; x < xe; ++x) row[x] = fpix; continue; }
                    const uint32_t r = flatColor & 255, g = (flatColor >> 8) & 255, bl = (flatColor >> 16) & 255, ia = 255 - fa;
                    const uint32_t pr = r * fa, pg = g * fa, pb = bl * fa;
                    for (int x = xs; x < xe; ++x) {
                        const uint32_t d = row[x];
                        row[x] = 0xFF000000u | (((pr + ((d >> 16) & 255) * ia) / 255) << 16) | (((pg + ((d >> 8) & 255) * ia) / 255) << 8) | ((pb + (d & 255) * ia) / 255);
                    }
                    continue;
                }
                const float vv = lo->uv.y + (y + 0.5f - y0) * dv;
                for (int x = xs; x < xe; ++x) blend(row[x], tinted(sample(tex, lo->uv.x + (x + 0.5f - x0) * du, vv, bilinear)));
            }
            return true;
        }

        inline void drawTriangle(uint32_t* pixels, int W, int H, const ImDrawVert& a, const ImDrawVert& b, const ImDrawVert& c, const ImVec4& clip, const void* tex, bool bilinear) {
            const float minx = (std::max)({ (std::min)({ a.pos.x, b.pos.x, c.pos.x }), clip.x, 0.0f });
            const float maxx = (std::min)({ (std::max)({ a.pos.x, b.pos.x, c.pos.x }), clip.z, static_cast<float>(W) });
            const float miny = (std::max)({ (std::min)({ a.pos.y, b.pos.y, c.pos.y }), clip.y, 0.0f });
            const float maxy = (std::min)({ (std::max)({ a.pos.y, b.pos.y, c.pos.y }), clip.w, static_cast<float>(H) });
            if (minx >= maxx || miny >= maxy) return;
            const float area = (b.pos.x - a.pos.x) * (c.pos.y - a.pos.y) - (c.pos.x - a.pos.x) * (b.pos.y - a.pos.y);
            if (std::fabs(area) < 1e-8f) return;
            const float inv = 1.0f / area;
            const bool flat = a.col == b.col && a.col == c.col && a.uv.x == b.uv.x && a.uv.x == c.uv.x && a.uv.y == b.uv.y && a.uv.y == c.uv.y;
            uint32_t flatColor = 0;
            if (flat) {
                flatColor = a.col;
                const uint32_t t = sample(tex, a.uv.x, a.uv.y, bilinear);
                const uint32_t ta = (t >> 24) & 255, ca = (flatColor >> 24) & 255;
                auto mul = [](uint32_t x, uint32_t y) { return (x * y + 127) / 255; };
                flatColor = (mul(ca, ta) << 24) | (mul((flatColor >> 16) & 255, (t >> 16) & 255) << 16) | (mul((flatColor >> 8) & 255, (t >> 8) & 255) << 8) | mul(flatColor & 255, t & 255);
            }
            const int y0 = static_cast<int>(std::floor(miny)), y1 = static_cast<int>(std::ceil(maxy));
            const int x0 = static_cast<int>(std::floor(minx)), x1 = static_cast<int>(std::ceil(maxx));
            for (int y = y0; y < y1; ++y) {
                const float py = y + 0.5f;
                if (py < clip.y || py >= clip.w) continue;
                // Tramo de la fila que cae dentro del triángulo (cruce de la recta de la fila con sus tres aristas): no se recorre todo el rectángulo envolvente
                float sx0 = 1.0e30f, sx1 = -1.0e30f;
                const ImVec2* pts[3] = { &a.pos, &b.pos, &c.pos };
                for (int e = 0; e < 3; ++e) {
                    const ImVec2& p = *pts[e]; const ImVec2& q = *pts[(e + 1) % 3];
                    if ((p.y <= py && q.y > py) || (q.y <= py && p.y > py)) {
                        const float t = (py - p.y) / (q.y - p.y), xx = p.x + (q.x - p.x) * t;
                        sx0 = (std::min)(sx0, xx); sx1 = (std::max)(sx1, xx);
                    }
                }
                if (sx0 > sx1) continue;
                const int xa = (std::max)(x0, static_cast<int>(std::floor(sx0 - 0.5f - 1e-3f))), xb = (std::min)(x1, static_cast<int>(std::ceil(sx1 - 0.5f + 1e-3f)) + 1);
                for (int x = xa; x < xb; ++x) {
                    const float px = x + 0.5f;
                    if (px < clip.x || px >= clip.z) continue;
                    const float w1 = ((px - a.pos.x) * (c.pos.y - a.pos.y) - (c.pos.x - a.pos.x) * (py - a.pos.y)) * inv;
                    const float w2 = ((b.pos.x - a.pos.x) * (py - a.pos.y) - (px - a.pos.x) * (b.pos.y - a.pos.y)) * inv;
                    const float w0 = 1.0f - w1 - w2;
                    if (w0 < -1e-4f || w1 < -1e-4f || w2 < -1e-4f) continue;
                    uint32_t& dst = pixels[static_cast<size_t>(y) * W + x];
                    if (flat) { blend(dst, flatColor); continue; }
                    const float u = a.uv.x * w0 + b.uv.x * w1 + c.uv.x * w2, v = a.uv.y * w0 + b.uv.y * w1 + c.uv.y * w2;
                    uint32_t col = 0;
                    for (int ch = 0; ch < 4; ++ch) {
                        const int s = ch * 8;
                        col |= static_cast<uint32_t>((std::clamp)(((a.col >> s) & 255) * w0 + ((b.col >> s) & 255) * w1 + ((c.col >> s) & 255) * w2 + 0.5f, 0.0f, 255.0f)) << s;
                    }
                    const uint32_t t = sample(tex, u, v, bilinear);
                    auto mul = [](uint32_t p, uint32_t q) { return (p * q + 127) / 255; };
                    blend(dst, (mul((col >> 24) & 255, (t >> 24) & 255) << 24) | (mul((col >> 16) & 255, (t >> 16) & 255) << 16) | (mul((col >> 8) & 255, (t >> 8) & 255) << 8) | mul(col & 255, t & 255));
                }
            }
        }
    }

    inline void init() {
        ImGuiIO& io = ImGui::GetIO();
        io.BackendRendererName = "imgui_impl_soft";
        io.BackendFlags |= ImGuiBackendFlags_RendererHasTextures;
    }

    inline void shutdown() {
        for (const void* t : detail::fontTextures) delete static_cast<const FontTexture*>(t);
        detail::fontTextures.clear();
    }

    inline void newFrame() {
        ImGuiIO& io = ImGui::GetIO();
        io.DisplaySize = ImVec2(static_cast<float>(GraphicsDevice::width()), static_cast<float>(GraphicsDevice::height()));
        const auto now = std::chrono::steady_clock::now();
        io.DeltaTime = detail::haveLast ? (std::max)(1.0e-5f, std::chrono::duration<float>(now - detail::last).count()) : 1.0f / 60.0f;
        detail::last = now; detail::haveLast = true;
    }

    inline void renderDrawData(ImDrawData* data) {
        detail::updateTextures(data);
        GraphicsDevice::context()->Flush(); // lo 3D pendiente debe estar en el búfer antes de dibujar encima
        uint32_t* pixels = GraphicsDevice::pixels();
        const int W = GraphicsDevice::width(), H = GraphicsDevice::height();
        for (const ImDrawList* list : data->CmdLists) {
            for (const ImDrawCmd& cmd : list->CmdBuffer) {
                if (cmd.UserCallback) continue;
                const ImVec4 clip(cmd.ClipRect.x, cmd.ClipRect.y, cmd.ClipRect.z, cmd.ClipRect.w);
                if (clip.z <= clip.x || clip.w <= clip.y) continue;
                const void* tex = reinterpret_cast<const void*>(cmd.GetTexID());
                if (!tex) continue;
                const bool bilinear = !detail::fontTextures.count(tex);
                const ImDrawIdx* idx = list->IdxBuffer.Data + cmd.IdxOffset;
                const ImDrawVert* vtx = list->VtxBuffer.Data + cmd.VtxOffset;
                for (unsigned i = 0; i + 2 < cmd.ElemCount; i += 3) {
                    if (i + 5 < cmd.ElemCount && detail::drawQuad(pixels, W, H, vtx, idx + i, clip, tex, bilinear)) { i += 3; continue; }
                    detail::drawTriangle(pixels, W, H, vtx[idx[i]], vtx[idx[i + 1]], vtx[idx[i + 2]], clip, tex, bilinear);
                }
            }
        }
    }
}
