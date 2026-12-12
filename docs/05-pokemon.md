# Pokémon: estadísticas, niveles y movimientos

> Estadísticas base, franjas de nivel por etapa, evolución, Tyrogue y aprendizaje de movimientos.

`Documentación / El juego`

---

## Estadísticas base

Las estadísticas base dependen solo de la especie, no del nivel, la naturaleza, los IV ni los EV. El total de las seis estadísticas es fijo según la línea evolutiva:

| Línea evolutiva | Total base por etapa |
|---|---|
| Tres etapas | 320, 440, 560 |
| Dos etapas | 380, 560 |
| Sin evolución | 560 |

Los IV, EV y la naturaleza entran después, en la fórmula normal de estadísticas.

## Franjas de nivel por etapa

Cada etapa tiene un nivel tope de estadísticas (`stat_level_cap`). Por encima de ese nivel el pokémon sigue ganando experiencia, pero sus estadísticas no suben hasta que evoluciona.

| Línea | Etapa 1 | Etapa 2 | Etapa 3 |
|---|---|---|---|
| Tres etapas | hasta 16 | hasta 36 | hasta 100 |
| Dos etapas | hasta 32 | hasta 100 | - |
| Sin evolución | hasta 100 | - | - |

Todas las especies de una misma etapa evolucionan al mismo nivel (el tope de su etapa), salvo las que evolucionan por objeto o por evento.

## Pokémon salvajes

Los salvajes nacen con un nivel dentro de la franja de su etapa (`min_level` y `max_level`):

| Línea | Etapa 1 | Etapa 2 | Etapa 3 |
|---|---|---|---|
| Tres etapas | 2-16 | 17-36 | 37-70 |
| Dos etapas | 2-32 | 33-60 | - |
| Sin evolución | 10-60 | - | - |

- Las formas que se obtienen por piedra u objeto nunca aparecen salvajes: solo sus etapas anteriores.
- Las formas por evento (Magikarp con cascadas, Primeape por debilitamiento) sí aparecen salvajes en su forma evolucionada.

## Tyrogue

Tyrogue tiene tres variantes de estadísticas (tabla `pokemon_variant`). Al generarse un ejemplar se elige una al azar y se conserva toda la vida del pokémon.

| Variante | Ataque | Ataque especial | Evoluciona a |
|---|---|---|---|
| A | 45 | 85 | Hitmonlee |
| B | 85 | 45 | Hitmonchan |
| C | 65 | 65 | Hitmontop |

La evolución se decide con la condición de la tabla `evolution`: ataque especial mayor que ataque da Hitmonlee, ataque mayor que ataque especial da Hitmonchan, iguales da Hitmontop. Los tres resultados respetan la regla de totales (560) y su estadística más alta coincide con su papel: Hitmonlee, ataque especial; Hitmonchan, ataque; Hitmontop, ambos iguales.

Cualquier especie puede tener variantes: basta con filas en `pokemon_variant`. Si no tiene, usa las estadísticas de la tabla `pokemon`.

## Movimientos

Cada especie tiene una lista fija de movimientos por nivel en `pokemon_move (pokemon_id, move_id, level)`.

- Al nacer o capturarse, el pokémon conoce los movimientos de su lista con nivel igual o menor al suyo (hasta 4 equipados).
- Al subir de nivel aprende el movimiento que su lista fije para ese nivel. Si ya lleva 4, el juego pregunta si olvida uno.
- Al evolucionar aprende lo que la nueva especie tenga hasta su nivel actual.
- Las especies sin lista usan el sistema anterior (aprendizaje aleatorio por tipo).

---

Anterior: [Combate y movimientos](04-combate.md)  |  [Índice](../README.md)  |  Siguiente: [Guardado de partidas](06-guardado.md)
