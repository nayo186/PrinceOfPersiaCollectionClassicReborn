# Errores arreglados

Cada error: qué pasó, por qué, cómo se arregló y cómo se comprobó.

## 2026-12-12: no compilaba el primer `main.cpp` (`SDL_main` con dos cuerpos)

- **Qué pasó**: `error C2084: la función 'int SDL_main(int,char *[])' ya tiene un cuerpo`.
- **Por qué**: se puso `#define SDL_MAIN_USE_CALLBACKS 0` para *no* usar el
  modo de SDL con funciones de llamada. SDL solo mira si esa palabra está
  definida, no su valor, así que el `0` lo activaba.
- **Arreglo**: quitar esa línea.
- **Comprobado**: compila, y la ventana se abre con su título y se cierra
  con código 0.

## La puerta de salida no sonaba al abrirse (2026-12-12)

- **Qué pasaba**: al abrir la puerta de salida (y al cerrarse detrás del
  príncipe al empezar un nivel) no se oía nada.
- **Por qué**: su sonido (el 15, en `DIGISND3.DAT`) tiene `0x81` como tipo y
  no `1`. Nuestro cargador solo aceptaba el `1` exacto y lo dejaba fuera. El
  original (`play_sound_from_buffer`, `1cc8:6698`) solo mira los bits bajos:
  bit 0 digitalizado, bit 1 MIDI.
- **Arreglo**: el tipo se mira por sus bits, como el original. Además,
  `animate_leveldoor` (`1000:8ff1`) cambia si ese sonido se puede cortar
  (no al abrirse, sí al cerrarse); ahora la tabla de «se puede cortar» es
  una copia que el juego puede cambiar.
- **Comprobado**: la prueba del nivel 1 pide el 15 y el 14 al cerrarse la
  puerta; falta oírlo jugando.

Nota: mientras suena la música de victoria no se oyen las pisadas. Es igual
en el original: esa música (37) no se deja cortar (`DS:25ec`) y tiene la
prioridad más alta (`DS:2626`), y `play_next_sound` (`1000:14bf`) no empieza
nada mientras suena.

## El príncipe de la demostración chocaba con una pared invisible (2026-12-13)

- **Qué pasaba**: en la demostración (nivel 0) el príncipe echaba a correr y
  salía despedido hacia la derecha, fuera de la habitación, y moría.
- **Por qué**: al empezar un nivel el original borra lo que recuerda de las
  paredes del cuadro anterior (`clear_coll_rooms`, `1000:5db5`: las
  habitaciones de las filas a `-1`). Nosotros no lo hacíamos, y el primer
  cuadro de carrera (el príncipe empieza a correr justo al acabar de girarse)
  comparaba con datos vacíos: la habitación 0 (fuera del nivel, que cuenta
  como pared) parecía una pared nueva a su lado.
- **Arreglo**: `Play::clear_coll_rooms` en el arranque del nivel, como
  `play_level` (`1000:4ccc`).
- **Comprobado**: la demostración corre, salta los pinchos, lucha con el
  guardia y sale por la habitación 24; los niveles 1 a 14 arrancan bien.

## La victoria se quedaba en negro (2026-12-13)

- **Qué pasaba**: tras la escena del final la pantalla se quedaba negra.
- **Por qué**: si la partida empezaba en el nivel 14 (pruebas) el título no
  estaba cargado; y después de la página de la victoria los colores del
  palacio no se ponían.
- **Arreglo**: el título se carga antes de la victoria y su paleta se pone
  al dibujar la página, como hace `load_title_images`.
- **Comprobado**: con capturas, página de la victoria, palacio, Salón de la
  Fama.

## Huecos negros en los muros en CGA (2026-12-13)

- **Qué pasó**: en CGA faltaban trozos de muro (huecos negros donde en VGA
  y EGA hay ladrillos).
- **Por qué**: cada muro usa una pieza según cómo se une con sus vecinos
  (`alter_tile`, `1000:ba5a`); en CGA el juego no lo calcula y da a todos la
  variante 3, porque `CDUNGEON.DAT`/`CPALACE.DAT` solo traen esa pieza.
  Nosotros usábamos la variante de VGA, que en CGA no existe.
- **Arreglo**: en CGA, los muros se dibujan con la variante 3
  (`wallVariant` en `roomRenderer.cpp`), sin tocar el nivel (el cambio de
  modo sigue siendo inmediato).
- **Comprobado**: capturas de las habitaciones 6 y 1 del nivel 1, del 2 y
  del palacio (nivel 4) en CGA: muros completos.

## Sin escenas de la princesa en la 1.0 (2026-12-13)

- **Qué pasó**: con la 1.0, al pasar a los niveles 4, 6, 8, 9 y 12 no salía
  la escena de la princesa (la del nivel 2 sí).
- **Por qué**: la tabla de escenas (`DS:10b2` en la 1.3) guarda punteros al
  código, que en la 1.0 son otros; por eso, al comparar los datos de las dos
  versiones byte a byte, el tramo `10ba`-`10e6` salía distinto y quedó fuera
  de la traducción de direcciones. Las entradas desde el nivel 2 leían 0.
- **Arreglo**: el tramo `0c51`-`2a78` va entero con el mismo desplazamiento
  (−274); los valores se convierten a los de la 1.3 en
  `cutsceneBeforeLevel`.
- **Comprobado**: capturas saltando de nivel con Shift+L desde los niveles
  1, 3, 7, 8 y 11 de la 1.0: sale cada escena y después el nivel.


## Super Nintendo: los cuadros de la princesa y de los guardias salían de la tabla del príncipe (2026-12-15)

- **Qué pasó**: en las escenas, la princesa salía arrodillada y con otro
  dibujo en vez de de pie junto al reloj de arena.
