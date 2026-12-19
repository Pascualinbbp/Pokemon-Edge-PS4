// Solo PS4 (OpenOrbis): memoria del programa y primera línea del registro de arranque.
#if defined(__ORBIS__)
#include <cstddef>
#include "platformIo.hpp"

// Montón de la libc de Sony sin límite: el motor, los modelos y la base de datos cargados en memoria no caben en el montón por defecto.
extern "C" {
    unsigned int sceLibcHeapExtendedAlloc = 1;
    size_t sceLibcHeapSize = 0xFFFFFFFFFFFFFFFFUL;
    unsigned int sceLibcHeapDelayedAlloc = 0;
}

namespace {
    struct BootMark { BootMark() { Platform::bootLog("proceso iniciado"); } } g_bootMark;
}
#endif
