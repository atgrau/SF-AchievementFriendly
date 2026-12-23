# Firmas de SFAF

Todo lo que depende del ejecutable del juego está en [src/game.cpp](../src/game.cpp). Si tras una
actualización de Starfield aparece la ventana *"No se han encontrado estas firmas"*, aquí está qué
busca cada una y cómo volver a encontrarla con un desensamblador (IDA, Ghidra, x64dbg...).

Las firmas son de estilo IDA: bytes en hexadecimal separados por espacios, `?` o `??` para un byte
cualquiera. Se usa la primera coincidencia en el ejecutable.

## 1. Comprobación de mods para logros (el bypass)

| | |
|---|---|
| Firma | `C6 00 01 48 8B 06 0F B6 08 33 C0` |
| Parche | Los 3 primeros bytes (`mov byte ptr [rax], 1`) pasan a `90 90 90` (NOP) |
| Se aplica | Solo si el bypass está ACTIVO |

Antes de conceder un logro, la rutina que escribe `"Achievement %d awarded"` hace estas
comprobaciones, en este orden:

1. Si la partida guardada ya está marcada como modificada, no concede el logro. La marca es el bit
   `0x04` del campo `+0x1126` de un objeto global, probablemente el jugador.
2. Si `everModded` vale distinto de 0, no lo concede.
3. Llama tres veces a una función que recorre listas de comprobaciones de mods. Cada una responde
   "modificada" escribiendo `1` en un byte de salida. Si alguna lo hace, no lo concede.

SFAF solo anula el paso 3: convierte en NOP la instrucción que escribe ese `1`. Los pasos 1 y 2
siguen funcionando, por eso los comandos de consola siguen desactivando los logros.

**Cómo encontrarla:** busca la cadena `Achievement %d awarded` y ve a la función que la usa. Dentro,
localiza la función a la que se llama tres veces seguidas. En una versión antigua del juego se
llamaba con `rbx+0x1548`, `+0x1558` y `+0x1568`; esos offsets pueden haber cambiado.
En ella, la instrucción que escribe `1` a través del puntero recibido (`mov byte ptr [rax], 1`) es
el punto a parchear. Genera una firma nueva que empiece en esa instrucción.

## 2. Textos de aviso (cadenas)

No son firmas de bytes: se busca la cadena y, después, la primera instrucción
`lea r64, [rip+disp32]` (`48 8D ?5 xx xx xx xx`) que carga su dirección. El parche cambia el
desplazamiento de esa instrucción para que apunte a un búfer de SFAF con el texto nuevo. La cadena
original no se modifica.

| Cadena | Codificación | Cuándo se ve | Se cambia |
|---|---|---|---|
| `$LoadVanillaSaveWithMods` | 8 bits | Al cargar una partida sin mods teniendo mods | Bypass ACTIVO |
| `$ConfirmNew_Mods` | UTF-16 | Al empezar partida nueva con mods | Bypass ACTIVO |
| `$UsingConsoleMayDisableAchievements` | 8 bits | La primera vez que se abre la consola | Solo con `ShowInGameMessage: true` |

Normalmente sobreviven a las actualizaciones, porque son claves de localización.

## 3. Pausa en segundo plano

| | |
|---|---|
| Firma Steam | `80 3D ? ? ? ? 00 0F 85 ? ? ? ? 45 84 F6`, offset 6 |
| Firma Game Pass | `80 3D ? ? ? ? 00 75 ? 45 84 F6 75 ? C6 45`, offset 6 |
| Parche | El inmediato `00` de `cmp byte ptr [flag], 0` pasa a `FF` |
| Se aplica | Con `RunInBackground: true`, sea cual sea el estado del bypass |

El `jne` que sigue a la comparación salta siempre, así que el juego no entra en el código que lo
pausa al perder el foco.

**Cómo encontrarla:** cerca de la gestión de foco de la ventana, busca un `cmp byte ptr [global], 0`
seguido de `jne` y de un `test r14b, r14b` (`45 84 F6`).

## 4. Detección de Starfield

`$CannotTravelToAnUnknownBody` solo tiene que existir en el ejecutable. Si no está, SFAF no hace
nada: así no actúa cuando otro programa de la carpeta del juego carga `vcruntime140_1.dll`.

## `everModded`

Es una variable global del juego que los comandos de consola ponen a `1` (hay unas 200 escrituras
`mov byte ptr [everModded], 1`, casi todas en los manejadores de comandos). También la restaura
la carga de una partida que ya estaba marcada.

SFAF no la lee ni la escribe, y no hace falta firma para ella. El SFAE original la forzaba a `0`
cada 50 ms desde un hilo, y eso hacía que la consola tampoco desactivara los logros. SFAF lo
elimina a propósito.