- **Por qué**: `getFrameInfo` solo leía la tabla de cuadros del príncipe
  (`02:8000`). La ROM (`01:b1cf`) usa otra tabla según el personaje: la
  princesa y Jaffar `02:870e`, el ratón `02:8ae0`, otros IDs las suyas, y los
  guardias `02:85a0` para sus cuadros de espada (0x96-0xbd). También los
  guardias usaban por error la del príncipe en esos cuadros.
- **Arreglo**: `Play::getFrameInfo` elige la tabla como `01:b1cf`.
- **Comprobado**: la escena antes del nivel 2 es igual píxel a píxel que en
  Mesen; la del principio (escena 0), igual salvo las llamas (al azar); la
  prueba del príncipe en el nivel 1 sigue igual; un guardia peleando en el
  nivel 2 se ve bien.


## Super Nintendo: al trepar por arriba se pasaba a la habitación de abajo (2026-12-15)

- **Qué pasó**: en partida, una muerte sin motivo; la demostración se separaba
  de la de la consola: al trepar fuera de la habitación por arriba, el
  príncipe aparecía en la de abajo y caía.
- **Por qué**: `cutCheck` subía solo con la fila 0. La ROM (`01:82a5`)
  resta 1 y mira el signo: sube con la fila 0 y también con la −1 (la que
  tiene el príncipe al trepar por encima del techo).
- **Arreglo**: `int8_t(fila - 1) < 0` como la ROM.
- **Comprobado**: la demostración (nivel 0x15) pasa por las mismas
  habitaciones que en Mesen (1, 2, 3, 0x0d, 0x0e...); la prueba del
  príncipe en el nivel 1 sigue igual; nadie muere quieto en los niveles 1-20
  salvo los dos que lo hacen también en la consola (10: hay que agarrarse
  al caer; 15: un guardia al lado).

## Super Nintendo: el menú tras una partida salía con dibujos rotos (2026-12-15)

- **Qué pasó**: al volver al menú tras jugar, el balcón salía hecho cuadros
  de colores.
- **Por qué**: la ROM borra toda la memoria de vídeo y los sprites antes de
  esa pantalla (`00:9b4e` → `00:9e0b`); nosotros no, y quedaban los gráficos
  del nivel.
- **Arreglo**: `Console::clearVideo` como `00:9e0b`, llamado al abrir la
  pantalla del menú.
- **Comprobado**: GAME END desde Select → el menú igual que tras el
  principio.

## Super Nintendo: puertas de entrada y salida siempre abiertas (2026-12-15)

- **Qué pasó**: la puerta por la que se entra al nivel no se cerraba y la de
  salida no se veía abrirse.
- **Por qué**: la ROM dibuja las puertas aparte al montar cada casilla: una
  lista de las casillas a las que llega cada puerta (`00:c09d`) y su dibujo
  bajado según su estado (`00:e928`, `00:e98a`). No estaba hecho.
- **Arreglo**: `doorFlag` y `drawDoorPart` en `room.cpp`.
- **Comprobado**: el entrenamiento 1 cierra su puerta como en Mesen.

## Super Nintendo: más cosas que no hacía la ROM así (2026-12-15)

- Los botones de las acciones se volvían a los de fábrica en cada nivel; la
  ROM solo lo hace al encender (`00:aa09`). Ahora, en `Menus::powerOn`.
- El punto de control (`$0627`) y el tiempo del nivel (`$054b`) no se
  borraban al pasar de nivel (`01:f769`). Ahora sí.
- El registro (`play.log`) solo guardaba la cabecera: se reescribía en cada
  línea. Ahora añade.


## Super Nintendo: las puertas de paso dejaban al príncipe en el mismo sitio (2026-12-15)

- **Qué pasó**: en el nivel 15, al entrar en una puerta de paso, el príncipe
  se colocaba a la izquierda de la puerta y salía en la misma habitación.
- **Por qué**: la ROM (`01:a3be`) mira la casilla bajo los pies, la de detrás
  y la de delante una tras otra, y cada consulta deja su columna en `$04cd`;
  nosotros consultábamos las tres primero, y `$04cd` era siempre la de la
  última. Además el salto a la puerta pareja (`01:8519`) no estaba hecho.
- **Arreglo**: `standUp` mira cada casilla justo al leerla; `moveToRoom`
  hace `01:8519` con `00:ee57`.
- **Comprobado**: nivel 15, habitación 5 (`--level 15 --room 5 --start`),
  arriba ante la puerta: sale por su pareja en la habitación 15, columna 6.

## Super Nintendo: la pantalla quedaba blanca en el viaje del final (2026-12-15)

- **Qué pasó**: tras el nivel 15 del viaje, la pantalla se ponía blanca y ya
  no se veía el resto.
- **Por qué**: el destello (al juntarse con la sombra) cambia el color 0 y
  las capas de la pantalla durante un cuadro, y lo deshace el cuadro
  siguiente del nivel; el viaje cortaba el nivel justo en ese cuadro y nadie
  lo deshacía.
- **Arreglo**: `Play::endFlash`, también al terminar `Play`.
- **Comprobado**: `--scene 10`: los diez niveles se cierran como en Mesen.

## Super Nintendo: el viaje del final se separaba de Mesen (2026-12-15)

- **Qué pasó**: en el viaje (niveles jugados solos) el príncipe acababa en
  otro sitio que en Mesen.
- **Por qué**: faltaban cosas que cambian los turnos o el azar: la lista de
  memoria que la ROM borra al empezar el nivel (`01:ed6f`, con la semilla
  del azar `$0524`), la espera de los bordes (`$055d`, `01:8122`), el espejo
  del nivel 4 (`01:9a74`, `01:d147`), el fondo que se mueve (`02:b6b6`,
  `02:b773`, que también saca números al azar) y el dibujo de rejas de los
  niveles altos (`$0580`, `01:f946`).
