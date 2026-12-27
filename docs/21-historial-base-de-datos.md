# Historial de la base de datos

> Cambios de esquema y de datos por versión.

`Documentación / Datos y construcción`

---

Cada sección describe el cambio respecto a la versión anterior. Los scripts `neon_vNN.sql` se aplican en orden y no se repiten.

## Cambios v87

- Revisión completa: no hay filas duplicadas en ninguna tabla (se comprobó ignorando el id y por significado) ni filas huérfanas.
- `pokemon_condition` tenía filas sin clave: ahora tiene un índice único por pokémon, tipo y clima.
- Índices en las columnas de unión más consultadas: `pokemon_move.move_id`, `pokemon_ability.ability_id`, `pokemon_habitat.habitat_id`, `evolution.from_id` y `to_id`, `pokemon.generation_id` y `pokemon.rarity_id`.

## Cambios v86

- Generaciones 6 a 9 (Kalos, Alola, Galar y Paldea): 267 especies nuevas (ids 623 a 1006; Gimmighoul es el 999 y Gholdengo el 1000) y 12 iniciales nuevos.
- Formas regionales como especies propias (ids 882 a 944, nombre "Base de Región"): cada línea evolutiva regional evoluciona solo dentro de su región.
- Megaevoluciones: `pokemon_form` admite la selección `MEGA` y tiene la columna `ability_id`; hay 82 especies con mega. La suma de estadísticas no cambia: se reparte hacia el ataque físico o el especial.
- Objetos equipables nuevos: Piedra de megaevolución (id 48, efecto `HOLD_MEGA_STONE`) y 19 teracristales (ids 49 a 67, efecto `HOLD_TERA` con el tipo en `amount`). Salen en los cofres de nivel 3 y 4.
- Ajustes nuevos: `egg.incubator_seconds_per_rarity`, `starter.npc_pick_min_seconds`, `starter.npc_pick_max_seconds` y `mega.min_friendship`. Eliminados los ajustes sin uso `egg.meters_per_rarity`, `starter.npc_pick_interval_seconds` y `starter.npc_first_pick_seconds`.

## Cambios v85

- Riolu se suma a Pichu y Eevee en `starter_fallback`: la máquina de iniciales ofrece los tres cuando ya no queda ninguno.
- Huevos pokémon: categoría `Huevos` (id 12), seis efectos `EGG` (ids 201 a 206, con la rareza en `amount`) y seis objetos (ids 42 a 47). Salen en los cofres (tabla `reward`) y el ajuste `egg.meters_per_rarity` fija los metros por rareza.

## Cambios v84

Este script reúne lo que faltaba de v80 y v81 en bases que no los tenían.

- Cuarta generación (Sinnoh): especies 422 a 486 con evoluciones, habilidades, hábitats y movimientos. Darkrai y Cresselia quedan como casi legendarios usables.
- Evoluciones de Hoenn (ids 158 a 221), que faltaban: sin ellas cada especie de Hoenn contaba como de una sola etapa y salía entre los niveles 1 y 100. Hábitats y condiciones de Hoenn completados.
- Iniciales: se marcan Treecko, Torchic, Mudkip, Turtwig, Chimchar y Piplup. En total son 15.
- Basculegion evoluciona como Primeape (al debilitarse). Musharna, Whimsicott, Eelektross y Chandelure evolucionan por nivel.
- Las estadísticas base se recalculan por etapa de la cadena (320, 380, 440, 560) y todos los legendarios de todas las generaciones suman 680.
- Las formas que solo se consiguen con objeto o intercambio no tienen hábitats ni condiciones. Las que evolucionan por nivel o por suceso heredan los de la etapa anterior.
- Nueva tabla `pokemon_form` (sustituye a `pokemon_variant`) con las formas de Tyrogue y de Rotom.
- Eliminadas las tablas `learn_tag`, `move_learn_tag` y `pokemon_learn_tag` y las columnas `move.learn_weight`, `pokemon.min_level`, `pokemon.max_level` y `pokemon.stat_level_cap`: el motor ya no las leía.

## Cambios v83

- Quinta generación (Teselia): especies 487 a 622 (generación 5 en la tabla `generation`), con evoluciones, habilidades, hábitats, condiciones y movimientos por nivel. Los iniciales son Snivy, Tepig y Oshawott. Requiere v76 a v81 aplicadas.
- Todas las especies no legendarias suman 320, 380, 440 o 560 según su etapa; los legendarios, 680.
- Nuevo método de evolución `TRADE` (intercambio) en la tabla `evolution`. Lo usan Karrablast y Shelmet; el intercambio aún no existe en el juego, así que sus formas evolucionadas no se consiguen todavía y no aparecen salvajes.

