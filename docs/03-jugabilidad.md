# Jugabilidad

> Captura, cofres, recursos, cultivos, inventario, ciclo día y noche y HUD.

`Documentación / El juego`

---

Todos los valores indicados proceden del código actual (versión 0.0.1) y de los datos de prueba de la base de datos. El juego está en desarrollo: el mundo es una zona de pruebas.

## Mundo

- Zona cuadrada de 80 × 80 unidades (de −40 a +40 en X y Z) con suelo plano en tablero.
- Dos paredes sólidas que bloquean el paso, las Pokéballs y la luz.
- El jugador empieza en el origen mirando hacia +Z.

## Movimiento

| Acción | Velocidad / valor |
|---|---|
| Caminar | 5,0 |
| Correr | 9,0 |
| Agachado | 2,5 |
| Caminar apuntando | 3,5 |
| Deslizamiento | 10,5 durante 0,9 s (baja a la velocidad de correr al final) |
| Salto | 7,0 (conserva el impulso en el aire) |

- Correr termina al dejar de avanzar o al apuntar.
- Pulsar agacharse **corriendo** inicia un deslizamiento; en cualquier otro caso agacha o levanta. Pulsado en el aire, se aplica al aterrizar.
- Durante el deslizamiento, A/D (o el stick) giran la dirección.
- Saltar desde un deslizamiento conserva el impulso de la carrera.

## Cámara

- **Normal:** orbital en tercera persona a 7 unidades del jugador.
- **Apuntado:** pasa suavemente a una cámara sobre el hombro derecho (3,2 unidades), con menor campo de visión y sensibilidad reducida (60 %).
- **Fijado de objetivo:** la cámara se orienta suavemente hacia un Pokémon dentro del alcance (24 unidades; se mantiene hasta 3 unidades más lejos).

## Captura de Pokémon

En esta versión los Pokémon son **cubos objetivo** inmóviles (el cubito amarillo indica hacia dónde miran). Hay 4 en posiciones fijas, con distinta orientación.

1. Entra en modo captura (clic derecho / L2); hace falta al menos una Pokéball de cualquier clase y, si se acaban, se sale del modo.
2. Apunta con la cruceta del centro de la pantalla. Si apuntas a un Pokémon en alcance se muestra su **porcentaje de captura** (color: verde ≥ 70 %, amarillo ≥ 45 %, naranja ≥ 25 %, rojo por debajo).
3. Lanza la Pokéball (clic izquierdo / R2). Cooldown de 0,45 s.

### Porcentaje de captura

```
porcentaje = base × multiplicador de la bola × (1,15 si por la espalda) × (1,25 si agachado)   [máx. 99 %]
```

| Factor | Valor |
|---|---|
| Base | Aleatoria entre 5 % y 95 % (se vuelve a sortear cuando el Pokémon reaparece o escapa) |
| Bonificación por la espalda | ×1,15 (HUD: `ESPALDA`) |
| Bonificación por sigilo (agachado) | ×1,25 (HUD: `SIGILO`) |
| Máximo | 99 % |

### Lanzamientos especiales

| Tipo | Probabilidad | Efecto |
|---|---|---|
| Con suerte | 2 % | Captura segura, un solo giro, 12 estrellas doradas |
| Super suerte | 0,5 % | Captura segura, un solo giro, 16 estrellas azules |

### Resultado y animación

El resultado se decide al instante del impacto; la animación solo lo reproduce: el Pokémon se encoge dentro de la bola, la bola cae, se tambalea y termina con estrellas (captura) o abriéndose (fallo).

- Captura normal: 3 giros. Un fallo da 0, 1 o 2 giros.
- Capturado: desaparece y reaparece en su sitio a los 2,5 s con un porcentaje nuevo.
- Escapado: vuelve a su sitio con un porcentaje nuevo.

### Pokéballs

| Pokéball | Multiplicador | Color |
|---|---|---|
| Poké Ball | ×1,0 | Rojo |
| Super Ball | ×1,5 | Azul |
| Ultra Ball | ×2,0 | Amarillo |

La trayectoria de la bola se calcula para pasar por el punto apuntado (velocidad de lanzamiento 40, con la mitad de gravedad). Bota y rueda al caer y desaparece a los 8 s. Como máximo hay 12 bolas a la vez.

## Cofres