- **Arreglo**: todo eso hecho como en la ROM.
- **Comprobado**: con los turnos de Mesen (memoria de `$0400` en cada
  `01:eee3`), los niveles 0, 2, 4, 5, 8, 0a y 0c iguales turno a turno en el
  príncipe, la sombra, las fuerzas y el azar.

## Super Nintendo: el príncipe no salía de la habitación en la demostración (2026-12-15)

- **Qué pasó**: en la demo el príncipe no pasaba a la habitación de al lado,
  se salía del mapa y el programa iba lentísimo.
- **Por qué**: el aviso «redibujar la habitación» (`roomChanged_`) sirve
  tanto para otra habitación como para una casilla que cambia; al ponerle
  lo que solo hace la ROM al cambiar de habitación (`01:f699`: pantalla en
  negro, espera de los bordes `$055d` = 2, lista del fondo animado), una
  casilla que cambiaba en cada turno dejaba la espera siempre en 2 y nunca
  se miraban los bordes.
- **Arreglo**: un aviso aparte, `newRoom_`, solo para otra habitación.
- **Comprobado**: la demo entera igual que Mesen (553 cambios del príncipe),
  el viaje del final y las puertas de paso, otra vez.

## Launcher: cambiar de versión tardaba cada vez (2026-12-15)

- **Qué pasó**: al pulsar MS-DOS o Super Nintendo, el launcher se quedaba
  parado un rato cada vez, aunque las carpetas ya estuvieran elegidas.
- **Por qué**: en cada cambio borraba la pantalla de título de la versión y
  volvía a arrancar el juego para que la dibujara, esperando sin enseñar
  nada.
- **Arreglo**: la imagen de cada versión se hace una vez y se guarda; solo
  se rehace si cambia su carpeta.
  Mientras se hace (la primera vez), el recuadro dice «Cargando su pantalla
  de título…»: se enseña ese cuadro antes de pedírsela al juego.
- **Comprobado**: `--test-version snes` con la carpeta de la ROM enseña su
  título.

## Super Nintendo: los botones del mando de Xbox cambiados (2026-12-15)

- **Qué pasó**: con un mando de Xbox, la A hacía lo de la B de la consola y
  la X lo de la Y (y al revés); el paso con cuidado (SPECIAL, en la A de la
  consola) quedaba en la B del mando y parecía que no existía.
- **Por qué**: los botones iban por su sitio, como en el mando de Super
  Nintendo (A a la derecha, B abajo), y el de Xbox los tiene al revés.
- **Arreglo**: cada botón por la letra que lleva (SDL da la etiqueta de cada
  botón); los de PlayStation como los de Xbox.
- **Comprobado**: compila; falta la prueba con el mando.

## Super Nintendo: ningún botón hacía nada al jugar desde el título (2026-12-15)

- **Qué pasó**: al empezar la partida desde el menú del título, A (el paso
  con cuidado), B, X e Y no hacían nada; el príncipe solo corría.
- **Por qué**: al salir el logo de Konami se borraba toda la memoria de la
  consola, también lo que hace cada botón (`$0e1d`), el sonido, los mejores
  tiempos y la contraseña (`$106e`-`$10c8`). Con `--level` no se pasa por
  el logo, por eso las pruebas no lo veían. Al cerrar se guardaba esa
  memoria vacía en `memory.bin`.
- **Arreglo**: el borrado del logo respeta esas dos zonas.
- **Comprobado**: título → menú → GAME START, A + derecha da el paso corto;
  la demo sigue igual que Mesen.

## Super Nintendo: no se oían los pasos (2026-12-15)

- **Qué pasó**: al correr (y al aterrizar, agacharse...) no sonaba nada.
- **Por qué**: la orden `tap` (`f2`) de las secuencias de movimiento nunca
  se hizo: se saltaba su número.
- **Arreglo**: como la ROM (`01:966b`): cada número de 1 a 0x0d da un efecto
  (0x0e, 0x0a, 0x02, 0x0f, 0x10, 0x17, 0x18, 0x1a, 0x0b, 0x2a, 0x28, 0x29,
  0x14) y marca `$0520`; el 0 solo marca.
- **Comprobado**: grabando una carrera en el nivel 1 suena cada paso; la demo
  sigue igual que Mesen.

## Super Nintendo: restos del título en la habitación de la princesa (2026-12-15)

- **Qué pasó**: con la ROM japonesa, la habitación de la princesa de la
  historia salía con trozos de letras y dibujos sueltos en la capa de texto.
- **Por qué**: el logo, el título, los jardines, el salón y la escena de la
  princesa (`02:d0d4`) empiezan en la ROM borrando la memoria de vídeo
  (`00:9b4e`), y en los nuestros faltaba. En la americana lo que quedaba no
  se veía; en la japonesa, el texto de la historia ocupa otra parte de la
  memoria y quedaba a la vista.
- **Arreglo**: `Console::clearVideo()` en esos cinco sitios, como la ROM.
- **Comprobado**: la habitación limpia e igual que Mesen (cuadros 5820, 7320
  y 7680); la americana, el arranque entero y la demo, sin cambios.

## Super Nintendo: el menú japonés se movía sin parar (2026-12-16)

- **Qué pasó**: con la ROM japonesa, si se saltaba el logo de Masaya con un
  botón, el fondo del menú (y de lo que viniera después) se desplazaba sin
  parar.
- **Por qué**: el logo mueve las estrellas solas cada cuadro. La ROM solo
  hace ese movimiento mientras `$0215` lo permite (`00:a4aa`), y cada ajuste
  de pantalla (`00:9b87`) pone `$0215` a 0. Nosotros lo parábamos solo al
  acabar el logo entero, y al saltarlo no se llegaba ahí.
