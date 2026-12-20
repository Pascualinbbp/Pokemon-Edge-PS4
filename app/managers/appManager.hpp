#pragma once
#include "updateManager.hpp"
#include "databaseManager.hpp"
#include "saveManager.hpp"
#include "guiManager.hpp"
#include "../utils/core/loggerUtil.hpp"
#if defined(__ORBIS__)
#include "../utils/platform/platformIo.hpp"
#define BOOT_MARK(text) Platform::bootLog(text)
#else
#define BOOT_MARK(text) ((void)0)
#endif

class AppManager {
    public:
    void start() {
        BOOT_MARK("AppManager::start");
        UpdateManager::startIfAvailable(); // lo primero: si hay una versión nueva, la ventana solo mostrará la actualización
        BOOT_MARK("UpdateManager listo");
        DatabaseManager::init();
        BOOT_MARK("DatabaseManager listo");
        SaveManager::init();
        BOOT_MARK("SaveManager listo");

        Logger::logInfo("APP_MANAGER", "¡Bienvenido a Pokemon Edge! Ejecutando GUI...");
        GuiManager::init();
        BOOT_MARK("GuiManager::init listo");
        GuiManager::run();
        Logger::logInfo("APP_MANAGER", "Flujo de GuiManager finalizado.");
    }
};
