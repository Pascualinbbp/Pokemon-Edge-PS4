# Compilación y releases

> Dependencias, GitHub Actions y publicación.

`Documentación / Datos y construcción`

---

La hace el GitHub Action (ver [PS4](31-ps4.md)): descarga `dependencies.json`, traduce Neon a SQLite, compila ImGui/SQLite, compila el juego con OpenOrbis y empaqueta `PokemonEdge.pkg`.

Añadir un asset nuevo = dejarlo en `assets/` (va como fichero dentro del `.pkg`; sin espacios en el nombre).

---

Anterior: [Historial de la base de datos](21-historial-base-de-datos.md)  |  [Índice](../README.md)  |  Siguiente: [Versión PS4](31-ps4.md)