- **Arreglo**: `Console::screenPreset` para el movimiento como la ROM; el
  logo ya no lo para él mismo.
- **Comprobado**: saltando el logo, el menú queda quieto como en Mesen
  (cuadro 900); el logo y el título sin saltar, igual que antes; las demos de
  las dos ROM, iguales que Mesen.

## Super Nintendo: con FPS 60 no pasaba de unas 40 imágenes por segundo (2026-12-16)

- **Qué pasó**: con FPS 60, pantalla completa y SCALE4X, el contador de la
  barra de juegos de Windows no llegaba a 40 (en la compilación Debug).
- **Por qué**: dos cosas. Hacer una imagen de la consola tardaba 18,9 ms en
  Debug (4,4 en la normal): cada imagen preparaba 10 tablas nuevas, leía cada
  punto de los fondos por separado, miraba las ventanas de la consola hasta
  11 veces por punto y recorría los sprites escondidos fuera de la pantalla.
  Y el reparto de imágenes esperaba a la hora exacta: con la sincronía
  vertical, una imagen que llegaba un pelo antes perdía su refresco.
- **Arreglo**: `SnesPpu::render` con sus tablas guardadas, las baldosas leídas
  de 8 en 8, las ventanas una vez por línea (`lineWindows`), los sprites de
  fuera saltados y punteros directos en los bucles (en Debug cada acceso
  comprobado costaba mucho). xBRZ compilado optimizado también en Debug
  (`ThirdParty/xBRZ/CMakeLists.txt`). Medio margen al repartir las imágenes
  (también en DOS).
- **Comprobado**: `--test-speed`: la imagen, 5,1 ms en Debug y 1,8 en la
  normal; SCALE4X 3 y 0,9 ms; xBRZ 15 y 4,8 ms. 1.169 capturas (demos de las
  dos ROM, historia, final, niveles, menú) idénticas punto por punto a las de
  antes; las demos, 554 de 554.

## Super Nintendo: con FPS el príncipe temblaba al cambiar de movimiento (2026-12-16)

- **Qué pasó**: con FPS 60, al empezar a correr, parar o girarse, el
  príncipe daba un pequeño tirón.
- **Por qué**: tras estar quieto, el deslizamiento de un paso se repartía en
  8 cuadros en vez de 4; al llegar el paso siguiente a mitad de camino, el
  dibujo saltaba a su sitio. Además la altura se seguía por el punto más bajo
  del dibujo, que sube y baja con los pies.
- **Arreglo**: cada paso sale de donde se veía el dibujo y dura lo que pasó
  desde el anterior (un turno tras estar quieto); la altura, la del juego
  (`CharY`).
- **Comprobado**: corriendo, parando, girándose, agachándose, volviendo y
  saltando: sin FPS 35 tirones de más de 3 puntos; con FPS ninguno (el paso
  mayor, 2 puntos) y sin idas y vueltas. Las demos, 554 de 554.

## Super Nintendo: el menú de Select a veces no se veía, o se quedaba pegado (2026-12-16)

- **Qué pasó**: al pulsar Select en un nivel, a veces no salía nada (el
  juego quedaba quieto) y, otras veces, el menú se quedaba en pantalla
  aunque se cerrara.
- **Por qué**: en la ROM el menú (`00:8f0a`) corre dentro del turno, que
  sigue al cerrarlo. Nosotros abríamos el menú y el resto del turno seguía en
  el mismo cuadro: si había un letrero («LEVEL 1», «120 MINUTES LEFT»)
  pendiente, `sendBanner` lo mandaba a la memoria de vídeo encima del menú,
  y su dibujo (en la misma reserva `7e:f800` que usa el menú para quitarse)
  mezclaba los dos. Se vio leyendo la memoria del juego abierto: el menú
  estaba abierto y la consola, bien; el registro de juego (nuevas líneas de
  Select, Start, pausa, menú y foco) mostraba que se abría y cerraba.
- **Arreglo**: al abrirse el menú de Select (o la prueba de sonido desde la
  pausa) el turno se corta y sigue en el cuadro siguiente al cierre.
- **Comprobado**: empezando desde el menú del título y pulsando Select en
  cada turno entre los cuadros 320 y 560 (con los letreros): antes, 5 veces
  sin menú; ahora el menú sale siempre, y al cerrarlo desaparece siempre.
  Las demos, 554 de 554.


## Super Nintendo: sin poder elegir tras cambiar el botón A del mando (2026-12-16)

- **Qué pasó**: en la página nueva del mando, el usuario le dio a su botón A
  el Start de la consola (`pad=11,…`); ningún botón daba ya A y no podía
  elegir nada en los menús para deshacerlo.
- **Por qué**: los menús leían el mando con los cambios hechos, también los
  de OPTION, que es donde se arreglan.
- **Arreglo**, como en el menú de DOS: dentro de OPTION el teclado y el
  mando se leen siempre como al principio (`consoleButtons(true)`), y el
  ratón elige líneas con un clic en los menús del título y de Select y en
  todas las páginas de OPTION.
- **Comprobado**: con clics de prueba (`--test-control "t:c:x:y"`) desde el
  menú del título y desde el de Select se llega a la página del mando, se
  elige un botón («??? 3») y RESTORE. Las demos, 554 de 554.

## Linux: «Examinar…» del launcher no hacía nada (2026-12-16)

- **Qué pasó**: en Linux (WSL) el botón de elegir carpeta no abría nada.
- **Por qué**: fuera de Windows el diálogo propio devuelve «nada elegido» y
  el comentario decía que entonces se usaba el de SDL, pero el código nunca
  lo llamaba.
