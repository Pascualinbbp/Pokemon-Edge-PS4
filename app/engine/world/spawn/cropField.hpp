#pragma once
#include <cmath>
#include <vector>
#include <DirectXMath.h>
#include "resourceSpawn.hpp"

// La granja (el hogar del jugador) y sus huecos de trabajo. Qué estaciones se construyen, cuántos huecos tienen y qué se siembra en ellas está en la base de datos
// (ver models/world/station.hpp y engine/world/base/homeBase.hpp); aquí solo queda la geometría del mundo plano y el hueco (Plot).
namespace Crops {
    // La granja: mundo plano aparte, lejos del archipiélago (fuera de la malla del terreno: no hay agua ni relieve, ni salen pokémon, cofres u objetos).
    // El portal del centro devuelve al inicio.
    namespace Farm {
        inline constexpr float X = 3000.0f, Z = 3000.0f; // centro (m)
        inline constexpr float HALF = 34.0f;             // radio medio de la isla
    }
    inline constexpr float STATION_X = -5.0f, STATION_Z = 0.0f; // estación de la base (desde el centro de la granja)

    // Un hueco de trabajo: una planta de una parcela, un árbol de una parcela de árboles o la mesa de una mina. Pertenece a una estación (HomeBase).
    struct Plot {
        DirectX::XMFLOAT3 position{};
        int node = -1;     // índice en Scene::nodes
        int type = -1;     // id del tipo de estación (tabla station_type)
        int station = -1;  // índice de la estación en HomeBase::stations
        int slot = 0;      // hueco dentro de la estación
        bool tree = false; // el hueco es de una parcela de árboles
        int plan = -1;     // planta designada (id del nodo, tabla plantable): los pokémon recolectores la vuelven a sembrar; -1 = nada
        bool built = false;// activo: su estación está construida y su nivel ya lo abre
        int ore = 0;       // solo en las minas: id del nodo de mineral que se saca ahora (0 = no es una mina)
        float yaw = 0.0f;  // giro de la estación
    };

    // Índice en data.nodes del nodo con ese id (-1 si la base de datos no lo tiene).
    inline int typeIndexOf(const GameData& data, int nodeId) {
        for (size_t i = 0; i < data.nodes.size(); ++i) if (data.nodes[i].id == nodeId) return static_cast<int>(i);
        return -1;
    }
}
