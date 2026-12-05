#pragma once
#include <string>
#include <vector>
#include "../../../models/gameData.hpp"
#include "../state/inventory.hpp"

// Pagar, comprobar y devolver costes en materiales (listas de MaterialCost de la base de datos). Lo usan la base, las estaciones y cualquier otro sistema con coste.
namespace CostRules {
    inline bool canPay(const GameData& data, const Inventory& inventory, const std::vector<MaterialCost>& cost) {
        for (const MaterialCost& c : cost) {
            const Item* item = data.materialItem(c.materialId);
            if (!item || inventory.count(item->id) < c.quantity) return false;
        }
        return true;
    }
    inline void pay(const GameData& data, Inventory& inventory, const std::vector<MaterialCost>& cost) {
        for (const MaterialCost& c : cost) if (const Item* item = data.materialItem(c.materialId)) inventory.add(item->id, -c.quantity);
    }
    // Devuelve una parte (por defecto la mitad) de lo pagado.
    inline void refund(const GameData& data, Inventory& inventory, const std::vector<MaterialCost>& cost, int divisor = 2) {
        for (const MaterialCost& c : cost) if (const Item* item = data.materialItem(c.materialId)) inventory.add(item->id, c.quantity / divisor);
    }
    inline std::string name(const GameData& data, int materialId) { const Item* item = data.materialItem(materialId); return item ? data.itemName(*item) : "?"; }
    inline int owned(const GameData& data, const Inventory& inventory, int materialId) { const Item* item = data.materialItem(materialId); return item ? inventory.count(item->id) : 0; }
}