- 4 puntos fijos de aparición. Tras abrir un cofre, aparece otro en su punto a los **20 s**.
- Se abren con **Interactuar** a menos de 2,2 unidades. Al abrirse levantan la tapa, sueltan chispas del color de su rareza y se desvanecen.
- Cada cofre da **una sola** recompensa, elegida según su probabilidad (se normalizan, no hace falta que sumen 100).

| Cofre | Aparición (peso) | Recompensas (cantidad, probabilidad) |
|---|---|---|
| Cofre común | 70 | Poké Ball ×10 (40), Madera ×6 (20), Piedra ×6 (20), Carbón ×3 (12), Hierro ×1 (8) |
| Cofre raro | 25 | Super Ball ×5 (35), Poké Ball ×15 (15), Hierro ×4 (20), Carbón ×6 (10), Madera ×12 (10), Piedra ×12 (10) |
| Cofre épico | 5 | Ultra Ball ×1 (35), Super Ball ×10 (20), Hierro ×12 (25), Carbón ×15 (10), Madera ×30 (5), Piedra ×30 (5) |

Aspecto por rareza: común (tapa de madera), raro (azul, 10 chispas), épico (morado, 16 chispas).

## Recolección de recursos

- 10 puntos fijos de aparición. Tras agotarse un nodo, aparece otro en su punto a los **60 s**.
- Se golpean con **Interactuar** a menos de 1,6 unidades del borde de su hitbox (mínimo 0,4 s entre golpes). Al agotarse dan su material directamente al inventario.

| Nodo | Acción | Material | Golpes | Cantidad | Aparición (peso) |
|---|---|---|---|---|---|
| Árbol | Talar | Madera | 4 | 2–4 | 40 |
| Roca | Picar | Piedra | 5 | 2–4 | 30 |
| Mena de hierro | Picar | Hierro | 6 | 1–3 | 20 |
| Filón de carbón | Picar | Carbón | 5 | 1–3 | 10 |

## Inventario

- Una ranura por cada objeto del juego (Pokéballs y materiales). Se empieza con 0 unidades de todo: se consiguen en cofres y recursos.
- Con varias Pokéballs disponibles puedes cambiar la equipada (Q / E, rueda, L1 / R1) en modo captura. Si la equipada no tiene unidades, aparece el aviso `¡SIN UNIDADES!`.
- El inventario y la Pokéball equipada se guardan con la partida.

## Ciclo de día y noche

- Ciclo completo de 300 s: 180 s de día y 120 s de noche. La partida nueva empieza por la mañana.
- El sol cruza el cielo de este a oeste; la luna va en el punto opuesto. Hay amanecer y atardecer anaranjados, estrellas con parpadeo por la noche y sombras con el sol o la luna como luz activa.
- La hora del mundo se guarda con la partida.

## Interfaz en partida (HUD)

- FPS, contador de capturas de la sesión y materiales que tienes.
- Mira circular con el porcentaje de captura y las bonificaciones activas; indicador `FIJADO` si hay objetivo fijado.
- Selector de Pokéball con unidades y multiplicador (solo apuntando).
- Ayudas contextuales de controles a la izquierda, según la acción disponible (interactuar, modo captura, etc.).
- Avisos grandes: `¡CAPTURADO!`, `¡SE HA ESCAPADO!`, `¡LANZAMIENTO CON SUERTE!`, `¡SUPER SUERTE!`, `¡SIN UNIDADES!`, `¡HAS OBTENIDO!` (con la recompensa).
- Aviso `Guardando...` en la esquina inferior derecha en cada autoguardado.

## Menús

- **Título:** pulsa cualquier tecla, clic o botón del mando.
- **Menú principal:** CARGAR PARTIDA (solo si hay partidas), NUEVA PARTIDA, VOLVER AL TÍTULO.
- **Pausa:** CONTINUAR, CONTROLES, MENU PRINCIPAL.

Más información en [Guardado de partidas](06-guardado.md).


## Pokémon debilitados y PC
- Un pokémon sin PS sale en gris (equipo, PC y HUD) y no se puede sacar. Si el acompañante cae, vuelve a su bola y sale el siguiente disponible; si todo el equipo está debilitado, el jugador vuelve al inicio y el equipo se cura.
- Durante la aventura el menú de Pokémon solo permite ver y usar objetos. Cambiar pokémon entre el equipo y el PC (y liberar) solo se hace en el PC de la máquina de investigación del inicio.
- Un pokémon capturado va al equipo si hay hueco y, si no, al PC.

