#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include "../rules/baseRules.hpp"
#include "../spawn/cropField.hpp"
#include "../entities/resourceNode.hpp"

// La base del jugador: su nivel y las estaciones de trabajo (parcelas de cultivo, parcelas de árboles, mina...) con su propio nivel cada una.
// Genérico: no sabe qué estaciones existen; todo sale de GameData (tablas station_type, base_limit, ...). Las estaciones y sus huecos se crean al empezar en
// una reserva (para que los nodos de Scene nunca cambien de sitio) y se activan al construirlas desde el modo construcción.
namespace Base {
    struct Station {
        int typeId = -1;
        bool built = false;
        DirectX::XMFLOAT3 position{};
        float yaw = 0.0f;
        int level = 1;    // nivel de esta estación (independiente del de la base)
        int output = 0;   // estaciones de extracción: id del nodo que se saca ahora
        int firstSlot = 0, slotCount = 0; // sus huecos en Scene::plots
        float buildLeft = 0.0f, buildTotal = 0.0f; // segundos de obra que faltan (construcción o mejora): mientras dura, no funciona
        int upgradeTo = 0;                          // nivel al que sube cuando acaba la obra (0 = es una construcción nueva)
        bool working() const { return built && buildLeft <= 0.0f; }
    };

    class HomeBase {
        public:
        int level = 0; // nivel de la base: sube desde la estación de la base. Empieza en 0 (sin nada construido)
        std::vector<Station> stations;

        // Crea la reserva de estaciones y sus huecos (y los nodos vacíos de cada hueco al final de 'nodes').
        void createPool(const GameData& data, std::vector<ResourceNode>& nodes, std::vector<Crops::Plot>& plots) {
            stations.clear();
            for (const StationType& type : data.stations) {
                const int count = BaseRules::maxLimit(data, type.id);
                if (type.role == StationType::Role::INCUBATOR) { // sin huecos de cultivo: solo la pieza
                    for (int n = 0; n < count; ++n) { Station station; station.typeId = type.id; station.firstSlot = static_cast<int>(plots.size()); station.slotCount = 0; stations.push_back(station); }
                    continue;
                }
                int nodeId = type.role == StationType::Role::MINE && !type.outputs.empty() ? type.outputs.front().nodeId : -1;
                if (nodeId < 0) for (const Plantable& p : data.plantables) if (p.stationTypeId == type.id) { nodeId = p.nodeId; break; }
                const int typeIndex = Crops::typeIndexOf(data, nodeId);
                if (typeIndex < 0) continue; // la base de datos aún no tiene nada para esta estación
                const ResourceNodeType& nodeType = data.nodes[static_cast<size_t>(typeIndex)];
                for (int n = 0; n < count; ++n) {
                    Station station;
                    station.typeId = type.id;
                    station.firstSlot = static_cast<int>(plots.size());
                    station.slotCount = type.maxSlots();
                    for (int k = 0; k < station.slotCount; ++k) {
                        const DirectX::XMFLOAT3 away = { Crops::Farm::X, Physics::World::START_HEIGHT, Crops::Farm::Z };
                        nodes.emplace_back(typeIndex, nodeType.id, nodeType.hits, type.plants(), type.plants() ? static_cast<float>(nodeType.growSeconds) : static_cast<float>(nodeType.regrowSeconds), type.plants() ? 0.0f : 1.0f,
                                           away, 0.0f, type.plants() ? true : nodeType.waterable, type.plants());
                        if (type.plants()) nodes.back().makePlot(type.role == StationType::Role::TREE); else nodes.back().makeMineSlot();
                        Crops::Plot plot;
                        plot.position = away;
                        plot.node = static_cast<int>(nodes.size()) - 1;
                        plot.type = type.id;
                        plot.station = static_cast<int>(stations.size());
                        plot.slot = k;
                        plot.tree = type.role == StationType::Role::TREE;
                        plots.push_back(plot);
                    }
                    stations.push_back(station);
                }
            }
        }

        int builtCount(int typeId) const { int n = 0; for (const Station& s : stations) if (s.built && s.typeId == typeId) ++n; return n; }
        int freeStation(int typeId) const { for (size_t i = 0; i < stations.size(); ++i) if (!stations[i].built && stations[i].typeId == typeId) return static_cast<int>(i); return -1; }
        // Cuántas puede haber a este nivel de la base, y si queda cupo (hay hueco en la reserva y el nivel de la base lo permite).
        int cap(const GameData& data, int typeId) const { return (std::min)(BaseRules::limit(data, level, typeId), reserve(typeId)); }
        bool hasRoom(const GameData& data, int typeId) const { return builtCount(typeId) < cap(data, typeId) && freeStation(typeId) >= 0; }
        int reserve(int typeId) const { int n = 0; for (const Station& s : stations) if (s.typeId == typeId) ++n; return n; }

        // Pone una estación y activa sus huecos. 'index' es una libre de la reserva.
        void place(const GameData& data, const Physics::World& world, std::vector<ResourceNode>& nodes, std::vector<Crops::Plot>& plots, int index, float x, float z, float yaw, int stationLevel = 1, int output = 0) {
            Station& st = stations[static_cast<size_t>(index)];
            const StationType* type = data.station(st.typeId);
            if (!type) return;
            st.built = true;
            st.yaw = yaw;
            st.level = (std::clamp)(stationLevel, 1, (std::max)(1, type->maxLevel()));
            st.position = { x, ResourceSpawn::seat(world, x, z, type->size * 0.5f), z };
            const std::vector<int> allowed = BaseRules::outputs(*type, st.level);
            st.output = std::find(allowed.begin(), allowed.end(), output) != allowed.end() ? output : (allowed.empty() ? 0 : allowed.front());
            apply(data, nodes, plots, index);
        }

