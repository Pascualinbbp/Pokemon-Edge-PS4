# Actualizaciones

> Cómo se actualiza el juego automáticamente.

`Documentación / El juego`

---

El juego compara el `data/version.json` empaquetado en el `.pkg` con el `version.json` de la última release de [Pokemon-Edge-PS4](https://github.com/Pascualinbbp/Pokemon-Edge-PS4/releases).

En PS4 el juego no tiene botón de actualización ni muestra pantallas. Veinte segundos después de arrancar, en segundo plano y sin avisar, consulta la última release en GitHub. Si hay una versión nueva, descarga el paquete y se lo entrega al instalador del propio sistema (BGFT), el mismo que usa GoldHEN. La instalación aparece en Notificaciones y en Descargas de la PS4 con su barra de progreso. Al terminar, se reinicia el juego.

La opción de buscar actualización de la consola solo consulta los servidores de Sony, no se puede redirigir a GitHub sin cambiar el DNS de la consola. Por eso la comprobación la hace el juego, pero la descarga y la instalación las hace el sistema.

En Windows, el juego sí comprueba la versión al arrancar. Si hay una nueva, el menú ofrece descargarla:

1. `DESCARGANDO`: baja `PokemonEdge.pkg` a `/data/pkg` con barra de progreso.
2. `LISTO`: muestra las instrucciones (GoldHEN > Debug Settings > Package Installer) y CONTINUAR.
3. `FALLO`: se puede reintentar.

Una PS4 no permite que un juego se reemplace a sí mismo: la instalación final la hace el Package Installer de GoldHEN.

La verificación SSL está desactivada en la PS4 (sin almacén de certificados en OpenOrbis); la descarga es por HTTPS a github.com.

---

Anterior: [Guardado de partidas](06-guardado.md)  |  [Índice](../README.md)  |  Siguiente: [Radio](08-radio.md)
