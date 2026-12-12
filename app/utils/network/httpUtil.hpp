#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include "../core/fileUtil.hpp"
#include "../core/loggerUtil.hpp"
#include "../platform/platform.hpp"

#if defined(__ORBIS__)
#include <orbis/Http.h>
#include <orbis/Net.h>
#include <orbis/Ssl.h>
#include <orbis/Sysmodule.h>

// Según la versión del SDK, varias funciones de sceHttp/sceNet/sceSsl están declaradas sin parámetros ("void f();").
// Se llaman siempre a través de su dirección con la firma real, así compila igual con cualquier versión.
namespace Ps4Sdk {
    template <class R, class... A> inline R call(const void* fn, A... args) { return reinterpret_cast<R (*)(A...)>(const_cast<void*>(fn))(args...); }
    inline constexpr uint32_t MODULE_HTTP = 0x8000000Au, MODULE_SSL = 0x8000000Bu, MODULE_NET = 0x8000001Cu; // ids internos de libSceHttp, libSceSsl, libSceNet
    inline constexpr int HTTP_VERSION_1_1 = 2, METHOD_GET = 0, CONTENTLEN_EXIST = 0;
}
#define PS4_SDK(R, fn, ...) Ps4Sdk::call<R>(reinterpret_cast<const void*>(&fn), __VA_ARGS__)
#endif

// Cliente HTTP(S) mínimo. PS4: sceHttp (el sistema no trae almacén de certificados para homebrew, así que no se valida el certificado;
// el destino es siempre github.com). Host de pruebas: curl.
class HttpUtil {
    public:
    using Progress = std::function<void(uint64_t done, uint64_t total)>; // total = 0 si se desconoce

#if defined(__ORBIS__)
    // Devuelve el cuerpo de la respuesta, o "" si hay error o el estado HTTP no es 200.
    static std::string get(const std::string& url) {
        std::string body;
        Session s;
        if (!s.open(url, 10000)) return {};
        char buffer[4096];
        for (;;) {
            const int n = PS4_SDK(int, sceHttpReadData, static_cast<int>(s.request), static_cast<void*>(buffer), static_cast<unsigned int>(sizeof(buffer)));
            if (n < 0) return {};
            if (n == 0) break;
            body.append(buffer, static_cast<size_t>(n));
        }
        return body;
    }

    // Descarga a un archivo informando del avance en cada bloque. Devuelve false si falla (borra el parcial).
    static bool download(const std::string& url, const fs::path& target, const Progress& progress) {
        Session s;
        if (!s.open(url, 30000) || !FileUtil::ensureParentDirectory(target)) return false;
        std::ofstream file(target, std::ios::binary);
        if (!file) return false;
        std::unique_ptr<char[]> buffer(new char[64 * 1024]);
        uint64_t done = 0;
        if (progress) progress(0, s.length);
        for (;;) {
            const int n = PS4_SDK(int, sceHttpReadData, static_cast<int>(s.request), static_cast<void*>(buffer.get()), 64u * 1024u);
            if (n < 0) { file.close(); FileUtil::remove(target); return false; }
            if (n == 0) break;
            file.write(buffer.get(), n);
            done += static_cast<uint64_t>(n);
            if (progress) progress(done, s.length);
        }
        file.close();
        if (!file.good() || (s.length && done != s.length)) { FileUtil::remove(target); return false; }
        return true;
    }

    private:
    static int skipVerify(int, unsigned int, void* const[], int, void*) { return 1; }

    struct Context {
        int net = 0, ssl = 0, http = 0; bool ok = false;
        Context() {
            if (PS4_SDK(int, sceSysmoduleLoadModuleInternal, Ps4Sdk::MODULE_NET) < 0 || PS4_SDK(int, sceSysmoduleLoadModuleInternal, Ps4Sdk::MODULE_HTTP) < 0 ||
                PS4_SDK(int, sceSysmoduleLoadModuleInternal, Ps4Sdk::MODULE_SSL) < 0) return;
            sceNetInit();
            net = PS4_SDK(int, sceNetPoolCreate, static_cast<const char*>("pokemonEdgeNet"), 4 * 1024, 0);
            if (net < 0) return;
            ssl = PS4_SDK(int, sceSslInit, static_cast<size_t>(304 * 1024));
            if (ssl < 0) return;
            http = PS4_SDK(int, sceHttpInit, static_cast<int>(net), static_cast<int>(ssl), static_cast<size_t>(1024 * 1024));
            ok = http >= 0;
        }
    };
    static Context& context() { static Context c; return c; }

