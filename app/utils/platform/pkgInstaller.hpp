#pragma once
// Instalación de un .pkg local con el instalador del propio sistema de la PS4 (BGFT): la consola muestra la instalación en sus
// Notificaciones y Descargas, y GoldHEN deja instalar paquetes sin firma oficial. Es el mismo método que usan los instaladores de
// paquetes caseros. Solo existe en PS4; en cualquier otro destino no hay nada que instalar.
#if defined(__ORBIS__)
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <orbis/libkernel.h>
#include <orbis/UserService.h>
#include <orbis/_types/bgft.h>

class PkgInstaller {
    public:
    // Registra el paquete en el instalador del sistema y lo arranca. Devuelve false y deja el motivo en 'error' si algo falla.
    static bool install(const std::string& path, std::string& error) {
        std::string contentId = readContentId(path);
        if (contentId.empty()) { error = "El paquete descargado no es válido."; return false; }

        Api api;
        if (!api.load(error)) return false;

        OrbisBgftInitParams init;
        std::memset(&init, 0, sizeof(init));
        init.heapSize = 1024 * 1024;
        init.heap = std::calloc(1, init.heapSize);
        if (!init.heap) { error = "Sin memoria para el instalador."; return false; }
        const int initResult = api.init(&init);
        if (initResult != 0 && static_cast<unsigned>(initResult) != ALREADY_INITIALIZED) {
            error = "El instalador del sistema no arranca (" + hex(initResult) + ").";
            std::free(init.heap);
            return false; // el montón de un instalador que no arrancó no lo usa nadie
        }

        int userId = 0;
        sceUserServiceGetForegroundUser(&userId);
        const std::string url = path.rfind("/data/", 0) == 0 ? "/user" + path : path; // el servicio del sistema ve /data como /user/data

        OrbisBgftDownloadParamEx param;
        std::memset(&param, 0, sizeof(param));
        param.params.userId = userId;
        param.params.entitlementType = 5;
        param.params.id = contentId.c_str();
        param.params.contentUrl = url.c_str();
        param.params.contentName = contentId.c_str();
        param.params.iconPath = "";
        param.params.playgoScenarioId = "0";
        param.params.option = ORBIS_BGFT_TASK_OPT_FORCE_UPDATE;
        param.slot = 0;

        int task = -1;
        const int registered = api.registerTask(&param, &task);
        if (registered != 0) {
            error = static_cast<unsigned>(registered) == SAME_APPLICATION_ALREADY_INSTALLED ? "Esta versión ya está instalada."
                                                                                             : "El sistema rechazó el paquete (" + hex(registered) + ").";
            return false;
        }
        const int started = api.start(task);
        if (started != 0) { error = "El sistema no pudo iniciar la instalación (" + hex(started) + ")."; return false; }
        return true;
    }

    private:
    static constexpr unsigned ALREADY_INITIALIZED = 0x80990001u, SAME_APPLICATION_ALREADY_INSTALLED = 0x80990088u;

    static std::string hex(int value) {
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "0x%08X", static_cast<unsigned>(value));
        return buffer;
    }

    // El Content ID del paquete está en su cabecera (desplazamiento 0x40, 36 caracteres).
    static std::string readContentId(const std::string& path) {
        std::FILE* file = std::fopen(path.c_str(), "rb");
        if (!file) return {};
        unsigned char header[0x64] = {};
        const size_t got = std::fread(header, 1, sizeof(header), file);
        std::fclose(file);
        if (got < sizeof(header) || header[0] != 0x7F || header[1] != 'C' || header[2] != 'N' || header[3] != 'T') return {};
        std::string id(reinterpret_cast<const char*>(header + 0x40), 36);
        const size_t end = id.find('\0');
        return end == std::string::npos ? id : id.substr(0, end);
    }

    // libSceBgft no se enlaza: se carga en el momento y se buscan sus funciones por nombre.
    struct Api {
        int (*init)(OrbisBgftInitParams*) = nullptr;
        int (*registerTask)(OrbisBgftDownloadParamEx*, int*) = nullptr;
        int (*start)(int) = nullptr;

        bool load(std::string& error) {
            const int32_t module = static_cast<int32_t>(sceKernelLoadStartModule("/system/common/lib/libSceBgft.sprx", 0, nullptr, 0, nullptr, nullptr));
            if (module < 0) { error = "No se pudo cargar el instalador del sistema."; return false; }
            init = reinterpret_cast<int (*)(OrbisBgftInitParams*)>(find(module, { "sceBgftServiceIntInit", "sceBgftServiceInit", "sceBgftInitialize" }));
            registerTask = reinterpret_cast<int (*)(OrbisBgftDownloadParamEx*, int*)>(find(module, { "sceBgftServiceIntDownloadRegisterTaskByStorageEx", "sceBgftDownloadRegisterTaskByStorageEx" }));
            start = reinterpret_cast<int (*)(int)>(find(module, { "sceBgftServiceDownloadStartTask", "sceBgftDownloadStartTask" }));
            if (!init || !registerTask || !start) { error = "El instalador del sistema no tiene las funciones esperadas."; return false; }
            return true;
        }

        private:
        static void* find(int32_t module, std::initializer_list<const char*> names) {
            for (const char* name : names) {
                void* address = nullptr;
                if (sceKernelDlsym(module, name, &address) == 0 && address) return address;
            }
            return nullptr;
        }
    };
};
#else
#include <string>
// Fuera de la PS4 no hay instalador del sistema.
struct PkgInstaller {
    static bool install(const std::string&, std::string& error) { error = "Instalación no disponible fuera de la PS4."; return false; }
};
#endif
