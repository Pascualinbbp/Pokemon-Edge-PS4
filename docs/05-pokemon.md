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
| Tres etapas | 1-16 | 17-36 | 37-100 |
| Dos etapas | 1-32 | 33-100 | - |
| Sin evolución | 1-100 | - | - |

- Las formas que se obtienen por piedra u objeto nunca aparecen salvajes: solo sus etapas anteriores.
- Un salvaje nunca sale por encima del tope de su etapa salvo en la última: un Torchic no puede aparecer por encima del nivel 16.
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

## Cuarta generación

Sinnoh se añade con la generación 4 (especies 422 a 486). Los iniciales son Turtwig, Chimchar y Piplup. Rotom no tiene formas separadas: su habilidad Cambio de Forma (`ROTOM_FORM`) lo adapta a su compañero en combates dobles.

| Compañero de tipo | Forma |
|---|---|
| Fuego | Horno |
| Agua | Lavadora |
| Hielo | Nevera |
| Volador | Ventilador |
| Planta | Corte |

Sin compañero adecuado conserva sus tipos propios (eléctrico y fantasma).

## Manadas y alfas

- Una parte de los salvajes sale en manada: de tres a cinco ejemplares de la misma especie, cada uno con su nivel.
- Algunas manadas tienen un alfa: más grande, con corona de estrellas rojas y del nivel máximo de su etapa.
- Si el jugador se acerca a un alfa, este ataca a su pokémon y la manada entera entra en el combate. Al alejarse lo bastante, la manada se calma.

---

Anterior: [Combate y movimientos](04-combate.md)  |  [Índice](../README.md)  |  Siguiente: [Guardado de partidas](06-guardado.md)
