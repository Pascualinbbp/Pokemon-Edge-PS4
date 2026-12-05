#pragma once
#include <cmath>
#include <optional>
#include <chrono>
#include "../../engine/core/input.hpp"
#include "../../engine/core/inputBindings.hpp"
#include "../../engine/core/inputDevice.hpp"
#include "../../utils/input/gamepadState.hpp"
#include "../../utils/platform/platformIo.hpp"

// Entrada de la plataforma (PS4: mando DualShock 4 / DualSense; en el host de pruebas, SDL).
// Convierte cualquier dispositivo en un InputState y decide cuál es el dispositivo activo.
namespace InputHandler {
    namespace detail {
        using DWORD = uint32_t;
        inline DWORD nowMs() { return static_cast<DWORD>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count()); }

        // --- Teclado y ratón ---
        struct Keyboard {
            bool up = false, down = false, left = false, right = false; // mantenidas
            bool jump = false, crouch = false, sprint = false;          // eventos de un frame
            bool interact = false;                                      // F
            bool interactHeld = false;                                  // F mantenida
            bool jumpHeld = false, crouchHeld = false;                  // espacio / shift izquierdo mantenidos
            bool release = false;                                       // G
            bool modeSwitch = false;                                    // R (solo mientras se juega)
            bool inventory = false;                                     // I (solo mientras se juega)
            bool map = false;                                           // M (solo mientras se juega)
            bool pokedex = false;                                       // P (solo mientras se juega)
            bool radio = false;                                         // T (solo mientras se juega)
            bool throwBall = false;                                     // clic izquierdo
            bool aimToggle = false;                                     // clic derecho
            bool escape = false;                                        // ESC (solo mientras se juega)
            bool lockTap = false;                                       // TAB pulsado y soltado rápido
            bool tabDown = false, tabFired = false;                     // TAB mantenido
            int ballSwitch = 0;                                         // Q (-1), E (+1) o rueda del ratón
            int teamSelect = 0;                                         // teclas 1..6 (solo mientras se juega)
            DWORD tabSince = 0;
        };
        inline Keyboard keys;
        inline float mouseDX = 0.0f;
        inline float mouseDY = 0.0f;
        inline bool captured = false;

        // --- Dispositivos ---
        inline InputDevice active = InputDevice::KEYBOARD_MOUSE;
        inline std::optional<InputDevice> padType;  // tipo del mando conectado; vacío si no hay
        inline uint16_t padPrevButtons = 0;
        inline bool padPrevTriggerDown = false;     // R2 en el frame anterior (para detectar la pulsación)
        inline DWORD padLockSince = 0;              // R3 pulsado desde...
        inline bool padLockFired = false;
        inline bool devicesDirty = false;

        // Descarta lo que no debe arrastrarse entre frames o entre estados (pausa, carga...).
        inline void clearEvents() {
            mouseDX = mouseDY = 0.0f;
            keys.jump = keys.crouch = keys.sprint = keys.throwBall = keys.interact = keys.inventory = keys.map = keys.pokedex = keys.radio = keys.modeSwitch = false;
            keys.aimToggle = keys.escape = keys.lockTap = keys.release = keys.interactHeld = keys.jumpHeld = keys.crouchHeld = false;
            keys.ballSwitch = 0;
            keys.teamSelect = 0;
        }

        inline bool readPad(GamepadState& out) { return Platform::readPad(out); }

        // Al conectar un mando se pasa a él; al desconectarlo, de vuelta a teclado y ratón.
        inline void setPad(std::optional<InputDevice> type) {
            if (type == padType) return;
            padType = type;
            active = type.value_or(InputDevice::KEYBOARD_MOUSE);
            padPrevButtons = 0;
            padPrevTriggerDown = false;
        }

        inline void rescanGamepads() {
            GamepadState probe;
            setPad(Platform::readPad(probe) ? std::optional<InputDevice>(InputDevice::PLAYSTATION) : std::nullopt);
        }