- **Arreglo**, como en AITD4: fuera de Windows, `SDL_ShowOpenFolderDialog`
  (el diálogo del escritorio, por su portal o por zenity), que contesta
  desde otro hilo; el bucle del launcher recoge la carpeta elegida y la usa
  para la versión con la que se pidió.
- **Comprobado**: compila en Windows (que sigue con el del Explorador) y en
  Linux; la prueba con el diálogo, del usuario en WSL.

## Linux: el sonido de Super Nintendo se entrecortaba (2026-12-16)

- **Qué pasó**: en WSL la música y los efectos de Super Nintendo sonaban a
  cortes.
- **Por qué**: el sonido de cada cuadro se fabrica en el bucle del juego y
  la salida lo recoge desde su hilo sin ninguna reserva. En Windows la
  salida pide trozos pequeños y siempre había bastante; en Linux pide
  trozos mucho mayores de una vez, faltaba sonido y el resto se rellenaba
  con silencio.
- **Arreglo**: una reserva del doble de lo más que la salida haya pedido de
  una vez (entre 2 cuadros y 1/4 de segundo); el sonido empieza, y vuelve a
  empezar si se acaba, cuando la reserva está hecha.
- **Comprobado**: la demo sigue igual (554 de 554) y la grabación de prueba
  suena; la prueba de oído, del usuario en WSL.

## El actualizador no actualizaba las traducciones (2026-12-17)

- **Qué pasó**: al actualizar desde el launcher se cambiaban los programas,
  pero no la carpeta `Languages` (ni `licenses`): una traducción corregida
  en una versión nueva no llegaba a quien actualizaba.
- **Por qué**: el actualizador solo reemplazaba los archivos sueltos de
  arriba del paquete y se saltaba todas las carpetas (para no tocar `Game`,
  donde está la copia del jugador).
- **Arreglo**: `Languages` y `licenses`, que vienen enteras de nosotros, se
  actualizan archivo por archivo como los programas (lo viejo a
  `Update\old`, todo o nada); un archivo que añadió el jugador allí se
  queda; `Game` y `UserData` nunca se tocan.
- **Comprobado**: una copia de las funciones compilada aparte, sobre una
  carpeta de juego de mentira: cambia programas, traducciones y licencias,
  conserva una traducción del jugador, no toca `Game` ni `UserData`, guarda
  lo viejo; con un fallo provocado, todo queda como estaba.
- **Ojo**: la actualización la hace el launcher que ya está instalado, así
  que el arreglo sirve desde la actualización que haga un launcher que ya
  lo tenga (desde 0.0.5 hacia la siguiente).
- **Reparación** (2026-12-22): quien actualizó a la 0.0.5 desde la 0.0.4 o
  antes se quedó con los programas nuevos y las traducciones viejas (le
  pasó al usuario en su carpeta de prueba). El launcher nuevo, que sí llega
  porque es un archivo de arriba, compara `Languages` con la lista de la
  suya (la pone CMake al compilar, de `languages/`); si falta alguno,
  descarga el paquete de su misma versión y repone `Languages` y
  `licenses` (`updaterStartRepair`), una sola vez por versión (`repaired=`
  en `launcher.ini`). Comprobado con un launcher marcado 0.0.5 sobre el
  paquete 0.0.5 sin sus traducciones de FM Towns y Super Nintendo ni una
  licencia (`--test-repair`): las repuso en 1,4 s desde GitHub.

## Super Nintendo: los sonidos llegaban tarde (2026-12-21)

- **Qué pasó**: en Windows, el sonido de mover el cursor de un menú o el
  de la caída del príncipe se oía un rato después de verlo.
- **Por qué**: el arreglo de Linux (la reserva de sonido) dejó acumular
  hasta medio segundo de sonido esperando (antes, 1/8), y la reserva se
  medía por el trozo más grande que la salida pidió en toda la partida. Si
  el juego fabrica sonido un poco más rápido de lo que se oye, se amontona,
  y cada sonido nuevo espera detrás de todo lo acumulado.
- **Arreglo**: la reserva sigue lo que la salida pide últimamente (un
  pedido grande se olvida poco a poco) y nunca se guarda más del doble de
  la reserva: lo que sobra se tira.
- **Comprobado**: las demos siguen iguales (554 de 554, EE. UU. y Japón),
  la grabación de prueba suena; compila en Windows y Linux. La prueba de
  oído, del usuario.

## FM Towns: la ventana del nombre se quedaba detrás del menú (2026-12-21)

- **Qué pasaba**: al elegir «Registrar nombre» (en el menú del título o en
  el del juego), la ventana para escribirlo aparecía y el menú se volvía a
  dibujar encima, sin dejar escribir.
- **Por qué**: el original, mientras se escribe, da el nombre por acabado si
  el botón A (o B) del mando está apretado: lee el mando tal cual
  (`2810:2076`). En la máquina, dibujar la ventana tardaba lo suficiente
  para que el jugador ya hubiera soltado el botón con el que eligió; aquí
  se dibuja al instante, y ese botón (Enter o Espacio) seguía apretado.
- **Arreglo**: antes de empezar a escribir se espera a que se suelten A y B
  (`Menus::typeName`).
- **Comprobado**: con Espacio apretado medio segundo al elegir la opción,
  la ventana se queda delante, esperando el nombre (captura). La prueba
  con el teclado, del usuario.

## FM Towns: la música del CD con un `.cue` de «INDEX 1» o de varios archivos (2026-12-22)

- **Qué pasaba**: con solo el `.cue` (sin el `.ccd`) y escrito `INDEX 1`
  en vez de `INDEX 01` (el del usuario), o con un `.bin` por pista, el
  juego se reconocía y se jugaba, pero la música del CD no sabía dónde
  empezaba cada pista o no la encontraba. Una `.iso` ni se reconocía.
