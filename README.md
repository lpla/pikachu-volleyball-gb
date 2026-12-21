# Pikachu Volleyball GB

**Game Boy y Game Boy Color · v0.2.0**

[Descargar la ROM](https://github.com/lpla/pikachu-volleyball-gb/releases/download/v0.2.0/PikaVolley.gb) · [Ver la captura de SameBoy](https://github.com/lpla/pikachu-volleyball-gb/releases/download/v0.2.0/SameBoy.mp4) · [Informe técnico](ANALISIS.md) · [Resultados de las pruebas](evidencia/checks.json)

Port no oficial de [Pikachu Volleyball](https://gorisanson.github.io/pikachu-volleyball/en/) para el procesador de la Game Boy original. Incluye partidas contra la CPU desde cualquiera de los dos lados, dos jugadores mediante cable, entrenamiento libre y una demostración entre dos CPU. El menú de opciones está en español.

![Portada animada en SameBoy. Game Boy a la izquierda y Game Boy Color a la derecha](evidencia/portada.png)

Una única ROM de 2 MiB con controlador MBC5. Arranca en cuatro tonos en la Game Boy original y activa las paletas de color en Game Boy Color. Ambos modelos utilizan la misma física y la CPU a velocidad normal. No necesita memoria de guardado ni batería.

![La misma jugada en DMG-B y CGB-E con el marcador, las estelas y la orilla animada](evidencia/comparativa.png)

## Cómo jugar

Abre [PikaVolley.gb](PikaVolley.gb) en [SameBoy](https://sameboy.github.io/). Para reproducir las capturas, selecciona DMG-B con paleta gris o CGB-E sin corrección de color. Reinicia la emulación si cambias de modelo. El fichero [PikaVolley.sym](PikaVolley.sym) contiene símbolos de depuración opcionales.

**Para jugar enseguida, pulsa Start dos veces y suelta el botón entre pulsaciones.** La primera salta la introducción y la segunda inicia una partida contra la CPU. El ajuste inicial es de 15 puntos a 25 pasos por segundo. Tras la selección hay una transición y un aviso de saque.

| Botón | Durante la partida |
|---|---|
| ← / → | Moverse por la propia mitad de la pista |
| A o ↑ | Saltar. Mantener A equivale a mantener ↑ |
| B en el aire | Preparar un remate. El contacto con la pelota es automático |
| ↑ / sin dirección vertical / ↓ al golpear | Remate alto / recto / hacia abajo. Suelta A para el tiro recto o bajo |
| ← o → al rematar | Duplicar la velocidad horizontal |
| ← o → y B en el suelo | Lanzarse en plancha |
| Start | Pausar y reanudar. Al terminar el partido, volver al inicio |
| Select | Salir desde la pausa o la demo. En una partida enlazada, desconectar |

En la portada, ↑ y ↓ eligen entre `1P CPU` y `2P LINK`. A o Start confirman. Al dejarla inactiva unos nueve segundos empieza la demo. A, B y Start también permiten salir de la demo.

### Opciones

**Select** permite ir directamente a las opciones desde la introducción o la portada. En la portada también sirve B. Dentro de las opciones, ↑ y ↓ cambian de fila. ← y → cambian el valor. B avanza al siguiente valor y Select baja una fila. A o Start inician la partida.

| Ajuste | Valores |
|---|---|
| Modo | `1P IZQ`, `1P DER`, `LINK J1`, `LINK J2`, `DEMO` |
| Ritmo | 20, 25 o 30 pasos de simulación por segundo |
| Puntos | 15, 10, 5 o `LIBRE` para entrenar sin tanteo |
| Audio | `TODO`, `EFX` solo efectos, `BGM` solo música u `OFF` |

### Cable enlace

Conecta dos instancias que emulen el puerto serie de Game Boy. Usa la misma ROM en ambas y elige `2P LINK` para abrir las opciones. Configura **LINK J1** en una y **LINK J2** en la otra. Ajusta la velocidad y los puntos en J1, que proporciona el reloj. Pulsa Start en ambas. Los mandos se envían con un paso de antelación para mantener sincronizada la partida, lo que añade 40 ms a 25 Hz.

Cualquiera puede pausar y reanudar. Si aparece `ENLACE PERDIDO`, pulsa Select en cada consola y repite la conexión. Las pruebas corresponden a dos núcleos de SameBoy conectados a nivel de bit. Queda pendiente comprobar el juego en hardware físico.

## Novedades de la versión 0.2

- Sello de apertura con fundido, mosaico diagonal de Pikachu, emblema pulsante y rótulo japonés animado. Las opciones se han separado de la portada.
- Números inclinados del marcador, avisos de inicio, saque y final, fundidos entre puntos y una pista que se prolonga hasta los bordes de la pantalla.
- Nubes que cambian de tamaño, oleaje, retoques en las poses y destello asociado al remate.
- Mezcla simultánea de música, una voz y un impacto. La reproducción usa el canal de onda a 8.192 muestras por segundo en mono.
- Comprobación automática de las líneas en que cambia el desplazamiento del fondo, además de las pruebas de física, tiempos, objetos y enlace.

## Compilación

La ROM se construye sin red con GNU Make, Node.js y [GBDK-2020 4.5.0](https://github.com/gbdk-2020/gbdk-2020/releases/tag/4.5.0). Se probaron Node.js 24.24.0, SDCC 4.5.1 y macOS. El directorio `native/` incluye los recursos ya convertidos. No hacen falta paquetes npm.

```sh
export GBDK_HOME="/ruta/a/gbdk"
make -j4 all
cmp PikaVolley.gb build/PikaVolley.gb
```

El cartucho terminado queda en `build/PikaVolley.gb`. El empaquetador inserta los datos de las trayectorias, la animación y el audio después de enlazar `build/base.gb`. Guarda el archivo final para jugar.

### Pruebas y captura

El contraste con JavaScript necesita un compilador de C y una copia local de la [revisión de referencia](https://github.com/gorisanson/pikachu-volleyball/tree/6bc096ad9e25137ae27eb536a6eac1d056be7506). La prueba usa directamente sus módulos de física y números aleatorios.

```sh
export REF="$HOME/pikachu-volleyball"
make reference
```

Para ejecutar la ROM desde el arranque en SameBoy se necesitan las dependencias de compilación de [SameBoy 1.0.5](https://github.com/LIJI32/SameBoy/tree/ea667ad79aa28409f034b1fd6da7304e1844750d), incluidos RGBDS y cppp. El siguiente script extrae la revisión indicada de una copia local de Git, sin cambiar su rama ni su contenido. Compila la biblioteca y las ROM de arranque libres en un directorio aislado.

```sh
sh tools/local-sameboy.sh "$HOME/SameBoy"
export SAMEBOY=build/emulator
make check
```

Si ya tienes una copia compilada con `make CONF=release lib bootroms`, puedes indicar su carpeta raíz en `SAMEBOY`. En macOS conviene que el enlazador de Apple tenga prioridad en el PATH.

| Orden adicional | Función |
|---|---|
| `make capture` | Repite las pruebas y genera las capturas y el vídeo con FFmpeg y libx264 |
| `make music-check` | Compara seis segundos de la música de la ROM con la pista de referencia. Requiere FFmpeg, Python 3, NumPy y SciPy |
| `make assets` | Regenera y sustituye los recursos de `native/` a partir del atlas y del audio de `REF`. Se usó FFmpeg 9.1. Después, ejecuta `make all` |
| `make clean` | Elimina `build/`, incluida la copia aislada de SameBoy. Conserva los archivos de la versión publicada |

## Créditos y procedencia

El [proyecto de referencia](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/README.md) atribuye el juego de Windows de 1997 a SACHI SOFT / SAWAYAKAN Programmers y Satoshi Takenouchi. Este port adapta la reimplementación de física e IA de Kyutae Lee (gorisanson), así como el atlas, las voces, los efectos y la música de esa versión.

El [manifiesto del proyecto de referencia](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/package.json) indica `UNLICENSED`. Este proyecto es independiente y no está afiliado a los titulares de las marcas y personajes. La publicación no concede una licencia sobre materiales de terceros.
