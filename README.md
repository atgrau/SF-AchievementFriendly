# SFAF - Starfield Achievement Friendly

Mantiene los logros de Starfield cuando juegas con **un único mod concreto**, el que tú elijas. Con
cualquier otra combinación de mods no hace nada, y el juego se comporta exactamente igual que sin SFAF.

## Cómo decide

Al arrancar el juego, SFAF lee `%LocalAppData%\Starfield\Plugins.txt` y cuenta los plugins activos
(las líneas que empiezan por `*`):

| Plugins activos | Resultado |
|---|---|
| Solo uno, y es `AllowedMod` | **Bypass ACTIVO**: los logros siguen activos con ese mod |
| Ninguno | DESACTIVADO: el juego es vanilla y funciona de forma nativa |
| Más de uno | DESACTIVADO: el juego desactiva los logros como siempre |
| Uno que no es `AllowedMod` | DESACTIVADO: el juego desactiva los logros como siempre |

La comparación con `AllowedMod` no distingue mayúsculas de minúsculas.

**La consola sigue contando.** Aunque el bypass esté activo, ejecutar un comando de consola
desactiva los logros y marca la partida, igual que en el juego sin modificar. SFAF solo perdona
al mod permitido, no a la consola.

## Instalación

Copia `vcruntime140_1.dll` en la carpeta del juego, la misma que contiene `Starfield.exe`:

- Steam: `C:\Program Files (x86)\Steam\steamapps\common\Starfield`
- Game Pass: `C:\XboxGames\Starfield\Content` (no está garantizado que funcione)

La primera vez que arranques el juego se creará `sfaf.cfg` en esa carpeta. Abre el fichero y pon en
`AllowedMod` el nombre exacto de tu plugin, por ejemplo `AllowedMod: MiMod.esm`.

## Configuración (`sfaf.cfg`)

| Clave | Por defecto | Qué hace |
|---|---|---|
| `AllowedMod` | `MiModUnico.esm` | El único plugin con el que se mantienen los logros |
| `ShowInGameMessage` | `false` | Sustituye el aviso de la primera vez que abres la consola por el estado de SFAF (ACTIVO/DESACTIVADO y el motivo) |
| `ShowConsole` | `false` | Abre una ventana con el log en tiempo real |
| `RunInBackground` | `true` | El juego no se pausa al cambiar a otra ventana (no afecta a los logros) |
| `AsiLoader` | `false` | Carga los `.asi`/`.dll` de `AsiFolder` al iniciar |
| `AsiFolder` | `SFAF ASI` | Carpeta, relativa a la del juego, de los `.asi`/`.dll` |
| `AsiReloadKey` | `122` (F11) | Tecla para recargarlos ([códigos de tecla](https://learn.microsoft.com/en-us/windows/win32/inputdev/virtual-key-codes)) |
| `AsiReloadModifier` | `160` (Shift izq.) | Tecla que hay que mantener pulsada a la vez (`0` = ninguna) |

## Log

`sfaf.log`, en la carpeta del juego, indica qué plugins se han detectado y si el bypass está activo:

```
[SFAF] [INFO] 10:15:02 [Plugins] C:\Users\...\Starfield\Plugins.txt: 1 activos, 3 inactivos
[SFAF] [INFO] 10:15:02 [Plugins] Activo: MiMod.esm
[SFAF] [INFO] 10:15:02 [Bypass] Bypass selectivo ACTIVO: MiMod.esm es el unico mod activo
```

## Limitaciones

- La decisión se toma al arrancar el juego. Si activas otra Creation desde el menú del juego, SFAF
  no se entera hasta que reinicies.
- Si tu gestor de mods escribe en `Plugins.txt` los `.esm` oficiales del juego, contarán como mods y
  el bypass se desactivará. El log muestra la lista exacta.
- No arregla partidas que ya estaban marcadas como modificadas.

## Compilar

Hace falta Visual Studio 2022 con el toolset v143 y la carga de trabajo "Desarrollo para el
escritorio con C++":

```
msbuild SFAF.sln /p:Configuration=Release /p:Platform=x64
```

El resultado queda en `x64\Release\vcruntime140_1.dll`. El código está en [src/](src/). Las firmas
del juego, y cómo volver a encontrarlas tras una actualización, están en
[docs/SIGNATURES.md](docs/SIGNATURES.md).

## Créditos

SFAF parte de [SFAE - Starfield Achievement Enabler](https://github.com/server-imp/SFAE), de
server-imp, distribuido bajo licencia MIT. SFAE agradecía a SunBeam sus
[notas](https://fearlessrevolution.com/viewtopic.php?f=29&t=25679), que también son la base de
este trabajo.