- **Por qué**: se buscaba el texto exacto `INDEX 01 `, y solo se leía el
  primer archivo que nombraba el `.cue`; el launcher solo buscaba `.cue` y
  `.ccd`.
- **Arreglo**: el número del `INDEX` se lee como número; cada pista guarda
  su archivo (y, si es `.wav`, dónde empieza su sonido) y la música la lee
  de él; las `.iso` se aceptan, sin música, con aviso en el launcher.
- **Comprobado**: imágenes hechas de la del usuario (`.cue` solo, un `.bin`
  por pista con su pausa delante, `.iso` con pistas `.wav`, `.iso` sola):
  dos minutos de sonido iguales byte a byte que con el `.ccd`; el launcher
  las reconoce todas.

## Prince of Persia 2: los cuerpos de los muertos encima de todo (2026-12-22)

- **Qué pasaba**: en los tejados, el guardia muerto se quedaba dibujado en el suelo, y varios se amontonaban unos encima de otros y encima del borde.
- **Por qué**: el original no dibuja el cuerpo de los muertos en los tejados (`12dc:15ae` con `12dc:1a64`: su rectángulo a cero; solo la espada); faltaba. Tampoco caían hacia atrás por el borde (`3e49:00fc`).
- **Arreglo**: `Play::notSeen` y `Play::fallsBackDead` (secuencia 0xb9), como el original.
- **Comprobado**: capturas de la demostración (el cuerpo desaparece, como en el vídeo del usuario).

## Prince of Persia 2: el guardia golpeaba el aire para siempre al empezar el nivel 1 (2026-12-22)

- **Qué pasaba**: si no se tocaba nada, el guardia golpeaba al príncipe por la espalda una vez y luego daba estocadas al aire sin parar; el príncipe se quedaba de espaldas con la espada sacada. En el original el príncipe se da la vuelta, recibe otro golpe y cae del tejado.
- **Por qué**: la bandera `DS:5cc4` (con la espada, darse la vuelta solo hacia el rival de detrás) vale 1 al empezar cada nivel (`1e78:01a4`); la nuestra empezaba en 0 (la había tomado por «se dio la vuelta con Mayúsculas»).
- **Arreglo**: `autoTurn_`, verdadera al empezar el nivel; Mayúsculas y atrás la cambian, como antes.
- **Comprobado**: con el registro del nivel 1 sin teclas: el golpe, la vuelta (secuencia 127), el segundo golpe, la caída con su grito; cuadro a cuadro igual que el original en DOSBox-X.

## Prince of Persia 2: no había música en los niveles (2026-12-22)

- **Qué pasaba**: durante el juego no sonaba música de fondo; en el original sí, se pulse o no una tecla en la presentación.
- **Por qué**: la música de los niveles no es una canción pedida en un momento concreto, sino piezas cortas encadenadas al azar según dónde está el príncipe (`1dee:03cc`, ver POP2_EXE.md). Se buscó primero entre las canciones pedidas con `1dee:01a8` y comparando el sonido de un vídeo con cada canción entera, y no apareció; se concluyó mal que la música del nivel era la de la presentación que seguía.
- **Arreglo**: `Play::levelMusic` y lo que usa (`musicWanted`, `musicBlocked`, `musicFight`, `specialMusic`), con las tablas leídas del `PRINCE.EXE` del jugador; y las canciones que se repiten (bit 7 de su tipo) en `FmMusic`.
- **Comprobado**: con el registro: en el nivel 1 la primera pieza empieza al aparecer el nivel (como en el vídeo: tras el silencio de después de la escena de la ventana); en las cavernas, las ruinas y el templo las piezas se suceden cada 5-8 segundos; en el nivel 10, habitación 3, la pieza cambia a la de pelea en cuanto ataca el guardia.

## Prince of Persia 2: la música de los niveles se cortaba feo (2026-12-22)

- **Qué pasaba**: algunas piezas de la música de fondo se cortaban antes de acabar o dejaban un silencio antes de la siguiente.
- **Por qué**: el final de cada pieza se calculaba contando cuadros a 12 por segundo, pero con la espada sacada el juego va a 10 por segundo (cada cuadro dura 6 ticks): el final llegaba hasta un 20 % desplazado. El original no cuenta: mira si el controlador sigue tocando la canción (`DS:209e`, que pone a 0 al acabar).
- **Arreglo**: para las canciones, `FmMusic::playing` (si el reproductor sigue con ella); para los sonidos digitales, ticks de 1/60 s. Las pruebas sin sonido hacen avanzar la música igual (`Game::tickSilentMusic`).
- **Comprobado**: con el registro: en el nivel 3 cada pieza empieza justo cuando acaba la anterior (5, 390, 970, 1455...); las piezas de los tejados duran sus 24,5 s enteros.

## Prince of Persia 2: la tormenta de la escena del barco no esperaba a su música (2026-12-22)

- **Qué pasaba**: en la escena del barco (tras el nivel 1), la tormenta llegaba antes de tiempo y luego se quedaba quieta varios segundos; el relámpago no ponía la pantalla en blanco.
- **Por qué**: al empezar una canción el original pone a 0 la marca de la música (`2129:3668`); el nuestro solo lo hacía al principio de cada escena, así que la tormenta (que espera las marcas 0x62, 99 y 100 de su canción) veía aún la marca 0x69 de la canción anterior y no esperaba. El destello (`2129:79a3`, colores 16-255 en blanco) faltaba.
- **Arreglo**: `NisPlayer::playSound` pone la marca a 0 al empezar una canción; las tres esperas de marcas que faltaban y el destello, como en `OVL0 0371af`.
- **Comprobado**: comparando cuadro a cuadro con el original en DOSBox-X (la escena 9 puesta en la presentación): mismos dibujos en el mismo orden y casi el mismo tiempo; en el original el dibujo del barco saliendo del puerto también está quieto (solo cambian sus colores al aparecer). Se ve con `--scene-after 1`.

