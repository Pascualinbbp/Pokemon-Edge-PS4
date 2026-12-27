#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <DirectXMath.h>
#include "../camera.hpp"
#include "../spawn/cropField.hpp"

// Modo construcción (como los Sims): cámara cenital libre sobre la base y rayo del ratón hasta el suelo. Genérico: no sabe qué se construye,
// solo mueve la cámara y dice dónde apunta el ratón; lo que se coloca y si cabe lo decide la base (HomeBase / Scene).
namespace Base {
    struct BuildInput {
        float panX = 0.0f, panZ = 0.0f;   // mover la cámara (derecha / adelante respecto a su giro)
        float rotate = 0.0f;              // girar la cámara
        float zoom = 0.0f;                // acercar / alejar (rueda)
        float ndcX = 0.0f, ndcY = 0.0f;   // ratón en coordenadas de pantalla -1..1 (y hacia arriba)
        float aspect = 1.7778f;
        bool overWorld = false;           // el ratón está sobre el mundo (no sobre la paleta)
        bool place = false;               // clic izquierdo
        bool turnPiece = false;           // R: gira la pieza 90º
        int selectTool = -1;              // herramienta elegida en la paleta
    };

    struct BuildState {
        bool active = false;
        int tool = 0;                     // índice de la paleta: 0..n-1 los tipos de estación (orden de la base de datos), n = retirar, n+1 = mejorar
        float camX = Crops::Farm::X, camZ = Crops::Farm::Z, camYaw = 0.0f, camDist = 30.0f;
        float ghostX = Crops::Farm::X, ghostZ = Crops::Farm::Z, ghostYaw = 0.0f;
        float ghostHalfX = 1.0f, ghostHalfZ = 1.0f; // mitad de lo que ocupa la pieza elegida (con su giro)
        bool hasGhost = false, valid = false;
        int carry = -1;                   // mover: estación que se lleva en la mano
        int target = -1;                  // retirar / mejorar: estación que apunta el ratón
        std::string hint;
    };

    // Mueve la cámara cenital con la entrada, la coloca en 'camera' y calcula dónde cae el ratón sobre el suelo (state.ghostX/Z, hasGhost).
    inline void updateCamera(BuildState& state, Camera& camera, float dt, const BuildInput& in, float groundY) {
        state.camYaw = DirectX::XMScalarModAngle(state.camYaw + in.rotate * 1.6f * dt);
        state.camDist = (std::clamp)(state.camDist - in.zoom * 3.0f, 12.0f, 46.0f);
        const float speed = (8.0f + state.camDist * 0.45f) * dt, sy = std::sin(state.camYaw), cy = std::cos(state.camYaw);
        const float limit = Crops::Farm::HALF + 6.0f;
        state.camX = (std::clamp)(state.camX + (cy * in.panX + sy * in.panZ) * speed, Crops::Farm::X - limit, Crops::Farm::X + limit);
        state.camZ = (std::clamp)(state.camZ + (-sy * in.panX + cy * in.panZ) * speed, Crops::Farm::Z - limit, Crops::Farm::Z + limit);
        if (in.turnPiece) state.ghostYaw = DirectX::XMScalarModAngle(state.ghostYaw + 1.5707963f);

        constexpr float PITCH = 0.95f; // inclinación fija de la cámara cenital
        const float cp = std::cos(PITCH), sp = std::sin(PITCH);
        const DirectX::XMFLOAT3 at = { state.camX, groundY, state.camZ };
        const DirectX::XMFLOAT3 eye = { at.x - sy * cp * state.camDist, groundY + sp * state.camDist, at.z - cy * cp * state.camDist };
        camera.setFree(eye, at);

        // Rayo del ratón hasta el suelo.
        const float tanHalf = std::tan(Camera::FOV * 0.5f);
        const DirectX::XMFLOAT3 fwd = { at.x - eye.x, at.y - eye.y, at.z - eye.z };
        const float fl = std::sqrt(fwd.x * fwd.x + fwd.y * fwd.y + fwd.z * fwd.z);
        const DirectX::XMFLOAT3 fn = { fwd.x / fl, fwd.y / fl, fwd.z / fl };
        const DirectX::XMFLOAT3 right = { cy, 0.0f, -sy };
        const DirectX::XMFLOAT3 up = { fn.y * right.z - fn.z * right.y, fn.z * right.x - fn.x * right.z, fn.x * right.y - fn.y * right.x };
        const float kx = in.ndcX * tanHalf * in.aspect, ky = in.ndcY * tanHalf;
        const DirectX::XMFLOAT3 dir = { fn.x + right.x * kx + up.x * ky, fn.y + right.y * kx + up.y * ky, fn.z + right.z * kx + up.z * ky };
        state.hasGhost = false;
        if (in.overWorld && dir.y < -0.01f) {
            const float t = (groundY - eye.y) / dir.y;
            state.ghostX = eye.x + dir.x * t;
            state.ghostZ = eye.z + dir.z * t;
            state.hasGhost = true;
        }
    }
}