## IV, EV y naturaleza
- **IV** (innatos, 0–31): cada pokémon nace con un valor y un *tope* por estadística. Las vitaminas suben el valor hasta su tope. El rango sale de cuántos topes valen 31: S+ = 6, S = 5, A = 3–4, B = 2, C = 1, D = 0. Los IV no cambian al evolucionar. El pokémon inicial es S+.
- **Chapa plateada**: lleva el tope de una estadística a 31 sin tocar su valor (puede subir el rango). **Chapa dorada**: todos los topes a 31 (S+). Salen de los cofres épico y legendario.
- **EV**: 510 puntos en total y 252 como máximo por estadística, repartidos libremente en cualquier momento (pantalla «EVs y naturaleza» del pokémon). No se suman a la base: entran en la fórmula normal de estadísticas (nivel, IV, EV y naturaleza).
- **Naturaleza**: cada pokémon nuevo recibe una al azar y se puede cambiar cuando se quiera.
- El menú Pokémon del juego solo muestra el equipo y permite reordenarlo arrastrando; si el acompañante cambia de puesto sale el pokémon por el que se cambió (salvo que esté debilitado). El PC solo se ve desde la máquina.
- Un pokémon en el nivel máximo no gana experiencia; la experiencia necesaria crece más con cada nivel.
- Salir del modo captura es gradual y al entrar se elige la primera clase de pokéball que haya.

## Menú de pokémon (menú rápido)
Solo el equipo; se reordena arrastrando un pokémon sobre otro. La ficha lleva tres pestañas: FICHA (nombre, tipos, pokéball con la que se capturó, nivel, potencial, estadísticas base, habilidades, habilidad del mundo, naturaleza y EVs), ENTRENAMIENTO (EVs y naturaleza) y MOVIMIENTOS. En movimientos se arrastra uno sobre otro para reordenar y uno desbloqueado sobre uno de los 4 para sustituirlo; al aprender un movimiento con los 4 llenos se arrastra el nuevo sobre el que se olvida. El menú del PC de la máquina conserva su propia pantalla.

## Herramientas en la mano
Hacha (`44`), pico (`45`) y caña (`47`) tienen un modelo por nivel: `assets/models/items/herramientas/<id>_<nivel>.glb` y su sprite `assets/sprites/items/herramientas/<id>_<nivel>.png` (el inventario elige el sprite según el nivel; sin él, un dibujo sencillo). La caña tiene huesos: `<id>_<nivel>_lanzar.json`, `_picar.json` y `_recoger.json` (formato `janus.animacion`, giros absolutos por hueso en espacio glTF). Se reproducen por CPU (`utils/graphics/skinUtil.hpp`) ajustados a la fase de la pesca: lanzar durante el lanzamiento (`Fishing::CAST_TIME`, 1,4 s) y se queda en su última pose esperando; picar durante la picada; recoger con el pokémon enganchado. Con la línea echada el hilo y el corcho del modelo se recogen en la punta de la caña y el juego dibuja los suyos en el agua.

## Vitaminas y chapas en el menú Pokémon
En la ficha, bajo los EVs, aparecen los botones de Vitamina, Chapa plata y Chapa dorada de la mochila: se elige uno y se pulsa el botón de la estadística (+IV / TOPE); la dorada actúa al pulsarla. La zanahoria y la patata se siembran tal cual (sin semillas).

## Madera y cultivo de árboles
- Existe un único material, **Madera**. Los árboles de la base y los del mundo la dan en cantidades distintas según la especie (de 2 a 8 unidades por tala).
- La parcela de árboles empieza con el roble. Al subir su nivel se desbloquean más especies para plantar: pino y abedul (nivel 2), cerezo y manzano (3), palmera y platanera (4), acacia (5) y árbol de la jungla (6). Funciona igual que la mina.
- Las Honorballs de regalo de la tienda se entregan juntas y el aviso muestra la cantidad total recibida.
- Al elegir inicial, la pantalla muestra el nombre de cada opción y el aviso final confirma cuál elegiste.

## Estatua de legendarios