## Cambios v81

- Los legendarios (rareza Legendario) suman 680 de estadísticas base.
- Darkrai y Cresselia pasan a rareza Excepcional: salen solos, de noche y en un único hábitat cada uno (caverna profunda y campo de flores), con muy poca probabilidad.
- Las franjas de nivel salvaje las calcula ahora el motor por etapa evolutiva para todas las especies; las columnas `min_level`, `max_level` y `stat_level_cap` quedan como referencia.

## Cambios v80

- Nueva generación 4 (Sinnoh) con las especies 422 a 486, con sus evoluciones, hábitats, habilidades, condiciones y movimientos.
- Iniciales: se marcan Turtwig, Chimchar y Piplup.
- Nuevo efecto `ROTOM_FORM` y habilidad `Cambio de Forma` (id 65) para Rotom.
- Franjas de aparición salvaje de todas las especies: sin evolución 1-100; dos etapas 1-32 y 33-100; tres etapas 1-16, 17-36 y 37-100.
- El script comprueba al final los totales de estadísticas, movimientos, habilidades, hábitats y niveles.

## Cambios v79

- Nueva columna `pokemon.stat_level_cap`: nivel hasta el que suben las estadísticas en cada etapa (16/36/100, 32/100 o 100).
- Franjas de aparición salvaje `min_level` y `max_level` por etapa. Las formas por piedra se eliminan de `pokemon_habitat`, `pokemon_condition` y `pokemon_ecotone`.
- Los niveles de evolución por nivel pasan a ser el tope de su etapa.
- Nueva tabla `pokemon_variant (pokemon_id, variant, hp, attack, sp_attack, defense, sp_defense, speed)` para variantes de estadísticas por ejemplar (Tyrogue). Totales comprobados al aplicar el script.
- Nueva columna `evolution.condition` (reglas por estadísticas: Tyrogue a Hitmonlee, Hitmonchan o Hitmontop).
- Nueva tabla `pokemon_move (pokemon_id, move_id, level)`: movimientos por nivel de cada especie.
- Madera única: el material 1 pasa a llamarse `Madera` y se eliminan los materiales de madera por especie. `resource_node.material_id` apunta siempre a Madera y cada árbol da su propia cantidad.
- Nueva columna `plantable.min_level`: nivel de parcela necesario para plantar cada árbol.
- Los totales finales y las reglas de Hitmon se comprueban con aserciones al final del script.

### Cambios v76
- Una sola habilidad por pokémon: `pokemon_ability` (pokemon_id, ability_id) lista las posibles; `pokemon.ability_id` y `pokemon.passive_id` ya no existen.
- Reglas del motor por especie (iguales para todos): `pokemon.floats`, `flies`, `breathes_water`, `glows`, `swims` (0/1).
- `weather.type_id`: tipo que adopta un pokémon con una habilidad de efecto `WEATHER_TYPE` (Castform, habilidad Pronóstico).
- Estadísticas base: 320/440/560 (3 fases), 380/560 (2 fases), 560 (sin evolución).
- Eliminada `station_build_cost` (sin uso).

### Cambios v78
- `pokemon.skates` (patina sobre el agua: Surskit) y `pokemon.glides` (planea: Gligar, Gliscor); Masquerain vuela, Mantine no.
- Etiqueta de movimiento `Carga` (id 12): Rayo Solar carga un turno y golpea en el siguiente (sin carga con sol).
- Whismur, Loudred y Exploud: hada/sonido. Sin arbustos de bayas en cuevas. Estadísticas por fase renormalizadas y comprobadas (320/380/440/560).

### Cambios v88
- Nueva tabla `item_gift`: el regalo por compra lo tenía 1 objeto de 67 y ocupaba dos columnas en `item`.
- Eliminadas `ability.priority` (valía 0 en todas las filas) y `dex_milestone.species_id` (vacía).
- Carga de especies sin búsquedas lineales: cada fila de hábitats, movimientos, habilidades y evoluciones se asigna a su especie directamente.

### Cambios v89
- Las formas regionales ya no llevan "de Región" en el nombre y desaparece la restricción de nombre único de `pokemon`.
- `floats` a 0 en Klink, Klang, Klinklang, Solosis, Duosion, Reuniclus, Golett y Sinistea.
- Eliminados los hábitats con fuego en frío, hielo en calor y agua en terreno seco.
- Megapiedra y teracristales con precio de compra.

---

Anterior: [Base de datos](20-base-de-datos.md)  |  [Índice](../README.md)  |  Siguiente: [Compilación y releases](30-compilacion.md)