        // Evita que un botón ya mantenido al empezar a jugar cuente como pulsación nueva.
        inline void primePad() {
            GamepadState pad;
            const bool ok = readPad(pad);
            padPrevButtons = ok ? pad.buttons : 0;
            padPrevTriggerDown = ok && pad.rt > InputBindings::TRIGGER_THRESHOLD;
        }
    }

    inline void init() { detail::rescanGamepads(); }

    inline void onDeviceChange() { detail::devicesDirty = true; }

    inline void refreshDevices() {
        if (!detail::devicesDirty) return;
        detail::devicesDirty = false;
        detail::rescanGamepads();
    }

    inline InputDevice activeDevice() { return detail::active; }
    inline bool hasGamepad() { return detail::padType.has_value(); }

    // Evita teclas "pegadas" al perder el foco.
    inline void resetKeys() { detail::keys = detail::Keyboard{}; }

    // En la consola no hay cursor que capturar: solo se descartan los eventos al entrar o salir del juego.
    inline void setMouseCapture(bool capture) {
        if (capture == detail::captured) return;
        detail::captured = capture;
        detail::clearEvents();
        detail::keys.tabDown = false;
        detail::padLockFired = false;
        detail::padLockSince = 0;
        if (capture) detail::primePad();
    }

    // Lee el mando conectado con las zonas muertas aplicadas. Si el mando muestra actividad, pasa a ser
    // el dispositivo activo. Si se ha perdido, vuelve a buscar. Devuelve false si no hay mando.
    inline bool readGamepad(GamepadState& pad) {
        if (!detail::padType) return false;
        if (!detail::readPad(pad)) {
            detail::rescanGamepads();
            return false;
        }

        applyDeadzone(pad.lx, pad.ly, InputBindings::STICK_DEADZONE);
        applyDeadzone(pad.rx, pad.ry, InputBindings::STICK_DEADZONE);
        if (pad.hasActivity()) detail::active = *detail::padType;
        return true;
    }

    // Estado de entrada de este frame del dispositivo activo; consume los eventos acumulados.
    inline InputState poll(float dt) {
        GamepadState pad;
        const bool padOk = readGamepad(pad);
        const bool triggerDown = padOk && pad.rt > InputBindings::TRIGGER_THRESHOLD;

        InputState input;
        if (padOk && isGamepad(detail::active)) {
            const uint16_t pressed = static_cast<uint16_t>(pad.buttons & ~detail::padPrevButtons);
            input.moveX = pad.lx;
            input.moveY = pad.ly;
            // Respuesta cuadrática: más precisión con inclinaciones pequeñas. Arriba en el stick = mirar arriba.
            input.lookX = pad.rx * std::fabs(pad.rx) * InputBindings::LOOK_SPEED * dt;
            input.lookY = -pad.ry * std::fabs(pad.ry) * InputBindings::LOOK_SPEED * dt;
            input.jump = (pressed & InputBindings::PAD_JUMP) != 0;
            input.crouch = (pressed & InputBindings::PAD_CROUCH) != 0;
            input.crouchHeld = (pad.buttons & InputBindings::PAD_CROUCH) != 0;
            input.jumpHeld = (pad.buttons & InputBindings::PAD_JUMP) != 0;
            input.release = (pressed & InputBindings::PAD_RELEASE) != 0;
            input.sprint = (pressed & InputBindings::PAD_SPRINT) != 0;
            input.pause = (pressed & InputBindings::PAD_PAUSE) != 0;
            input.interact = (pressed & InputBindings::PAD_INTERACT) != 0;
            input.interactHeld = (pad.buttons & InputBindings::PAD_INTERACT) != 0;
            input.inventory = (pressed & InputBindings::PAD_INVENTORY) != 0;
            input.map = (pressed & InputBindings::PAD_MAP) != 0;
            input.pokedex = (pressed & InputBindings::PAD_POKEDEX) != 0;
            input.radio = (pressed & InputBindings::PAD_RADIO) != 0;
            input.modeSwitch = (pressed & InputBindings::PAD_MODE) != 0;
            input.aimHold = pad.lt > InputBindings::TRIGGER_THRESHOLD;
            input.throwBall = triggerDown && !detail::padPrevTriggerDown;
            if (pressed & InputBindings::PAD_BALL_PREV) input.ballSwitch = -1;
            else if (pressed & InputBindings::PAD_BALL_NEXT) input.ballSwitch = 1;

            // R3: pulsación corta = fijar / cambiar; mantenido = soltar.
            const bool lockDown = (pad.buttons & InputBindings::PAD_LOCK) != 0;
            const detail::DWORD now = detail::nowMs();
            if (pressed & InputBindings::PAD_LOCK) {
                detail::padLockSince = now;
                detail::padLockFired = false;
            }
            if (lockDown) {
                if (!detail::padLockFired && now - detail::padLockSince >= InputBindings::LOCK_HOLD_MS) {
                    detail::padLockFired = true;
                    input.lockCancel = true;
                }
            } else if (detail::padPrevButtons & InputBindings::PAD_LOCK) {
                if (!detail::padLockFired) input.lockTap = true;
                detail::padLockFired = false;
            }
        } else {
            const detail::Keyboard& k = detail::keys;
            input.moveX = static_cast<float>(k.right) - static_cast<float>(k.left);
            input.moveY = static_cast<float>(k.up) - static_cast<float>(k.down);
            input.lookX = detail::mouseDX;
            input.lookY = detail::mouseDY;
            input.jump = k.jump;
            input.crouch = k.crouch;
            input.crouchHeld = k.crouchHeld;
            input.jumpHeld = k.jumpHeld;
            input.release = k.release;
            input.sprint = k.sprint;
            input.interact = k.interact;
            input.interactHeld = k.interactHeld;
            input.inventory = k.inventory;
            input.map = k.map;
            input.pokedex = k.pokedex;
            input.radio = k.radio;
            input.modeSwitch = k.modeSwitch;
            input.throwBall = k.throwBall;
            input.aimToggle = k.aimToggle;
            input.escape = k.escape;
            input.lockTap = k.lockTap;
            input.ballSwitch = k.ballSwitch;
            input.teamSelect = k.teamSelect;
            if (k.tabDown && !k.tabFired && detail::nowMs() - k.tabSince >= InputBindings::LOCK_HOLD_MS) {
                detail::keys.tabFired = true;
                input.lockCancel = true;
            }
        }

        if (padOk) {
            detail::padPrevButtons = pad.buttons;
            detail::padPrevTriggerDown = triggerDown;
        }
        detail::clearEvents();
        return input;
    }
}
