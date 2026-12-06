#pragma once
#include <string>
#include "effectSpec.hpp"

// Habilidad (tabla ability): cada pokémon tiene una sola, de entre las que puede tener (tabla pokemon_ability). Efecto: NONE · TYPE_BOOST (potencia los ataques del tipo 'typeId'
// por 'multiplier' mientras su vida está por debajo de la fracción 'hpBelow') · WEATHER_TYPE (su tipo pasa a ser el del clima actual, columna weather.type_id).
// Levitar, volar, respirar bajo el agua o brillar NO son habilidades: son reglas booleanas de la tabla pokemon (floats, flies, breathes_water, glows) que el motor aplica igual a todos.
struct Ability {
    enum class Effect { NONE, TYPE_BOOST, WEATHER_TYPE };

    int id = -1;
    std::string name;
    std::string description;
    Effect effect = Effect::NONE;
    int typeId = -1;
    float multiplier = 1.0f;
    float hpBelow = 1.0f;
    enum class Trigger { PASSIVE, ON_ENTER, ON_CONTACT, END_TURN, ON_HIT, ON_KO, ON_STAT_DROP, ON_CRIT_TAKEN, ON_FLINCH }; // cuándo actúa en combate (ON_HIT = recibe un golpe, ON_KO = deja fuera de combate, ON_STAT_DROP = le bajan una estadística, ON_CRIT_TAKEN = recibe un crítico, ON_FLINCH = se amedrenta)
    Trigger trigger = Trigger::PASSIVE;
    int priority = 0;  // orden entre habilidades que se activan a la vez (mayor, antes)
    EffectSpec spec;   // efecto de combate

    bool weatherType() const { return effect == Effect::WEATHER_TYPE; }

    static Trigger parseTrigger(const std::string& t) {
        return t == "ON_ENTER" ? Trigger::ON_ENTER : t == "ON_CONTACT" ? Trigger::ON_CONTACT : t == "END_TURN" ? Trigger::END_TURN : t == "ON_HIT" ? Trigger::ON_HIT : t == "ON_KO" ? Trigger::ON_KO :
               t == "ON_STAT_DROP" ? Trigger::ON_STAT_DROP : t == "ON_CRIT_TAKEN" ? Trigger::ON_CRIT_TAKEN : t == "ON_FLINCH" ? Trigger::ON_FLINCH : Trigger::PASSIVE;
    }
    static Effect parse(const std::string& text) { return text == "TYPE_BOOST" ? Effect::TYPE_BOOST : text == "WEATHER_TYPE" ? Effect::WEATHER_TYPE : Effect::NONE; }
};
