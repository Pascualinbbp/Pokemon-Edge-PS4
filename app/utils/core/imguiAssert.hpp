#pragma once
// Se incluye a la fuerza en toda la compilación (/FI): las aserciones de ImGui dejan en el registro cuál falló y dónde antes de cerrar el juego.
#ifdef __cplusplus
extern "C++" void ImGuiAssertFailed(const char* expression, const char* file, int line);
#else
void ImGuiAssertFailed(const char* expression, const char* file, int line);
#endif
#define IM_ASSERT(_EXPR) ((void)((!!(_EXPR)) || (ImGuiAssertFailed(#_EXPR, __FILE__, __LINE__), 0)))

// PS4 (OpenOrbis): con algunas versiones del SDK las funciones de clasificación de math.h quedan en el espacio global pero no en std.
// Al terminar de incluir <cmath> se exponen en std (repetir una declaración using en un espacio de nombres es válido).
#if defined(__ORBIS__) && defined(__cplusplus)
#include <cmath>
#include <math.h>
namespace std {
using ::isfinite;
using ::isinf;
using ::isnan;
using ::signbit;
}
#endif
