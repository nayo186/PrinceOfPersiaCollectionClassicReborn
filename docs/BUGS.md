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