## Prince of Persia 2: el barco del nivel 1 no zarpaba ni se podía subir a él (2026-12-22)

- **Qué pasaba**: en el puerto del nivel 1 el barco estaba quieto; no se podía saltar y agarrarse a él para escapar.
- **Por qué**: lo hace el overlay de los tejados (ver POP2_EXE.md, «El barco del nivel 1»): el barco es una casilla que se mueve (0x26) cuyo paso (`2bda:08a2`) faltaba, y las reglas propias de los tejados para agarrarse a él, seguir colgado, subir con la secuencia 0x3b (que acaba el nivel) y moverse con él no estaban.
- **Arreglo**: `Play::animateShip`, `hangsOnShip`, la parte de los tejados en `canGrab`, `controlHanging`, `climbUp` y `checkOnFloor`, y `Play::areaFrame` (el paso de la zona: el agua que cambia de color y el príncipe que va con el barco), con `areaSong`.
- **Comprobado**: con pulsaciones de prueba desde la habitación 16: corre, salta, se agarra a la popa, el barco lo lleva, sube a la cubierta, suena la canción de la zona, acaba el nivel, la escena del barco y el nivel 2.

## Prince of Persia 2: algunos guardias no gritaban al caer al vacío (2026-12-22)

- **Qué pasaba**: en los tejados, los guardias que caían fuera de la habitación lo hacían en silencio.
- **Por qué**: el original repite su grito (0x19) mientras caen fuera de las habitaciones y suena el golpe al llegar abajo (`12dc:0d1e`); faltaba. Y el grito del príncipe se decidía por el número de nivel (5) en lugar de por la zona (los tejados).
- **Arreglo**: en `Play::playGuards`, la parte de los tejados de `12dc:0d1e`; en `doFall` y `exitRoom`, la zona y la habitación como en `1dee:0030`.
- **Comprobado**: compila y los 14 niveles arrancan; el grito de un guardia empujado hay que oírlo jugando (la demostración no lo hace siempre).

## Prince of Persia 2: las cabezas y las serpientes no hacían nada (2026-12-22)

- **Qué pasaba**: en los niveles 6-9 las cabezas se quedaban colgadas y las serpientes se arrastraban sin atacar.
- **Por qué**: faltaba su mente (`OVL9`); además la mordida de la cabeza no quitaba vida (el daño lo pone la secuencia, `special` 1, no el cuadro) y la serpiente empezaba sin atención porque nuestro cargador borraba `alive` antes de `03e8aa` (el original no lo borra).
- **Arreglo**: `playHeads.cpp` con las dos mentes, enganchadas desde `guardMind` por la tabla de tipos; el golpe en `takeHit` y `checkStrike`; `alive` a −1 antes de `startHead`.
- **Comprobado**: nivel 6 sala 4 (la cabeza se suelta, vuela, suena y muerde: sin espada mata), nivel 7 sala 3 (dos serpientes se acercan, se levantan y muerden), 10 salas con cabezas y serpientes 1.500 ticks sin fallos, los 14 niveles arrancan y la presentación dura lo mismo.

## Prince of Persia 2: los guardias se quedaban dentro de paredes y rejas en las peleas (2026-12-22)

- **Qué pasaba**: un guardia empujado en una pelea podía quedar metido en una pared o bajo una reja cerrada.
- **Por qué**: faltaban `3ab1:026e` (`OVL1 03ad7e`) y `3ab1:0068` (`OVL1 03ab78`), que el bucle de los guardias llama cada cuadro.
- **Arreglo**: `swordAgainstWall` y `gateAgainstGuard` en `playCollisions.cpp`, llamados en `playGuards`.
- **Comprobado**: compila, los 14 niveles arrancan y las salas con guardias siguen igual en las pruebas; hay que verlo jugando.

## Prince of Persia 2: al empezar el nivel 9 el príncipe moría al instante (2026-12-23)

- **Qué pasaba**: con `--level 9` (y al entrar en el nivel sin haber jugado otro antes) el príncipe, quieto en la habitación 10, salía por la derecha a la «habitación 0» y moría con un grito a los pocos cuadros.
- **Por qué**: el choque con las paredes (`OVL1 039efc`) compara la fila de casillas de este cuadro con la del anterior. Esa fila anterior, en el original, guarda lo del nivel jugado antes (salas de verdad); la nuestra empezaba a cero, que es el número de «fuera de las salas». La columna 10 (más allá del borde derecho, sin habitación vecina) es una pared de fuera, sala 0, y parecía una pared recién tocada: `checkBumped` empujaba al príncipe 170 píxeles a la derecha, fuera de la sala.
- **Arreglo**: la fila de choques empieza sin sala (−1, como la deja `03a0be` en cada cuadro) en `play.h`.
- **Comprobado**: `--level 9 --test-ticks 300`: el príncipe se queda de pie en la habitación 10; los 14 niveles y la presentación igual que antes.

## Prince of Persia 2: colores y dibujos del príncipe en el nivel 14 (2026-12-23)

- **Qué pasaba**: en las pantallas dibujadas del final (`CUST` 0x1c-0x1e) los colores del príncipe se buscaban en el archivo equivocado; y en el nivel 14 la bola de fuego no se veía.
- **Por qué**: PALS 25001 está en KID.DAT, no en el de la zona. Y en la zona 6 el original vuelve a abrir FINAL.DAT antes de cargar el juego de dibujos del príncipe (`1a63:066a`, `2f74:01d4`), así que usa el de FINAL.DAT, que tiene 0x13a dibujos (el de KID.DAT, 0x12c) y los del fuego (0x130-0x139); nosotros solo mirábamos KID.DAT.
- **Arreglo**: `enterCust` toma PALS 25001 de KID.DAT; `PictureSet::load` acepta un archivo que se mira primero (FINAL.DAT en la zona 6) para el juego y para cada dibujo.
- **Comprobado**: nivel 14, habitación 7: la llama lanza la bola, se ve volar y estallar sobre Jaffar; las demás pruebas igual que antes.

