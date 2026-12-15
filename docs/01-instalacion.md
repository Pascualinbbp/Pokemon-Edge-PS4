# Instalación

> Requisitos, descarga, primer arranque, carpetas y desinstalación.

`Documentación / Primeros pasos`

---

## Descarga

Última versión: [PokemonEdge.pkg](https://github.com/Pascualinbbp/Pokemon-Edge-PS4/releases/latest/download/PokemonEdge.pkg). Versión actual del juego: 0.0.1. Repositorio: https://github.com/Pascualinbbp/Pokemon-Edge-PS4.

## Requisitos
- PS4 con GoldHEN activo y FTP de GoldHEN (puerto 2121) o USB.
- Conexión a internet (solo para actualizar).

## Instalar
1. Descarga `PokemonEdge.pkg` de la última [release](https://github.com/Pascualinbbp/Pokemon-Edge-PS4/releases/latest).
2. Cópialo a `/data/pkg/` de la PS4.
3. GoldHEN > Debug Settings > Package Installer > `PokemonEdge.pkg`.

## Carpetas
- `/app0` (solo lectura, dentro del .pkg): `eboot.bin`, `assets/`, `data/`.
- `/data/pokemon_edge/`: `logs/` (registro y volcado de cierres inesperados) y `saves/` (partidas).

## Desinstalar
Borra el juego desde el menú principal de la PS4. Para borrar partidas y registros, elimina `/data/pokemon_edge` por FTP.

---

Anterior: -  |  [Índice](../README.md)  |  Siguiente: [Controles](02-controles.md)
