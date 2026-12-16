# Render 3D

> Lista de dibujo, sombras, niveles de detalle y rendimiento.

`Documentación / Diseño técnico`

---

## Lista única de dibujo

Cada fotograma, `collect()` describe el mundo como una lista de `Draw` (malla, matriz, tinte, si proyecta sombra). La misma lista alimenta el mapa de sombras y la pantalla, de modo que todo proyecta y recibe sombras con la misma lógica.

## Orden por fotograma

1. Mapa de sombras.
2. Cielo.
3. Suelo y objetos.
4. Interfaz.

## Mallas y shaders

- Mallas generadas por código: suelo en tablero, jugador (cápsula), cubo, esfera (Pokéball) y estrella extruida.
- HLSL embebido en el propio `.cpp`, compilado al iniciar (`D3dUtil::compileShader`).
- Iluminación: luz ambiente hemisférica más luz directa con sombra. El alfa del tinte es el brillo propio del objeto.
- Cielo: triángulo a pantalla completa con degradado, sol, luna, estrellas y tinte cálido de amanecer y atardecer.

## Niveles de detalle de los árboles

Cada árbol tiene mallas por nivel (`<id>_<etapa>.glb`, `_mid`, `_lod`) que se eligen por distancia a la cámara. Las distancias de cambio son menores en PS4 que en Windows.

| Plataforma | Cambio a detalle medio | Cambio a detalle bajo |
|---|---|---|
| Windows | 20 m | 52 m |
| PS4 | 14 m | 36 m |

El comportamiento del árbol (colisión, tala, crecimiento) no depende del nivel de detalle: solo cambia la malla dibujada.

## Sombras

- **Mapa de sombras:** 3072x3072, proyección ortográfica fija desde la luz activa (sol o luna), filtrado 3x3 con comparación por hardware.
- **Mallas de sombra:** los árboles de etapa 2 y 3 proyectan sombra con una malla propia simplificada (`<id>_<etapa>_shadow.glb`, unos 1100 triángulos de media, derivada del nivel `_lod`). Si falta el archivo se usa `_lod`. La malla es fija, sin cambios por distancia, para que la sombra no parpadee al acercarse o alejarse.
- **Coste:** el pase de sombras en un bosque pasó de 300.000-1.300.000 triángulos por fotograma a unos 80.000-150.000.
- **Regla única de luz:** hay un solo mapa de sombras y todo lo que existe en el mundo lo alimenta, relieve y galerías incluidos. El suelo tapa la luz como cualquier otro objeto, de modo que las sombras de la superficie no atraviesan el terreno y nada necesita un caso especial.
- **Luz dominante:** la luz que proyecta sombras es la dominante donde está el jugador. En superficie es el sol o la luna. Bajo tierra (`player.body.underground`) el suelo tapa el sol y la dominante es la lámpara o cristal más cercano. El paso de una a otra es gradual (`m_keyBlend`) y la posición de la lámpara se suaviza para que no haya saltos al cambiar de lámpara.
- **Orientación de la lámpara:** mira siempre hacia abajo, así que su sombra solo depende de la lámpara y del mundo y no cambia cuando el jugador se mueve; solo cambia al pasar a otra lámpara, con transición gradual.
- **Plano cercano:** con la lámpara como luz, el plano cercano del mapa se coloca a su altura, así que el techo que queda sobre ella no la tapa.
- **Estabilidad:** se eliminó la histéresis por oscuridad que alternaba el filtro. Los árboles aplican un sesgo de profundidad extra (`soft`) para evitar el moteado por la malla simplificada.

## Precarga

Los modelos de árbol hasta el nivel 3 se precargan al entrar en el mundo para evitar tirones al verlos por primera vez.

## Estilos

Constantes de aspecto de cofres, nodos y Pokéballs: `ChestStyle`, `ResourceStyle`, `PokeballStyle` (único sitio donde se definen).

---

Anterior: [Motor de juego](11-motor.md)  |  [Índice](../README.md)  |  Siguiente: [Interfaz](13-interfaz.md)