- En el punto de inicio hay una estatua, con su indicador de interacción sobre ella. Se elige un legendario (Q/E o L1/R1) y se invoca.
- El legendario queda fijo en una zona de combate y ataca con zonas visibles en el suelo: círculos sobre el compañero, ondas alrededor del legendario y haces hacia el compañero.
- El compañero sigue al jugador, que se mueve para esquivar las zonas.
- Los movimientos del compañero se eligen en un menú de cuatro. La rueda del ratón (L1/R1 en mando) cambia el movimiento elegido y el clic (R2) lo lanza; el resaltado se queda en el movimiento elegido. Las teclas 1 a 4 siguen cambiando de pokémon. Hay una pausa mínima entre movimientos.
- Los de estado levantan un escudo breve; los de daño tienen enfriamiento propio.
- Mientras el legendario tenga vida las pokéballs rebotan. Al derrotarlo se entregan 10 Honor Ball; el legendario se queda en el sitio sin barra de vida, deja de atacar y se puede capturar con la captura rápida de siempre (la misma ayuda "Capturar" del pokémon debilitado y de la pesca), que aquí lanza la Honor Ball y no caduca. Hay un máximo de 10 pokéballs y un aviso fijo muestra cuántas quedan. Si escapa de todas, se marcha. Capturado, no se une al equipo: se registra en la Pokédex y el laboratorio lo agradece con un aviso.

---

Anterior: [Controles](02-controles.md)  |  [Índice](../README.md)  |  Siguiente: [Combate y movimientos](04-combate.md)

## Huevos pokémon

Hay un huevo por cada rareza capturable (común, poco común, raro, muy raro, épico y excepcional; el legendario no tiene). Se encuentran en los cofres: los más raros, en los mejores.

Los huevos eclosionan en la incubadora, una máquina situada junto al punto de inicio (de prueba). Tiene tres huecos: se acerca el jugador, elige un huevo de la mochila y lo mete. Cada huevo tarda un tiempo según su rareza: por defecto 8 segundos por punto de rareza (ajuste `egg.incubator_seconds_per_rarity`), valor bajo para poder probarla. Al terminar sale un pokémon de nivel 1 de esa rareza que sea la primera etapa de su línea; va al equipo o, si está lleno, al PC. Los huevos que siguen incubando se guardan con la partida.

## Base: obras, mover y tiendas (v90)
- **Constructores**: el PC tiene 2 huecos propios de constructores (junto a los de trabajadores). Solo entran pokémon con la habilidad Construir (línea de Machop, de Timburr, Makuhita/Hariyama, Pancham/Pangoro, Gigalith). Construir o mejorar una mesa exige al menos uno; la obra tarda `20 s × nivel` entre la suma de velocidades de los constructores y la mesa no funciona hasta acabar (se ve un andamio con barra).
- **Mover / girar**: en el menú de construir, la última tarjeta coge una mesa con un clic y la deja en otro sitio con otro clic (R gira). Conserva nivel, salida y cultivos.
- **Incubadora**: es una estación (`station_type` rol `INCUBATOR`) que se construye en la base; funciona igual que antes. Sin construir, no existe.
- **Semillas**: ya no salen al cosechar. Se compran en la Tienda de la base, junto al portal de la granja (por ahora solo vende la categoría Semillas; ahí irán más cosas); los recolectores resiembran con las semillas del inventario.
- Sombras: un único mapa (atlas) con sol/luna y, bajo tierra, la lámpara más cercana como luz puntual.

## Parcelas únicas, PC en la base y personaje (v92)
- La parcela de cultivo (2 x 2 casillas) y la de árboles (4 x 4) son una sola pieza con un único hueco: subirlas de nivel no añade huecos, sino que desbloquea cultivos y árboles nuevos (`plantable.min_level`), más cosecha y menos tiempo, igual que la mina con sus materiales.
- Hay dos PC: el de siempre fuera y otro dentro de la base, junto a la estación de la base, para gestionar los pokémon sin salir.
- Antes de generar el mundo de una partida nueva hay un menú de personaje (nombre y chico/chica). El nombre se guarda en la partida y se usa en el menú del jugador, en la lista de partidas y en lo que dice el Profesor Oak.
- La pantalla de carga muestra una pokéball que se abre en anillos y se vuelve a cerrar.
- Agua termal: el tipo de agua de la lava va en un código aparte, para que al mezclarse en la orilla con el agua termal nunca salga la textura de la lava.

