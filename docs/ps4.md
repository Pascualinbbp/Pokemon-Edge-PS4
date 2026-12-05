# Versión PS4

Mismo código de juego que Windows. Solo cambia la capa de plataforma y el render:

| Windows | PS4 |
|---|---|
| Win32 + DirectX 11 (HLSL en GPU) | `app/utils/platform/` (sceVideoOut, scePad, sceAudioOut, sceHttp) + capa `app/utils/soft/` (shim D3D11 y rasterizador por software multihilo; los shaders HLSL están portados a C++ en `softShaders.hpp`) |
| `.exe` con assets incrustados | `.pkg` (OpenOrbis): `eboot.bin`, `assets/`, `data/pokemonEdge.db`, `data/version.json` |
| Actualización: descarga y reemplaza el `.exe` | Descarga `PokemonEdge.pkg` a `/data/pkg`; se instala con GoldHEN > Debug Settings > Package Installer |

Render interno 960×540, presentado a 1920×1080. Rutas: solo lectura `/app0`; escritura `/data/pokemon_edge` (`logs/app.log`, `logs/crash.txt`, `saves/`).

## Compilar

Todo lo hace el GitHub Action (igual que en Windows, pero con el SDK OpenOrbis y generando `PokemonEdge.pkg`): `ci-dependencies` → `ci-database` → `ci-thirdparty` (ImGui + SQLite) → `ci-build` (compila, enlaza, `eboot.bin`, `param.sfo`, `.gp4`, `.pkg`, release con `PokemonEdge.pkg`, `PokemonEdge.zip` y `version.json`).

- Compilación de pruebas en PC: `-DPOKEMON_EDGE_SDL` (SDL2) o backend nulo con `POKEMON_EDGE_FRAMES`, `POKEMON_EDGE_DUMP`, `POKEMON_EDGE_PAD`, `POKEMON_EDGE_ROOT`.
- Si cambias un shader HLSL en `renderer3D.cpp`, replica el cambio en `app/utils/soft/softShaders.hpp`.

## Pruebas automáticas

`testing/` (ver su README): commit+push, espera del Action, descarga del `.pkg` y envío FTP a la PS4.
