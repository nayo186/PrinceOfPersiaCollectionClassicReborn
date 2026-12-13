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

