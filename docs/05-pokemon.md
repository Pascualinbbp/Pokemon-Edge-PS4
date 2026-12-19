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

Las franjas las calcula el propio motor al cargar la base de datos (`PokemonSpeciesDao::assignStages`) a partir de las cadenas de evolución, igual para todas las especies; los valores de `min_level`, `max_level` y `stat_level_cap` de la base no mandan. Cada etapa tiene un nivel tope de estadísticas. Por encima de ese nivel el pokémon sigue ganando experiencia, pero sus estadísticas no suben hasta que evoluciona.

| Línea | Etapa 1 | Etapa 2 | Etapa 3 |
|---|---|---|---|
| Tres etapas | 1-16 | 17-36 | 37-100 |
| Dos etapas | 1-32 | 33-100 | - |
| Sin evolución | 1-100 | - | - |

- Las formas que se obtienen por piedra u objeto nunca aparecen salvajes: solo sus etapas anteriores.
- Un salvaje nunca sale por encima del tope de su etapa salvo en la última: un Torchic no puede aparecer por encima del nivel 16.
- Las formas por evento (Magikarp con cascadas, Primeape por debilitamiento) sí aparecen salvajes en su forma evolucionada.
- Los pokémon que entrena un entrenador y los alfas también respetan la franja: el entrenador solo usa especies cuya etapa admite su nivel, y el alfa de una manada se adapta al nivel de la manada. Solo es la forma evolucionada si ese nivel cae en la franja de la forma (o si evoluciona por un suceso del mundo).

## Tyrogue

Tyrogue tiene tres variantes de estadísticas (tabla `pokemon_form`, selección `RANDOM`). Al generarse un ejemplar se elige una al azar y se conserva toda la vida del pokémon.

| Variante | Ataque | Ataque especial | Evoluciona a |
|---|---|---|---|
| A | 45 | 85 | Hitmonlee |
| B | 85 | 45 | Hitmonchan |
| C | 65 | 65 | Hitmontop |

La evolución se decide con la condición de la tabla `evolution`: ataque especial mayor que ataque da Hitmonlee, ataque mayor que ataque especial da Hitmonchan, iguales da Hitmontop. Los tres resultados respetan la regla de totales (560) y su estadística más alta coincide con su papel: Hitmonlee, ataque especial; Hitmonchan, ataque; Hitmontop, ambos iguales.

Cualquier especie puede tener formas: basta con filas en `pokemon_form`. Con `selection = 'RANDOM'` traen estadísticas propias; con `selection = 'PARTNER'` indican el tipo del compañero que la activa y los tipos de la forma (así funciona Rotom: Horno con fuego, Lavado con agua, Frío con hielo, Ventilador con volador y Corte con planta). Si no tiene, usa las estadísticas de la tabla `pokemon`.

## Movimientos

Cada especie tiene una lista fija de movimientos por nivel en `pokemon_move (pokemon_id, move_id, level)`.

- Al nacer o capturarse, el pokémon conoce los movimientos de su lista con nivel igual o menor al suyo (hasta 4 equipados).
- Al subir de nivel aprende el movimiento que su lista fije para ese nivel. Si ya lleva 4, el juego pregunta si olvida uno.
- Al evolucionar aprende lo que la nueva especie tenga hasta su nivel actual.
- Las especies sin lista usan el sistema anterior (aprendizaje aleatorio por tipo).

## Generaciones 6 a 9

Kalos, Alola, Galar y Paldea se añaden con las especies 623 a 1006 (Gimmighoul es el 999 y Gholdengo el 1000). Los iniciales son tres por generación: Chespin, Fennekin y Froakie; Rowlet, Litten y Popplio; Grookey, Scorbunny y Sobble; Sprigatito, Fuecoco y Quaxly. Los legendarios siguen la regla de los legendarios (680 de estadísticas, solo se combaten en la estatua).

## Formas regionales

Son especies propias (ids 882 a 944) llamadas "Base de Región", con tipos, habilidades y estadísticas distintos. Empiezan siempre en la primera etapa de su línea y evolucionan solo a la forma de su misma región; el pokémon original sigue su línea.

## Megaevolución y teracristalización

Son mecánicas de combate, no del mundo. Una vez por combate el jugador puede megaevolucionar a un pokémon y teracristalizar a otro (o al mismo).

- **Megaevolución:** el pokémon debe llevar la Piedra de megaevolución, poder megaevolucionar (tiene fila `MEGA` en `pokemon_form`) y tener una amistad igual o superior a `mega.min_friendship` (160 por defecto). La piedra es una sola y solo se puede equipar a quien puede megaevolucionar. Cambia tipos y/o habilidad y reparte las estadísticas hacia el ataque físico o el especial sin cambiar su suma. En el menú de movimientos aparece el botón MEGA; se marca y se aplica con el movimiento que se elija.
- **Teracristalización:** el pokémon debe llevar un teracristal. Pasa a ser solo del tipo del cristal hasta el final del combate. Botón TERA en el mismo menú.
- **Amistad:** empieza en 70; sube 1 con la experiencia de cada combate y 3 al subir de nivel (máximo 255) y se guarda con el pokémon.

## Quinta generación

Si ya no quedan iniciales, la máquina del inicio abre un compartimento con los alternativos de la tabla `starter_fallback`: Pichu, Eevee y Riolu.

Teselia se añade con la generación 5 (especies 487 a 622). Los iniciales son Snivy, Tepig y Oshawott. Los legendarios (Tornadus, Thundurus, Landorus, Enamorus, Reshiram, Zekrom, Kyurem y Genesect) siguen la regla de los legendarios: solo se combaten en la estatua. Karrablast y Shelmet evolucionan por intercambio (método `TRADE`), que todavía no está disponible.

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

- Una parte de los salvajes sale en manada: de tres a cinco ejemplares de la misma especie, con niveles parecidos (entre 2 por debajo y 1 por encima del líder).
- Algunas manadas tienen un alfa: más grande, con corona de estrellas rojas y el nivel más alto del grupo; el resto queda 1 o 2 niveles por debajo. Una manada puede no tener alfa, y un alfa puede aparecer solo.
- A veces el alfa es la forma evolucionada de la especie de su manada (alfa Combusken en una manada de Torchic), con un nivel de esa etapa. Esto solo le pasa al alfa.
- Los pokémon de rareza Excepcional o superior (Darkrai, Cresselia y similares) nunca van en manada ni son alfas.
- Si el jugador se acerca a un alfa, este ataca y el compañero se defiende, también en modo recolección. En modo captura y en modo combate el compañero se comporta como siempre. El resto de la manada solo ataca cuando el alfa cae, es derrotado o capturado. Sin alfa, la manada no ataca.
- Territorio: alrededor de cada alfa hay un círculo de 30 m. Ahí no nace otro alfa. Si un alfa entra en el territorio de otro, pelean y sus manadas se unen; el que baja del 20 % de vida huye.


## Legendarios

- Los legendarios (rareza Legendario) suman 680 de estadísticas base y no aparecen en el mundo: solo se invocan en la estatua.
- No se pueden usar: al derrotarlos y capturarlos solo se registran en la Pokédex y el laboratorio muestra un aviso de agradecimiento.
- Darkrai y Cresselia son de rareza Excepcional: se pueden capturar y usar, aparecen solos, de noche, en la caverna profunda y el campo de flores respectivamente, con muy poca probabilidad.

---

Anterior: [Combate y movimientos](04-combate.md)  |  [Índice](../README.md)  |  Siguiente: [Guardado de partidas](06-guardado.md)
