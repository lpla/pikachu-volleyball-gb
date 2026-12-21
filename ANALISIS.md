# Pikachu Volleyball GB · Análisis de la versión 0.2.0

**Objetivo** — Recuperar el aspecto y el sonido de la referencia manteniendo el ritmo y la precisión del juego en la Game Boy original. La ROM usa GBDK-2020, C y ensamblador SM83 y funciona a la misma velocidad de procesador en DMG-B y CGB-E.

[Guía de juego y compilación](README.md) · [Mediciones](evidencia/checks.json) · [Registro de SameBoy](evidencia/sameboy.log) · [Vídeo](SameBoy.mp4)

![Secuencia inicial capturada en DMG-B y CGB-E](evidencia/portada.png)

## 1. Qué se ha tomado como referencia

El [proyecto de Kyutae Lee](https://github.com/gorisanson/pikachu-volleyball/tree/6bc096ad9e25137ae27eb536a6eac1d056be7506) reconstruye en JavaScript las físicas y la IA del título de Windows de 1997. El port parte de la versión de referencia, revisión `6bc096ad9e25137ae27eb536a6eac1d056be7506`. La prueba de equivalencia ejecuta directamente [physics.js](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/physics.js) en Node.js. El ejecutable de Windows quedó fuera de esa comparación.

Se ha dado prioridad al momento de cada contacto, los rebotes, el salto y la decisión de cada rival. Tras ello se han adaptado al cartucho los sprites, el terreno y el sonido de la [versión web](https://gorisanson.github.io/pikachu-volleyball/en/). El menú y el marcador están diseñados para la pantalla de la consola.

## 2. Pantalla y proporciones

El [lienzo de la versión web](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/main.js#L65-L66) mide 432 × 304, proporción 27∶19. Tanto Game Boy como Game Boy Color muestran [160 × 144 píxeles](https://github.com/gbdev/pandocs/blob/master/src/Specifications.md), proporción 10∶9. La diferencia se aprecia especialmente en la forma de la pelota y en el ángulo aparente de un remate.

| Alternativa | Efecto geométrico | Consecuencia |
|---|---|---|
| Ocupar 160 × 144 cambiando las escalas X e Y | El factor vertical supera al horizontal en un 27,9 % | La pelota se alarga y los saltos parecen más altos |
| Llenar la altura y conservar la proporción | Se necesitan 204,63 píxeles de ancho. Se pierde un 21,8 % del campo al centrarlo | Unos 47 píxeles originales quedan fuera a cada lado. Se ocultan jugadas junto a las paredes |
| Mover la cámara | Permite sprites mayores | Un desplazamiento rápido impide ver simultáneamente al rival y la zona de caída |
| **Ajustar al ancho y ampliar el paisaje** | **160 × 112 para el escenario y 16 líneas arriba y abajo** | **Se ve toda la pista y se completa el encuadre con cielo y orilla** |

La altura proporcional ideal es de 112,59 píxeles. Reservar 14 filas de 8 píxeles para el fondo deja una diferencia de 0,59 píxeles, alrededor del 0,53 %. Esa diferencia se absorbe en la decoración. Para las posiciones se usa **el mismo factor 10/27 en ambos ejes**, redondeado al píxel más próximo, y se desplaza el escenario 16 píxeles en vertical. La tabla de conversión se aplica al dibujar. El marcador se coloca sobre el cielo superior y la orilla se prolonga hasta la última línea de pantalla.

El motor conserva las unidades originales, incluso si dos posiciones cercanas se dibujan en el mismo píxel. Por ejemplo, avanzar seis unidades en horizontal equivale a unos 2,22 píxeles. Mover el personaje dos píxeles fijos cada paso acabaría haciéndolo un 10 % más lento. Guardar la coordenada completa evita esa deriva.

## 3. Elección de herramientas

| Opción | Ventaja concreta | Coste en este port | Decisión |
|---|---|---|---|
| [GB Studio](https://www.gbstudio.dev/docs/extending-gbstudio/engine-eject/) | Diseñar pantallas y secuencias visualmente. Permite extraer y editar el motor GBVM | Las colisiones propias, la predicción, el audio por interrupciones y el cable requerirían intervenir en el motor y mantener esos cambios | Útil para prototipos de interfaz. Aporta poco al núcleo de este partido |
| [GBDK-2020](https://gbdk.org/docs/api/docs_coding_guidelines.html) con SDCC | Compartir la lógica en C con el ordenador, depurarla contra JavaScript y controlar directamente los registros de la consola | El código generado para cálculos repetidos de 16 bits puede agotar el tiempo disponible. Hay que medir la ROM | **Elegido**, con ensamblador en las rutinas críticas |
| [RGBDS](https://github.com/gbdev/rgbds) | Control directo de instrucciones, secciones y ciclos para un desarrollo en ensamblador | Una reescritura completa exigiría volver a verificar cada regla y mantener por separado el modelo para las pruebas nativas | Sería razonable con un límite más estricto de ROM o CPU. Aquí se usa para compilar las ROM de arranque de SameBoy |

La comparación es de arquitectura y mantenimiento. Las mediciones corresponden a la implementación entregada. No se han cronometrado tres versiones distintas del juego.

La ROM se construyó con [GBDK 4.5.0](https://github.com/gbdk-2020/gbdk-2020/releases/tag/4.5.0) y SDCC 4.5.1. El ensamblador de la ROM usa la sintaxis de `sdasgb`. Se mantienen en C la puntuación, la entrada, los movimientos y la mayoría de las colisiones. [predict.s](src/predict.s) acelera las predicciones, [objects.s](src/objects.s) prepara los sprites y [sound.c](src/sound.c) contiene la rutina de audio por interrupción.

## 4. Equivalencia de físicas e IA

En [physics.c](src/physics.c) y [player.inc](src/player.inc) se conservan el orden y las comparaciones del código de referencia.

- Primero avanzan la pelota y su rotación. Después se decide y mueve J1, seguido de J2. Por último se resuelven los contactos en ese mismo orden. J2 puede observar el desplazamiento de J1 en el paso actual.
- La coordenada horizontal admite 432 y las paredes se prueban con el siguiente valor de X, por debajo de 20 o por encima de 432. Al tocar el suelo se fija Y en 252 y se invierte la velocidad vertical.
- La red tiene un caso frontera importante. La física efectiva incluye la altura 192 en el rebote superior. El predictor ordinario usa una desigualdad estricta y el de remate trata de otra forma el lateral. Se conservan las tres reglas y se invalida la predicción almacenada cuando corresponde.
- El contacto solo vuelve a producirse después de la separación. Se conserva el truncamiento de la división con signo al calcular la salida del balón. El remate puede tomar dos velocidades horizontales y tres direcciones verticales.
- Para reproducir las partidas se inyecta la misma secuencia pseudoaleatoria de 15 bits en ambos motores mediante [setCustomRng](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/rand.js). En partida individual la semilla depende del momento de inicio y del número de partida. En enlace es común y fija. La web emplea por defecto `Math.random()`, por lo que jugar sin fijar la semilla puede dar otra secuencia de decisiones.

### Por qué cabe en la CPU de la Game Boy original

Predecir dónde cae la pelota tras cada uno de los seis remates posibles costaba mucho más que mover los sprites. [El generador de tablas](tools/flight.mjs) calcula por adelantado la parte del vuelo que transcurre antes de un posible contacto descendente con la red y los desplazamientos de los tiros de velocidad 10 o 20. Son resultados discretos de las reglas del motor. El código vuelve al cálculo iterativo cuando un caso sale del dominio de las tablas. La predicción ordinaria se reutiliza mientras su resultado siga siendo válido.

La ROM emplea un cartucho MBC5 de 2 MiB sin RAM de guardado. Se ha dedicado a los gráficos de apertura el espacio que más tiempo de conversión ahorra durante la reproducción.

| Bancos de 16 KiB | Contenido |
|---|---|
| 0 | Rutinas fijas, lógica y controladores de interrupción |
| 1 | Atlas de partido, fuentes, números y opciones |
| 2 y 3 | Portada, sello inicial y tablas de fundido |
| 4–7 | Trayectorias verticales |
| 8–31 | Música y siete efectos en PCM |
| 32–63 | Tablas de predicción de remates |
| 64–117 | 432 páginas de 2 KiB para la animación de portada |
| 118–127 | Espacio libre |

## 5. Velocidad del juego y presupuesto de CPU

A velocidad normal el reloj es de 4.194.304 ciclos T por segundo. Un refresco dura 154 líneas de 456 ciclos, en total **70.224 ciclos T** o 17.556 ciclos máquina, aproximadamente 16,74 ms. El LCD funciona a 59,7275 Hz. Solo 10 líneas, 4.560 ciclos T, corresponden a VBlank. La lógica puede seguir procesándose durante el barrido visible. La escritura de datos de vídeo tiene restricciones propias. Véanse las [especificaciones](https://github.com/gbdev/pandocs/blob/master/src/Specifications.md) y el [ciclo de dibujo](https://github.com/gbdev/pandocs/blob/master/src/Rendering.md) de Pan Docs.

El [bucle de referencia](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/pikavolley.js) usa 25 pasos por segundo por defecto, con [opciones de 20 y 30](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/ui.js#L100-L109). Hacer avanzar las físicas en cada refresco aceleraría el juego normal unas 2,39 veces.

[main.c](src/main.c) suma `4389 × ritmo` a un acumulador por cada refresco y consume un paso al alcanzar 262.144, restando ese umbral y conservando el resto. A 25 Hz la imagen de una posición persiste dos o tres refrescos. A 30 Hz ocasionalmente se actualiza en dos refrescos consecutivos. La entrada se lee en cada refresco y se guardan las pulsaciones breves de acción. No se interpola la trayectoria. Se conservan 71 pasos de preparación inicial, 30 antes de otro saque y seis a 5 Hz en la cámara lenta entre puntos.

### Resultados del cartucho en SameBoy

Se usó [SameBoy](https://sameboy.github.io/) 1.0.5, revisión `ea667ad79aa28409f034b1fd6da7304e1844750d`, con las ROM de arranque libres, sin estados guardados y sin modificar el binario. El controlador [sameboy.c](tests/sameboy.c) envía pulsaciones de mando y observa eventos de la ROM. CGB-E funcionó en modo color y a velocidad normal. Se mantuvieron activados música y efectos.

| Modelo | Perfil | Refrescos | Pasos de física | P99 con física | Pico total | Margen en ciclos T |
|---|---|---:|---:|---:|---:|---:|
| DMG-B | Izquierda · 25 Hz · 15 puntos | 4.722 | 1.042 | 40.816 | 63.544 | 6.680 |
| CGB-E | Izquierda · 25 Hz · 15 puntos | 4.722 | 1.042 | 40.904 | 64.064 | 6.160 |
| DMG-B | Derecha · 20 Hz · libre | 4.551 | 1.434 | 40.564 | 49.692 | 20.532 |
| CGB-E | Derecha · 20 Hz · libre | 4.551 | 1.434 | 40.920 | 50.144 | 20.080 |
| DMG-B | CPU contra CPU · 30 Hz · 5 puntos | 9.343 | 4.291 | 46.312 | 64.144 | 6.080 |
| CGB-E | CPU contra CPU · 30 Hz · 5 puntos | 9.343 | 4.291 | 46.116 | 63.412 | 6.812 |

El intervalo más exigente medido en DMG-B necesitó **64.144 de 70.224 ciclos T**. Dejó 6.080 ciclos T, alrededor de 1,45 ms. En la primera versión el máximo de los mismos tres perfiles de DMG-B había sido de 64.976. El trabajo adicional de animación se reparte entre refrescos sin paso de física. Ha aumentado el tiempo medio de trabajo, especialmente por el oleaje y el cambio de tamaño de las nubes. El indicador utilizado para preservar el rendimiento es terminar a tiempo sin alterar la trayectoria ni la cadencia.

**Los seis perfiles sumaron 37.232 intervalos de partido sin saltos observados.** Las diferencias entre perfiles combinan ritmo, modo de juego y duración. Este resultado no es una garantía para todas las partidas posibles.

El tiempo se mide desde el evento de VBlank hasta que la ROM marca el fin de su trabajo de ese refresco. Incluye la transferencia de sprites y las interrupciones que ocurren dentro de ese intervalo. No incluye tareas de audio posteriores mientras se espera al siguiente refresco. Se cuentan la espera del saque, las pausas y los puntos. Se excluyen arranque, menú y carga de escenas. El P99 es el percentil 99 del tiempo total de los refrescos que ejecutan física. El pico se toma sobre todos los intervalos de partido. La prueba comprueba tanto el presupuesto de ciclos como la continuidad de los números de fotograma. Estos resultados describen las partidas ensayadas y no acotan matemáticamente todas las trayectorias posibles.

## 6. Pruebas de igualdad

| Prueba | Cobertura y resultado |
|---|---|
| C en el ordenador | 200.000 pasos repartidos entre cuatro combinaciones de jugadores y 50.000 predicciones específicas de caída, incluida la frontera de la red. Coincidieron con JavaScript tanto el cálculo iterativo como el acelerado en C |
| Cartucho en dos modelos | 13.534 pasos contrastados, 6.767 por consola. Los archivos de estado fueron idénticos byte a byte entre DMG-B y CGB-E para cada uno de los tres perfiles |
| Puntuación y pausa | El guion del lado izquierdo terminó 0–15. La demo terminó 5–1. El modo libre siguió sin tanteo al tocar el suelo. Cada prueba individual con mando incluyó 53 refrescos en pausa sin pasos de física |
| Cable serie emulado | Dos instancias, J1 DMG-B y J2 CGB-E durante 448 pasos, y el orden inverso durante 453. Ambos extremos coincidieron entre sí y con JavaScript. Se probaron negociación de 30 Hz y 10 puntos, pausa y detección de desconexión |

[oracle.mjs](tests/oracle.mjs) lee el módulo original y expone dos funciones internas para las pruebas aisladas. Reproduce los mandos humanos, la máscara de CPU, la semilla y los eventos de saque y final. Compara **51 campos por paso**, incluidos posición, velocidades, contactos, animaciones, decisiones de la CPU, rotación, predicción y estado del generador. El motor de referencia decide las entradas de la IA por sí mismo. No hubo discrepancias en las pruebas. Los marcadores y tiempos de transición se comprueban aparte en [check.mjs](tests/check.mjs). Esta prueba no certifica por sí sola el flujo completo de las pantallas del navegador.

En [cable.c](tests/cable.c) se conectan dos núcleos del emulador a nivel de bit. Los 901 pasos se cuentan una vez por pareja. La comunicación añade un paso de latencia a ambos jugadores. Los ensayos de sincronía y desconexión son independientes de las mediciones de tiempo de la tabla.

## 7. Portada y animación de la pista

[La secuencia web](https://github.com/gorisanson/pikachu-volleyball/blob/6bc096ad9e25137ae27eb536a6eac1d056be7506/src/resources/js/view.js) marca los 165 pasos del sello, el pulso del emblema, la entrada lateral del rótulo, su compresión y el desplazamiento del mosaico. [opening.mjs](tools/opening.mjs) convierte los elementos del atlas a patrones de dos bits por píxel. Para el sello, se elige la paleta que mejor aproxima el color de cada bloque de 8 × 8. En DMG se usan los mismos patrones con cuatro intensidades.

[front.c](src/front.c) comparte 112 patrones de créditos y controles entre las dos páginas. Cada actualización prepara 126 patrones dinámicos en la página oculta durante los periodos de borrado horizontal. Un cambio de direccionamiento del fondo presenta la página completa en el refresco siguiente. La portada interactiva permite saltar la introducción y separa el acceso a los ajustes. Los botones 1P y 2P adaptan las opciones japonesas a los mandos de la consola. La animación se detiene brevemente al reproducir el sonido del cursor.

El ensayo de la introducción alterna las dos opciones y empieza una partida. Los dos modelos entraron en la animación, el menú interactivo, la transición y la pista en los refrescos **396, 570, 695 y 768** respectivamente. Hubo 757 intervalos medidos de interfaz por consola, sin saltos. El ensayo incluye otros 42 pasos de física por consola, fuera de las seis filas del apartado 5.

![Instante del partido capturado en los dos modelos](evidencia/comparativa.png)

Durante el partido se cargan 240 patrones de objetos y 140 de fondo. Son 380 de los 384 que permite la VRAM de DMG. Se conservan 28 poses de 24 × 24 por jugador, las rotaciones de la pelota de 16 × 16 y los dos niveles de estela. El destello de un remate reutiliza los objetos de la estela cuando atraviesan la posición de impacto. En las pruebas se alcanzaron 36 objetos por pantalla y 10 por línea. Los [límites de hardware](https://github.com/gbdev/pandocs/blob/master/src/OAM.md) son 40 y 10. En las coincidencias que podrían saturar la línea se omite la segunda estela.

La arena, las olas y tres tamaños de nube se actualizan con grupos de seis patrones. El marcador usa la numeración inclinada del atlas, sin cero a la izquierda. Los carteles de inicio y final crecen y decrecen por etapas. Los cambios de paleta y de cartel se separan para evitar que coincidan sus costes máximos durante los saques.

### Control de las líneas de barrido

Un ensayo intermedio en CGB-E reveló una línea de nube desplazada mientras se mezclaban las voces y los impactos. El contador de refrescos perdidos seguía a cero. La rutina de sonido retenía la CPU hasta seis líneas y retrasaba el cambio de desplazamiento horizontal. La versión final permite que la interrupción de pantalla se ejecute en cuanto termina la escritura de la RAM de onda, antes de calcular el siguiente bloque de sonido.

Se registraron **148.952 escrituras del registro SCX** durante los seis perfiles. Todas quedaron en bandas sin detalle de imagen. El máximo retraso observado fue de 1 línea. La prueba falla si un cambio invade los números, las nubes, un cartel o el paisaje.

## 8. Sonido

[sound.c](src/sound.c) entrega al canal de onda el paquete ya preparado al principio de cada interrupción de temporizador. Después genera el siguiente. El canal reproduce 32 muestras de cuatro bits por paquete, con 256 paquetes por segundo. El conversor corrige la polaridad del DAC y distribuye el error de cuantificación entre muestras vecinas.

La música, una voz y un impacto pueden sonar a la vez. En los tres guiones de una consola se registraron **39 pasos en los que se solicitaban a la vez una voz y un impacto**. Se usan dos cursores independientes, de modo que un remate no sustituye la orden de reproducir la voz.

[La prueba de música](tests/music.py) alinea una captura de seis segundos de la música aislada en DMG-B con la pista de referencia. La correlación normalizada de las formas de onda fue de 0,889 en banda completa y de 0,946 al filtrar ambas a 3.700 Hz. El [resultado numérico](evidencia/music.json) sirve para comprobar que la pista está presente y avanza al ritmo esperado. No mide la calidad percibida de las voces ni de la mezcla durante un partido.

## 9. Límites y reproducción

- El sonido a 8.192 Hz es mono. El mezclador reduce precisión al combinar fuentes y permite una voz y un impacto simultáneos. Una voz nueva puede sustituir a otra voz.
- Se han adaptado las paletas, la tipografía, la selección de jugadores y el tamaño de los carteles. Las nubes, el oleaje y la escala de los efectos usan secuencias discretas de animación. El movimiento de fondo no consume números aleatorios del motor de física.
- Las pruebas se realizaron en SameBoy. No se ha verificado el contraste, la persistencia del LCD, el altavoz ni el cable serie de una consola real.
- El [archivo de trazas](evidencia/trazas.zip) incluye los CSV y los estados de los seis perfiles, de la introducción en ambos modelos y de los cuatro extremos de las pruebas de enlace. En los CSV, `elapsed` y `physics` se expresan en ciclos T. En los registros, `N`, `S`, `W` y `T` identifican partida, saque, victoria y paso. El orden de campos está en [record.h](tests/record.h).
- [El vídeo](SameBoy.mp4) combina dos grabaciones de SameBoy con un corte durante el fundido. La primera recorre la introducción y el menú, y la segunda reproduce una demo a 30 pasos de física por segundo. Se conserva la frecuencia nativa de refresco. La imagen se amplía cuatro veces por vecino más próximo. El audio de CGB-E tiene una ganancia de 9 dB y un breve fundido de salida en la edición.

La [guía](README.md) explica cómo compilar y repetir las mediciones. La huella SHA-256 de la ROM de publicación es `be6e062d4efbc5271cd04c33f9bead7722b6e1c4ca82e0ecc2f06714afeb242a`.