### Intro y nombre del personaje (v92)
- Al arrancar se reproduce `assets/video/intro.pev` (vídeo MJPEG propio, 24 fps) con `assets/audio/intro.wav` antes del título; se salta con Enter/Espacio/Esc/clic/mando tras 0,8 s. El vídeo omite los segundos 23–29 del original con corte directo.
- Pantalla de personaje: PC escribe el nombre con el teclado físico; en PS4 se abre el teclado integrado del sistema (`sceImeDialog`, enlazado con `-lSceImeDialog -lSceCommonDialog`).

## Cambios v93
- Intro: el vídeo omite los segundos 23–29 del original con corte directo, sin fundidos; audio recortado a la misma duración.
- Personaje: el nombre es libre (sin filtros, hasta 24 caracteres) y el género se elige con dos botones circulares (♂ / ♀).
- Carga del mundo: solo la pokéball animada (sin barra); sus anillos concéntricos giran, se separan y vuelven a cerrarse.
- Madera, piedra, semillas y cultivos ya no aparecen sueltos en el mundo: se obtienen en la tienda de la base (semillas) o en las mesas de trabajo.
- Tienda de la base: compra semillas y solo le vendes madera, minerales y cultivos; el tendero normal no los compra.
- Tablón de encargos junto al vendedor de la base: 3 encargos aleatorios según el nivel de la base (tabla `base_order`); se entregan con los materiales de la mochila y pagan pokémonedas.
- Límites de mesas por nivel (sin tope total): nivel 1 → 2 parcelas de cultivo, 1 de árboles, 1 mina, 1 incubadora; cada nivel suma 2 de cultivo, 1 de árboles y 1 mina.
- Parcelas únicas: cultivo 2x2 y árboles 4x4, el nivel solo desbloquea materiales (también forzado en el código).
- Constructores: se ven en la base, caminan a la obra y martillean; sin barra de progreso. Hay más especies con la habilidad Construir.
- PC: se puede pasar del equipo a los huecos de la base (trabajadores/constructores) y al revés sin pasar por el PC.
- Pokémon salvajes: modo de agua por especie (`pokemon.water_mode`): 0 tierra, 1 anfibio, 2 superficie del agua, 3 bajo el agua, 4 seco (no aparece cerca del agua). Los pokémon de cueva se cargan siempre que estás cerca.

## Cambios v94
- **Carga**: una pokéball gris que se va llenando de color de abajo arriba según el porcentaje (con el número debajo); al 100 % entra el mundo.
- **Vídeo de introducción**: corte limpio, sin fundidos: se quitan los segundos 23–29 del original y se une directamente (≈33,3 s); el audio se recorta a la misma duración. El último fotograma (`assets/sprites/ui/title_bg.jpg`) es el fondo de la pantalla de título, con una banda oscura difuminada tras el texto de "presiona cualquier tecla/botón".
- **Base**: el nivel se muestra desde 1 (nivel interno 0). Nivel 1: 4 parcelas de cultivo, 1 de árboles, 1 mina, 1 incubadora. Nivel 2: 6 / 2 / 2 / 1. Cada tipo se cuenta por separado; de momento no hay más tablas.
- **Objetos del suelo y cofres**: ya no dan materiales de la base (madera, piedra, hierro, carbón, diamante, oro, frutas, cultivos, semillas).
- **Sombras**: dirección del sol cuantizada para el mapa de sombras (sin parpadeo), penumbra de 3x3 (PC) y offsets mayores (sin dientes).
- **Máquina de iniciales**: cada entrenador que llega coge UNA starterball; con más de tres, se lleva una que no se ve; cuando quedan tres o menos, cada entrenador se lleva una de las visibles. Nada desaparece sin que alguien la coja.
- **Hogar**: pulsar un pokémon de un hueco lo selecciona (datos en solo lectura); ya no lo manda al PC (se arrastra al equipo/PC).
- **Compañero**: se defiende de cualquier atacante hostil, incluida la manada vengadora de un alfa.
- **Cuevas**: sin separación de capas: los pokémon se cargan y descargan solo por distancia, arriba y abajo.
- **Zorua, Zoroark y Ditto**: salvajes se ven como otro pokémon de la zona; al dañarlos o capturarlos se revelan y el PC los muestra correctos.
- **Constructores**: Timburr, Machop, Bidoof, Dwebble, Golett, Sandygast, Tinkatink, Pawniard, Bunnelby, Mudbray, Rhyhorn, Mime Jr. y Krabby con todas sus evoluciones.