        // Cambia de sitio y de giro una estación ya construida (nivel, salida y lo plantado se conservan).
        void move(const GameData& data, const Physics::World& world, std::vector<ResourceNode>& nodes, std::vector<Crops::Plot>& plots, int index, float x, float z, float yaw) {
            Station& st = stations[static_cast<size_t>(index)];
            const StationType* type = data.station(st.typeId);
            if (!type || !st.built) return;
            st.yaw = yaw;
            st.position = { x, ResourceSpawn::seat(world, x, z, type->size * 0.5f), z };
            apply(data, nodes, plots, index);
        }

        void remove(const GameData& data, std::vector<ResourceNode>& nodes, std::vector<Crops::Plot>& plots, int index) {
            stations[static_cast<size_t>(index)].built = false;
            apply(data, nodes, plots, index);
        }

        bool upgrade(const GameData& data, std::vector<ResourceNode>& nodes, std::vector<Crops::Plot>& plots, int index) {
            Station& st = stations[static_cast<size_t>(index)];
            const StationType* type = data.station(st.typeId);
            if (!type || !st.built || !BaseRules::canUpgradeStation(*type, st.level)) return false;
            ++st.level;
            apply(data, nodes, plots, index);
            return true;
        }
        // Empieza la obra de subir de nivel: la estación deja de funcionar hasta que los constructores la acaben.
        bool beginUpgrade(const GameData& data, std::vector<ResourceNode>& nodes, std::vector<Crops::Plot>& plots, int index, float seconds) {
            Station& st = stations[static_cast<size_t>(index)];
            const StationType* type = data.station(st.typeId);
            if (!type || !st.built || st.buildLeft > 0.0f || !BaseRules::canUpgradeStation(*type, st.level)) return false;
            st.upgradeTo = st.level + 1;
            st.buildLeft = st.buildTotal = seconds;
            apply(data, nodes, plots, index);
            return true;
        }
        // Avanza la obra; al terminar aplica el nivel nuevo. Devuelve true cuando acaba.
        bool progress(const GameData& data, std::vector<ResourceNode>& nodes, std::vector<Crops::Plot>& plots, int index, float work) {
            Station& st = stations[static_cast<size_t>(index)];
            if (!st.built || st.buildLeft <= 0.0f) return false;
            st.buildLeft -= work;
            if (st.buildLeft > 0.0f) return false;
            st.buildLeft = 0.0f;
            if (st.upgradeTo > st.level) st.level = st.upgradeTo;
            st.upgradeTo = 0;
            apply(data, nodes, plots, index);
            return true;
        }

        // Cambia lo que saca una estación de extracción (solo entre lo que su nivel permite).
        bool setOutput(const GameData& data, std::vector<ResourceNode>& nodes, std::vector<Crops::Plot>& plots, int index, int nodeId) {
            Station& st = stations[static_cast<size_t>(index)];
            const StationType* type = data.station(st.typeId);
            if (!type || !st.built || type->role != StationType::Role::MINE || !BaseRules::outputAllowed(*type, st.level, nodeId) || st.output == nodeId) return false;
            st.output = nodeId;
            apply(data, nodes, plots, index);
            return true;
        }

        // Coloca los huecos de la estación según su posición, giro y nivel: activa los que el nivel abre, desactiva todos si ya no está construida.
        void apply(const GameData& data, std::vector<ResourceNode>& nodes, std::vector<Crops::Plot>& plots, int index) const {
            const Station& st = stations[static_cast<size_t>(index)];
            const StationType* type = data.station(st.typeId);
            if (!type) return;
            const int open = st.working() ? (std::min)(st.slotCount, BaseRules::slots(*type, st.level)) : 0;
            const float sy = std::sin(st.yaw), cy = std::cos(st.yaw);
            for (int k = 0; k < st.slotCount; ++k) {
                Crops::Plot& plot = plots[static_cast<size_t>(st.firstSlot + k)];
                ResourceNode& node = nodes[static_cast<size_t>(plot.node)];
                float ox = 0.0f, oz = 0.0f;
                BaseRules::slotOffset(*type, k, ox, oz);
                plot.position = { st.position.x + cy * ox + sy * oz, st.position.y, st.position.z - sy * ox + cy * oz };
                plot.yaw = st.yaw;
                if (k >= open) { // cerrado
                    if (plot.built) { if (type->plants()) node.clearPlot(); else node.deactivateMine(); }
                    plot.built = false;
                    plot.plan = -1;
                    plot.ore = 0;
                    continue;
                }
                if (type->plants()) {
                    node.placeAt(plot.position, st.yaw);
                } else {
                    const int typeIndex = Crops::typeIndexOf(data, st.output);
                    if (typeIndex < 0) continue;
                    const ResourceNodeType& ore = data.nodes[static_cast<size_t>(typeIndex)];
                    if (!plot.built || plot.ore != st.output) node.retypeMine(typeIndex, ore.id, ore.hits, static_cast<float>(ore.regrowSeconds));
                    node.activateMine(plot.position, st.yaw);
                    plot.ore = st.output;
                }
                plot.built = true;
            }
        }
    };
}
