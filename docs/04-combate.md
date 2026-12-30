# Combate y movimientos

> Combate por turnos, daño, orden de acción, experiencia y progresión de niveles.

`Documentación / El juego`

---

- **Datos:** `move`, `move_class`, `move_tag` (ver [Base de datos](20-base-de-datos.md)). Los efectos viven en `effect` (columnas `kind`, `param`, `target`, `amount`, `chance`, `multiplier`): STAT_STAGE, STATUS, HEAL_SELF, RECOIL, DRAIN, PROTECT, CRIT_BOOST, FLINCH, ACCURACY_BOOST. Las habilidades añaden `trigger` (PASSIVE, ON_ENTER, ON_CONTACT, END_TURN) y `priority`.
- **Aprendizaje:** cada especie tiene una lista fija de movimientos por nivel (tabla `pokemon_move`). Ver [Pokémon](05-pokemon.md#movimientos). Máximo 4 equipados; si no caben, `LearnComponent` pregunta (olvidar uno o no aprenderlo). Se editan desde Pokémon > Movimientos.
- **Daño (`BattleRules`):** fórmula de la serie con tipo (tabla de tipos), STAB, crítico (1/16, +1 nivel por movimiento, habilidad u objeto), niveles de estadística, quemadura, Vidasfera, precisión/evasión, variación 85-100 %.
- **Orden:** cambio de pokémon > prioridad (etiquetas) > Garra rápida > velocidad (parálisis x0,5) > azar.
- **Combate (`Battle`):** 1 contra 1 con cambios; sin PP usa Forcejeo; el rival elige por daño esperado. Los mensajes del turno se reproducen uno a uno (`BattleComponent`).
- **Entrenadores de prueba** (junto al inicio): Rojo = duelo en tiempo real (su pokémon sale al mundo, como un salvaje); Azul = combate por turnos (carga, cámara tras tu pokémon, sin movimiento).

## Zona de combate por turnos
Un disco circular en el suelo (`Scene::ARENA_*`, centro al sur de los entrenadores) y nada más. Al empezar, durante la pantalla de carga, el entrenador y el jugador caminan a puntos opuestos del borde (por fuera) y los pokémon pelean en medio; al terminar vuelven a donde estaban. La cámara mira de lado a la línea de combate: nuestro pokémon a la izquierda y el rival a la derecha; se gira alrededor de la zona con A/D (o flechas) o arrastrando con el botón derecho, y W/S sube y baja. Sale siempre el primer pokémon del equipo que no esté debilitado.

Interfaz: abajo, de izquierda a derecha, texto | controles (Luchar, Pokémon...) con la tarjeta de nuestro pokémon justo encima; los movimientos y el equipo ocupan el sitio de los controles. Cada tarjeta de movimiento lleva todo en una sola fila: símbolo de clase y logo del tipo a la izquierda, nombre en medio y POT / PREC / PP a la derecha; el borde indica la eficacia (negro nulo, gris oscuro x1/4, gris x1/2, verde x2, naranja x4) y un texto pequeño sobre el borde superior la nombra (nada si el daño es normal). La descripción sale con clic derecho. Los tipos se muestran como logos. Al subir/bajar una estadística o activarse una habilidad hay aviso flotante y aros en 3D. Al cambiar o debilitarse un pokémon se anima la pokéball (recoge con rayo rojo / la lanza y se abre / se hunde).

## Experiencia
Una sola fórmula (`ExperienceRules`) para todo: más experiencia cuanto más nivel tenga el rival respecto a quien la gana, dividida entre los pokémon que participaron y siguen en pie al derrotarlo (el debilitado no cobra ni cuenta), por la rareza de la especie rival. Capturar da la misma experiencia reducida a la mitad. En combates contra entrenadores no hay dinero; el jugador gana su propia experiencia por cada pokémon rival derrotado. No se pueden capturar los pokémon de un entrenador (la bola se recupera y avisa).

## Obstáculos
`Steering::avoid` (tres rayos) lo usan el compañero y los salvajes/pokémon de entrenadores al ir hacia su rival: rodean lo que haya de por medio.

## Tienda
El Tendero (junto al inicio) abre la tienda: pestañas COMPRAR / VENDER, categorías a la izquierda, cantidad elegida en un diálogo (VENDER TODO vende todo). Vende los objetos del apartado «Pokémon» con `buy_price > 0` (un precio 0 los excluye: Honor Ball, Starter Ball, Shiny Ball) y compra lo que tenga `sell_price > 0`. Regalos por compra: `item_gift`.

## Coco
`assets/models/fruits/coconut.glb` (nodos `mitad_a` y `mitad_b`, sin reescalar). Un coco puede partirse al caer del árbol (12 %) o cuando un pokémon se lo come; cada mitad es un cuerpo físico propio y es el objeto «Mitad de coco» (material nuevo), que se recoge. Sonido: `assets/audio/sfx/coconut_break.wav`.

## Plátanos
`assets/models/fruits/banana_bunch.glb` (nodos `corona` y `platano_1..5`). Un racimo cae del árbol y cada plátano tiene un 30 % de soltarse al tocar el suelo (cada uno es un cuerpo físico). Cuando un pokémon come, se quita un solo plátano del racimo (se encoge suelto); sin plátanos, el racimo desaparece. El jugador recoge el racimo entero como «Racimo de plátanos» (material nuevo) o, si le faltan, tantos «Plátano» como queden.

## Combate por turnos: dobles y detalles
- Hueco del campo = lado × 2 + posición (0–1 jugador, 2–3 rival). En individuales solo se usan 0 y 2. El Entrenador Verde lucha en dobles (2 contra 2): se da una orden por pokémon y, si el movimiento ataca al rival y quedan dos, se elige a cuál.
- La tarjeta de cada pokémon propio va pegada al borde derecho; hay un botón «Tabla de tipos» (al volver, el combate sigue donde estaba).
- Al salir y volver a su pokéball se usa la misma animación que el acompañante (`BallTransfer`, con la bola de cada pokémon).
- Cámara: empieza detrás de nuestro pokémon (el nuestro a la izquierda, el rival a la derecha) y orbita siempre desde el borde del círculo (radio 10 m).
- El Entrenador Azul da una medalla de gimnasio al derrotarlo (una vez por sesión: mecánica de prueba).
- En el duelo en tiempo real, al apuntar al pokémon de un entrenador sale «No se puede capturar» y no se lanza la pokéball; si le llega una, rebota en su cuerpo.
## Registro de cierres
`CrashUtil` instala un manejador vectorial (dirección real del fallo), guarda el volcado con la excepción, anota los últimos hechos (`note`) y la pantalla en curso. `IM_ASSERT` de ImGui se redirige con `/FI imguiAssert.hpp`. La compilación genera `PokemonEdge.pdb`, que solo se guarda como artefacto del workflow (no va en la release).

## Interfaz del combate por turnos
Estilo Pokémon Champions: al elegir, nuestras tarjetas abajo a la izquierda, las del rival arriba a la derecha y los controles (Luchar / Pokémon / Tabla de tipos, movimientos, equipo) en vertical a la derecha, sin cuadro de texto. Al jugarse el turno solo queda el texto, translúcido, abajo; cuando un pokémon recibe daño o cambia una estadística el texto cede su sitio a la tarjeta de ese pokémon (la barra baja o sube a la vista). En dobles la tarjeta de la izquierda es la del pokémon que se ve a la izquierda (`Scene::battleFirstOnLeft`).

## Workflows de GitHub
`build-release.yml` (al subir a main) solo orquesta: `ci-dependencies.yml` y `ci-database.yml` corren a la vez; `ci-thirdparty.yml` (SQLite e ImGui compilados y en caché) espera a las dependencias; `ci-build.yml` espera a terceros y base de datos, compila, empaqueta y publica. Cada uno pasa su resultado al siguiente como artefacto. La release solo lleva `PokemonEdge.zip` y `version.json`.

## Alcance de los movimientos (dobles)
Etiquetas de `move_tag`: **Todos los demás** (Terremoto: rivales y aliado), **Ambos rivales** (Surf) y **Cualquier objetivo** (se puede apuntar a un rival, al aliado o a uno mismo). Los que alcanzan a varios no preguntan a quién y hacen a cada uno el daño normal del cálculo (potencia, físico/especial, tipos...); sin etiqueta se elige entre los rivales. `Move::scope` se rellena en `moveDao.hpp` y `Battle::targetChoices` da los destinos posibles al menú.

## En el campo de combate
Al empezar un combate por turnos el jugador y el entrenador rival se colocan frente a frente por fuera del círculo, en lados opuestos (`Scene::arenaStand`), con los pokémon dentro entre ambos; el jugador mira al rival. Los pokémon de los entrenadores salen de una Honor Ball (`Scene::RIVAL_BALL`), igual que en el duelo del mundo, donde el entrenador también lanza su pokéball. En el duelo en tiempo real ningún pokémon se aleja de su entrenador más de `DUEL_LEASH` (9 m).

## Crashes
Si el juego falla, `app/logs/app.log` lleva las funciones activas con la línea por la que iba cada una (`CRASH_SCOPE()` / `CRASH_AT()` en `utils/core/crashScope.hpp`), la etapa, los últimos hechos y la dirección. No hacen falta símbolos.

## Medallas y niveles
Cada gimnasio derrotado da una medalla distinta y sube el nivel máximo de los pokémon (tope 100, repartido entre las 8 medallas). Los entrenadores usan niveles aleatorios entre (nivel máximo − 10) y (nivel máximo + 5), y cada pokémon de uno ±1 sobre ese general.

## Combate contra alfas y legendarios

- Un alfa inicia el combate al acercarse el jugador. Nuestro pokémon se defiende hasta derrotarlo o hasta que el jugador se aleje, también en modo recolección (pasa a combate mientras dura); en modo captura y combate actúa como siempre.
- La manada ataca solo después de que el alfa caiga, con el 70 % del daño habitual. Sin alfa nadie ataca.
- El combate contra legendarios usa zonas de ataque en el mundo y un menú de movimientos propio; se describe en Jugabilidad.

---

Anterior: [Jugabilidad](03-jugabilidad.md)  |  [Índice](../README.md)  |  Siguiente: [Pokémon: estadísticas, niveles y movimientos](05-pokemon.md)

## Movimientos, climas y sinergia (v95)
- Cada tipo tiene 29 movimientos propios (tabla `move`, 550 en total; Normal no tiene de estado): básico físico/especial 65/100/25; prioridad +1 40/100/30; retirada (físico, cambia de pokémon); protección (prioridad máxima); atrapar 40/100/20 (2–5 turnos, 1/8 PS); 80/100/10; 60/100/15 con ayuda (amedrentar, crítico o bajar una característica); especial que golpea a ambos rivales; 120 con 80 % de precisión, PP 5 y −2 propio; sinergia; estado propio del tipo; clima propio; 5 de +1 propio y 5 de −1 al rival. Todos los pokémon aprenden los de sus tipos (`pokemon_move`, también por forma).
- Sinergia (marcada con «+», columnas `move.synergy` POWER/CHANCE y `move.synergy_type`): en dobles, si el compañero tiene (cualquiera de sus dos tipos) el tipo requerido, el movimiento hace ×1.5 de daño (POWER) o triplica la probabilidad de aplicar su estado (CHANCE).
- Climas: cada tipo tiene su clima (tabla `weather`). Caben dos a la vez; uno nuevo se suma, y si existe fusión (`weather_fusion`) ambos dan paso al clima fusionado. Con dos activos, el nuevo sustituye al más antiguo y puede fusionarse con el que queda. El clima de tipo T potencia los movimientos de tipo T ×1.5 y debilita ×0.5 los de tipos súper eficaces contra T (el sol también debilita al agua).
- Habilidades: una de clima por cada clima (`Heraldo de …`, al entrar en combate) y una por cada estado alterado (al contacto, 30 %), repartidas entre pocos pokémon del tipo correspondiente.
