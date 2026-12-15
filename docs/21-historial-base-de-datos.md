# Historial de la base de datos

> Cambios de esquema y de datos por versión.

`Documentación / Datos y construcción`

---

Cada sección describe el cambio respecto a la versión anterior. Los scripts `neon_vNN.sql` se aplican en orden y no se repiten.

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

---

Anterior: [Base de datos](20-base-de-datos.md)  |  [Índice](../README.md)  |  Siguiente: [Compilación y releases](30-compilacion.md)
