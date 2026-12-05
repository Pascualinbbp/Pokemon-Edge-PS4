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
            const int n = sceHttpReadData(s.request, buffer, sizeof(buffer));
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
            const int n = sceHttpReadData(s.request, buffer.get(), 64 * 1024);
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
            if (sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_NET) < 0 || sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_HTTP) < 0 ||
                sceSysmoduleLoadModuleInternal(ORBIS_SYSMODULE_INTERNAL_SSL) < 0) return;
            sceNetInit();
            net = sceNetPoolCreate("pokemonEdgeNet", 4 * 1024, 0);
            if (net < 0) return;
            ssl = sceSslInit(304 * 1024);
            if (ssl < 0) return;
            http = sceHttpInit(net, ssl, 1024 * 1024);
            ok = http >= 0;
        }
    };
    static Context& context() { static Context c; return c; }

    struct Session {
        int tpl = -1, conn = -1, request = -1;
        uint64_t length = 0;
        ~Session() {
            if (request >= 0) sceHttpDeleteRequest(request);
            if (conn >= 0) sceHttpDeleteConnection(conn);
            if (tpl >= 0) sceHttpDeleteTemplate(tpl);
        }
        bool open(const std::string& url, int timeoutMs) {
            Context& c = context();
            if (!c.ok) return false;
            tpl = sceHttpCreateTemplate(c.http, "PokemonEdge/1.0 (PLAYSTATION 4)", ORBIS_HTTP_VERSION_1_1, 1);
            if (tpl < 0) return false;
            sceHttpsSetSslCallback(tpl, skipVerify, nullptr);
            const uint32_t us = static_cast<uint32_t>(timeoutMs) * 1000u;
            sceHttpSetResolveTimeOut(tpl, us); sceHttpSetConnectTimeOut(tpl, us); sceHttpSetSendTimeOut(tpl, us); sceHttpSetRecvTimeOut(tpl, us);
            sceHttpSetAutoRedirect(tpl, 1); // GitHub Releases redirige a su CDN
            conn = sceHttpCreateConnectionWithURL(tpl, url.c_str(), 1);
            if (conn < 0) return false;
            request = sceHttpCreateRequestWithURL(conn, ORBIS_METHOD_GET, url.c_str(), 0);
            if (request < 0) return false;
            if (sceHttpSendRequest(request, nullptr, 0) < 0) return false;
            int32_t status = 0;
            if (sceHttpGetStatusCode(request, &status) < 0 || status != 200) return false;
            int type = 0; uint64_t len = 0;
            if (sceHttpGetResponseContentLength(request, &type, &len) >= 0 && type == ORBIS_HTTP_CONTENTLEN_EXIST) length = len;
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
