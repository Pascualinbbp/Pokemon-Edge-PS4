#pragma once
#include <string>

// Dónde viven los pokémon salvajes respecto a los árboles: unos cuelgan de las ramas, otros se posan en ellas, trepan al tronco o rondan por el pie.
// Si el sitio donde nacen no tiene un árbol cerca, los que dependen de un árbol no nacen ahí (nadie cuelga del aire).
namespace PerchRules {
    enum class Kind {
        NONE,   // vive en el suelo, como siempre
        HANG,   // colgado de una rama, bajo la copa (capullos, pineco, arañas)
        REST,   // posado sobre una rama (aves, monos)
        TRUNK,  // pegado al tronco (mariquitas)
        NEARBY    // en el suelo, junto al pie de un árbol (orugas, setas, roedores del bosque)
    };

    inline Kind kindOf(const std::string& species) {
        static const char* const hang[] = { "Pineco", "Kakuna", "Metapod", "Spinarak", "Ariados" };
        static const char* const rest[] = { "Hoothoot", "Noctowl", "Spearow", "Fearow", "Pidgey", "Pidgeotto", "Murkrow", "Natu", "Aipom", "Butterfree" };
        static const char* const trunk[] = { "Ledyba", "Ledian" };
        static const char* const nearby[] = { "Caterpie", "Weedle", "Paras", "Venonat", "Sentret", "Bellsprout", "Oddish" };
        for (const char* name : hang) if (species == name) return Kind::HANG;
        for (const char* name : rest) if (species == name) return Kind::REST;
        for (const char* name : trunk) if (species == name) return Kind::TRUNK;
        for (const char* name : nearby) if (species == name) return Kind::NEARBY;
        return Kind::NONE;
    }

    // Árbol que necesita cada especie (id del nodo; 0 = cualquiera): el pineco solo cuelga de los pinos.
    inline int treeFor(const std::string& species) { return species == "Pineco" ? 8 : 0; }
}
