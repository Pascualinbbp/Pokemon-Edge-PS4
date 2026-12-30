#pragma once
#include <algorithm>
#include <string>
#include <vector>
#include "effectSpec.hpp"

// Clase de movimiento (tabla move_class): físico, especial o de estado. Una clase tiene muchos movimientos (1:n).
struct MoveClass {
    enum class Kind { PHYSICAL, SPECIAL, STATUS };
    int id = -1;
    std::string name;
    Kind kind = Kind::PHYSICAL;
    static Kind parse(const std::string& name) { return name == "Especial" ? Kind::SPECIAL : name == "Estado" ? Kind::STATUS : Kind::PHYSICAL; }
};

// Etiqueta de movimiento (tabla move_tag): contacto, puño, suelo, prioridad... Un movimiento tiene varias y una etiqueta está en varios (n:m).
struct MoveTag {
    int id = -1;
    std::string name;
    int priority = 0; // las etiquetas de prioridad suman aquí su nivel
};

// Movimiento (tabla move).
struct Move {
    int id = -1;
    std::string name;
    std::string description;
    int synergyType = 0;   // tipo que debe tener el compañero (0 = el del propio movimiento)
    std::string synergy;   // sinergia (+): '' = ninguna; 'POWER' = ×1.5 de daño y 'CHANCE' = ×3 de probabilidad del efecto secundario, si el compañero (dobles) comparte el tipo del movimiento
    int typeId = -1;
    int classId = -1;
    MoveClass::Kind kind = MoveClass::Kind::PHYSICAL;
    int pp = 10;
    int power = 0;     // 0 = no hace daño
    int accuracy = 0;  // 0 = no falla nunca
    EffectSpec effect;
    std::vector<int> tags;         // id de move_tag
    std::vector<std::string> tagNames;
    int priority = 0;              // suma de las etiquetas de prioridad
    // Alcance (etiquetas del movimiento): NORMAL = un rival (o él mismo si es propio), ALL_OTHERS = todos los demás del campo ("Todos los demás"), FOES = los dos rivales ("Ambos rivales"), ANY = el que se elija, aliado o él mismo incluidos ("Cualquier objetivo").
    enum class Scope { NORMAL, ALL_OTHERS, FOES, ANY };
    Scope scope = Scope::NORMAL;
    bool charges = false;          // etiqueta "Carga": un turno carga y el siguiente golpea
    bool contact = false;          // etiqueta "Contacto"

    bool damaging() const { return kind != MoveClass::Kind::STATUS && power > 0; }
};
