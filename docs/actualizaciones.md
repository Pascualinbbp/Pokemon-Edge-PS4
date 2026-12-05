# Actualizaciones (PS4)

Al arrancar, el juego descarga `version.json` de la última release de [Pokemon-Edge-PS4](https://github.com/Pascualinbbp/Pokemon-Edge-PS4/releases) y lo compara con el `data/version.json` empaquetado en el `.pkg`.

Si hay una versión nueva, el menú ofrece descargarla:

1. `DESCARGANDO`: baja `PokemonEdge.pkg` a `/data/pkg` con barra de progreso.
2. `LISTO`: muestra las instrucciones (GoldHEN > Debug Settings > Package Installer) y CONTINUAR.
3. `FALLO`: se puede reintentar.

Una PS4 no permite que un juego se reemplace a sí mismo: la instalación final la hace el Package Installer de GoldHEN.

La verificación SSL está desactivada en la PS4 (sin almacén de certificados en OpenOrbis); la descarga es por HTTPS a github.com.