## Prince of Persia 2: un rectángulo negro sobre la cabeza de la araña (nivel 14, habitación 3) (2026-12-23)

- **Qué pasaba**: en la habitación de la araña, donde va su ojo, salía un rectángulo negro de 72 × 47.
- **Por qué**: la casilla 0x28 dibuja el dibujo 6 + los bits 0-2 de su modificador (`2bda:16d8`); nosotros tomábamos el byte entero, que apuntaba a otro dibujo de la `CUST` dibujado con todos sus puntos (también los de color 0).
- **Arreglo**: el número como el original, y el parpadeo (`2bda:162a`, `Play::animateBlink`).
- **Comprobado**: `--level 14 --room 3 --tile 14`: la cabeza de la araña entera y su ojo que mira a un lado y a otro.

## Prince of Persia 2: las llamas del nivel 12 eran una llamita con una espada flotando (2026-12-23)

- **Qué pasaba**: la llama de la habitación 7 del nivel 12 salía como una llama pequeña en el suelo y una espada suelta encima.
- **Por qué**: las llamas (tipo 10) no usan los dibujos de su cuerpo: su dibujo es el de la tabla de la espada (`1a63:0568`, `3e49:150a`), y no llevan espada aparte.
- **Arreglo**: `Play::flamePicture` (el dibujo de la espada, con su parpadeo), `flameBob` (sube y baja), y la espada no se dibuja para ellas.
- **Comprobado**: `--level 12 --room 7 --tile 8`: una espada en el suelo que se levanta en llamas y pelea.

## Prince of Persia 2: no se podían parar los golpes de las cabezas (2026-12-23)

- **Qué pasaba**: en las ruinas, el golpe de una cabeza no se podía parar con la espada.
- **Por qué**: la condición de parar excluía a todo lo que vuela; el original solo mira el tipo 7 u 8 (las cabezas) para permitirlo, y entonces la cabeza huye (`3e49:06ac`).
- **Arreglo**: en `checkStrike`, la parada para las cabezas (`headParried`) y las llamas (`flameParried`).
- **Comprobado**: compila y pasa la regresión; falta probarlo jugando.

## Prince of Persia 2: el fondo junto a los dardos de las cavernas cambiaba al disparar (2026-12-23)

- **Qué pasaba**: al disparar un agujero de dardos (casilla 0x24; nivel 3, habitación 16), el fondo de su casilla cambiaba a otro mientras duraba el disparo.
- **Por qué**: el agujero guarda su paso del disparo (0-6) en los 4 bits bajos de su modificador, y su suelo (`2c9e:018a`) toma el bit 1 de ese mismo byte para elegir uno de los cuatro suelos. El original dibuja el fondo solo al entrar en la habitación (con el paso a 0); nosotros dibujamos la habitación entera cada cuadro.
- **Arreglo**: el suelo de esa casilla se dibuja siempre como en reposo (sin el bit 1).
- **Comprobado**: `--level 3 --room 16 --tile 10` corriendo a la derecha: el fondo de la casilla ya no cambia mientras dispara.

## Prince of Persia 2: una franja del marco sobre la última parte del final (2026-12-24)

- **Qué pasaba**: en la escena 11 (el final), sobre el caballo volador, la bruja y la última imagen quedaba arriba una franja de 8 filas del marco de las escenas (dibujo 1 del juego 25000), que no tenía nada que ver con la imagen.
- **Por qué**: el original la tapa y nuestro código no lo hacía. En `OVL0 039cec` (marca 3, la bruja) rellena `DS:13c4` = (0, 0, 8, 320) con el color 0 antes de dibujar el dibujo 10, y en `039751`, antes de la última imagen (dibujo 8 en la fila 6), con el color 0x30 (`2129:6632`).
- **Arreglo**: los dos rellenos en `theEnd` (`levelScenes.cpp`).
- **Comprobado**: capturas de toda la escena con `--scene-after 14 --minutes 30`: la franja ya no sale; las pruebas de siempre pasan.

## Prince of Persia 2: con FPS, el pie del príncipe asomaba delante de las columnas (2026-12-25)

- **Qué pasaba**: con la opción FPS (60), en los cuadros intermedios partes
  del pie (o del cuerpo) se veían delante de columnas y cornisas que debían
  taparlo.
- **Por qué**: el juego repinta sobre cada personaje las piezas de delante
  solo de las casillas que pisa, recortadas a su rectángulo. El movimiento
  suave guardaba esas piezas así y, al dibujar al personaje un poco más
  atrás, la parte de la columna que no se había repintado no lo tapaba.
  Además, las piezas repintadas por otras llamadas (sobre la espada, los
  suelos) se movían con su dueño.
- **Arreglo** (`Play::recordFrontOver`, `drawStep`): con el lienzo grabando,
  lo del juego se pinta sin grabar; luego se graban sin pintar las piezas
  enteras de todas las casillas por donde puede pasar entre dos cuadros, y
  al pintar la imagen intermedia se recortan al rectángulo del personaje
  movido.
- **Comprobado**: los 14 niveles andando y corriendo, comparando con lo de
  antes (interruptor temporal): en los niveles 1, 3, 4, 7, 13 y otros
  el pie y el cuerpo quedan tapados donde antes asomaban; sin FPS, 5600
  capturas iguales que antes.
