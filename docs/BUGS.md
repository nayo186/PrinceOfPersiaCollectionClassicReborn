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