    struct Session {
        int tpl = -1, conn = -1, request = -1;
        uint64_t length = 0;
        ~Session() {
            if (request >= 0) PS4_SDK(int, sceHttpDeleteRequest, static_cast<int>(request));
            if (conn >= 0) PS4_SDK(int, sceHttpDeleteConnection, static_cast<int>(conn));
            if (tpl >= 0) PS4_SDK(int, sceHttpDeleteTemplate, static_cast<int>(tpl));
        }
        bool open(const std::string& url, int timeoutMs) {
            Context& c = context();
            if (!c.ok) return false;
            tpl = PS4_SDK(int, sceHttpCreateTemplate, static_cast<int>(c.http), static_cast<const char*>("PokemonEdge/1.0 (PLAYSTATION 4)"), Ps4Sdk::HTTP_VERSION_1_1, 1);
            if (tpl < 0) return false;
            PS4_SDK(int, sceHttpsSetSslCallback, static_cast<int>(tpl), reinterpret_cast<void*>(&skipVerify), static_cast<void*>(nullptr));
            const uint32_t us = static_cast<uint32_t>(timeoutMs) * 1000u;
            PS4_SDK(int, sceHttpSetResolveTimeOut, static_cast<int>(tpl), us); PS4_SDK(int, sceHttpSetConnectTimeOut, static_cast<int>(tpl), us);
            PS4_SDK(int, sceHttpSetSendTimeOut, static_cast<int>(tpl), us); PS4_SDK(int, sceHttpSetRecvTimeOut, static_cast<int>(tpl), us);
            PS4_SDK(int, sceHttpSetAutoRedirect, static_cast<int>(tpl), 1); // GitHub Releases redirige a su CDN
            conn = PS4_SDK(int, sceHttpCreateConnectionWithURL, static_cast<int>(tpl), static_cast<const char*>(url.c_str()), true);
            if (conn < 0) return false;
            request = PS4_SDK(int, sceHttpCreateRequestWithURL, static_cast<int>(conn), Ps4Sdk::METHOD_GET, static_cast<const char*>(url.c_str()), 0ull);
            if (request < 0) return false;
            if (PS4_SDK(int, sceHttpSendRequest, static_cast<int>(request), static_cast<const void*>(nullptr), static_cast<size_t>(0)) < 0) return false;
            int32_t status = 0;
            if (PS4_SDK(int, sceHttpGetStatusCode, static_cast<int>(request), &status) < 0 || status != 200) return false;
            int type = 0; size_t len = 0;
            if (PS4_SDK(int, sceHttpGetResponseContentLength, static_cast<int>(request), &type, &len) >= 0 && type == Ps4Sdk::CONTENTLEN_EXIST) length = len;
            return true;
        }
    };

#else
    // Host de pruebas: curl (sigue las redirecciones de GitHub).
    static std::string get(const std::string& url) {
        const std::string command = "curl -fsSL --max-time 10 \"" + url + "\"";
        FILE* pipe = popen(command.c_str(), "r");
        if (!pipe) return {};
        std::string body;
        char buffer[4096];
        size_t n;
        while ((n = std::fread(buffer, 1, sizeof(buffer), pipe)) > 0) body.append(buffer, n);
        return pclose(pipe) == 0 ? body : std::string();
    }

    static bool download(const std::string& url, const fs::path& target, const Progress& progress) {
        if (!FileUtil::ensureParentDirectory(target)) return false;
        if (progress) progress(0, 0);
        const std::string command = "curl -fsSL --max-time 300 -o \"" + target.string() + "\" \"" + url + "\"";
        if (std::system(command.c_str()) != 0) { FileUtil::remove(target); return false; }
        std::error_code ec;
        const uint64_t size = static_cast<uint64_t>(fs::file_size(target, ec));
        if (progress) progress(size, size);
        return !ec;
    }
#endif
};
