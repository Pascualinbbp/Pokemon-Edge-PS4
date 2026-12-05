# Compilación

La hace el GitHub Action (ver [PS4](ps4.md)): descarga `dependencies.json`, traduce Neon a SQLite, compila ImGui/SQLite, compila el juego con OpenOrbis y empaqueta `PokemonEdge.pkg`.

Añadir un asset nuevo = dejarlo en `assets/` (va como fichero dentro del `.pkg`; sin espacios en el nombre).
