# Actualizaciones

> Cómo se actualiza el juego automáticamente.

`Documentación / El juego`

---

El juego compara el `data/version.json` empaquetado en el `.pkg` con el `version.json` de la última release de [Pokemon-Edge-PS4](https://github.com/Pascualinbbp/Pokemon-Edge-PS4/releases).

En PS4 no se actualiza solo al arrancar y no usa la red al iniciar: la comprobación la pide el jugador con el botón BUSCAR ACTUALIZACIÓN del menú principal. Con una versión nueva se descarga el paquete; si ya se tiene la última, lo dice. La consola no consulta GitHub por su cuenta: su "buscar actualización" de los juegos solo mira los servidores de Sony, así que no vale para este paquete.

En Windows, el juego sí comprueba la versión al arrancar. Si hay una nueva, el menú ofrece descargarla:

1. `DESCARGANDO`: baja `PokemonEdge.pkg` a `/data/pkg` con barra de progreso.
2. `LISTO`: muestra las instrucciones (GoldHEN > Debug Settings > Package Installer) y CONTINUAR.
3. `FALLO`: se puede reintentar.

Una PS4 no permite que un juego se reemplace a sí mismo: la instalación final la hace el Package Installer de GoldHEN.

La verificación SSL está desactivada en la PS4 (sin almacén de certificados en OpenOrbis); la descarga es por HTTPS a github.com.

---

Anterior: [Guardado de partidas](06-guardado.md)  |  [Índice](../README.md)  |  Siguiente: [Radio](08-radio.md)
