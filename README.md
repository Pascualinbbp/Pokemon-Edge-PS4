# Pokemon Edge (PS4)

Juego Pokémon en 3D para PlayStation 4 (con GoldHEN), escrito en C++17 con un motor propio (rasterizador por software tras una capa D3D11) e interfaz Dear ImGui. Mismo proyecto, estructura y base de datos que la versión de Windows.

- **Versión actual:** 0.0.2
- **Autor:** [Pascualinbbp](https://github.com/Pascualinbbp)
- **Repositorio:** https://github.com/Pascualinbbp/Pokemon-Edge-PS4
- **Plataforma:** PS4 con GoldHEN (SDK OpenOrbis)

---

## Descarga

> **[⬇ Descargar la última versión (PokemonEdge.pkg)](https://github.com/Pascualinbbp/Pokemon-Edge-PS4/releases/latest/download/PokemonEdge.pkg)**

**Instalación rápida**

1. Copia `PokemonEdge.pkg` a `/data/pkg` de la PS4 (FTP de GoldHEN, puerto 2121).
2. GoldHEN > Debug Settings > Package Installer > PokemonEdge.pkg.
3. Abre *Pokemon Edge* desde el menú principal. Las actualizaciones se descargan solas desde el propio juego.

Más detalles en [PS4](docs/ps4.md) e [Instalación](docs/instalacion.md).

---

## Índice de la documentación

| Apartado | Contenido |
|---|---|
| [PS4](docs/ps4.md) | Arquitectura de la versión PS4: render, plataforma, build y pruebas |
| [Instalación](docs/instalacion.md) | Requisitos, descarga, primer arranque, carpetas y desinstalación |
| [Controles](docs/controles.md) | Teclado y ratón, mando de Xbox y de PlayStation |
| [Jugabilidad](docs/jugabilidad.md) | Captura, cofres, recursos, inventario, día y noche, HUD |
| [Guardado de partidas](docs/guardado.md) | Ranuras, autoguardado y formato del archivo |
| [Actualizaciones](docs/actualizaciones.md) | Cómo se actualiza el juego automáticamente |
| [Base de datos](docs/base-de-datos.md) | Tablas, scripts SQL, datos iniciales y cifrado |
| [Arquitectura](docs/arquitectura.md) | Visión general, capas, flujo de arranque y bucle principal |
| [Motor de juego](docs/motor.md) | Física, escena, cámara, jugador, captura y render 3D |
| [Interfaz (GUI)](docs/interfaz.md) | Estados, componentes, entrada y estilo |
| [Compilación y releases](docs/compilacion.md) | Dependencias, GitHub Actions y publicación de versiones |
| [Referencia de archivos](docs/referencia-archivos.md) | Qué hace cada archivo del proyecto |

---

## Estructura del repositorio

```
Pokemon Edge
├── .github/workflows/build-release.yml   # CI: compila y publica el release
├── app/
│   ├── daos/        # Acceso a la base de datos
│   ├── data/        # Base de datos, icono y logo
│   ├── engine/      # Motor: core, physics, render, world
│   ├── gui/         # Interfaz: components, style, window
│   ├── managers/    # Coordinación de la aplicación
│   ├── models/      # Estructuras de datos
│   └── utils/       # Utilidades: core, data, graphics, input, network
├── docs/            # Esta documentación
├── dependencies.json
├── release_config.json
├── resources.rc
├── main.cpp
└── README.md
```

Para la descripción completa consulta [Arquitectura](docs/arquitectura.md) y [Referencia de archivos](docs/referencia-archivos.md).
