# PRINCE.EXE (DOS 1.3)

Lo aprendido del ejecutable en Ghidra. Direcciones tal como las carga Ghidra
(segmento:desplazamiento, con el programa cargado en el segmento 1000).

## Datos generales

- 129.472 bytes. Ejecutable de DOS (MZ), 16 bits, modo real. **No está
  comprimido**: sus textos se leen tal cual.
- Hecho con **Microsoft C** (el arranque pregunta la versión de DOS con
  `INT 21h, AH=30h`, como el de Microsoft C 5/6).
- Ghidra (12.2, cargador "Old-style DOS Executable (MZ)", `x86:LE:16:Real
  Mode`) encuentra **838 funciones** en 21 segundos.
- Punto de entrada: `1cc8:8eac`.
- **Segmento de datos (DGROUP): `2ba3`**. Lo pone el arranque (`MOV DI,0x2ba3`
  y luego `SS = DS = DI`). Las variables y los textos se usan con su
  desplazamiento dentro de ese segmento (`DS:0x...`).

## Cómo buscar en él

Ghidra no une solo los textos con el código que los usa (en 16 bits el código
solo lleva el desplazamiento dentro de DS). Para eso está
`tools/ghidra/DecompileByDsString.java`: busca el texto, calcula su
desplazamiento en DGROUP y descompila las funciones que lo usan:

```
tools\ghidra\run.ps1 DecompileByDsString.java 0x2ba3 "SOUND\x20OFF" build\tmp\salida.c
```

## Funciones con nombre

Los nombres se aplican al proyecto de Ghidra con
`tools\ghidra\run.ps1 -Write RenameFunctions.java tools\ghidra\functionNames.txt`.

| Dirección | Nombre | Qué hace y cómo se encontró |
|---|---|---|
| `1000:070c` | `toggle_sound` | Enciende o apaga el sonido y muestra "SOUND OFF"/"SOUND ON" abajo. Usa el texto `DS:0xb28`. |
| `1000:1f13` | `save_game` | Guarda la partida en `PRINCE.SAV`: 4 números de 2 bytes, que son las variables `DS:516e`, `DS:5172`, `DS:10b0` y `DS:4806` (según SDLPoP: minutos que quedan, ticks, nivel y vida máxima; por confirmar). Si falla, "UNABLE TO SAVE GAME". |
| `1000:1ff3` | `load_game` | Lee esos 4 números de `PRINCE.SAV` (el nivel va a `DS:44b2`). |
| `1000:b174` | `add_foretable` | Añade una pieza a la lista de lo que se dibuja delante: como mucho 200 piezas de 7 bytes (desde `DS:61e4`); si no caben, "ForeTable Overflow". |

## Llamadas cercanas mal resueltas (arreglado)

Ghidra 12 calcula mal el destino de algunas llamadas cercanas (`PUSH CS` +
`CALL rel16`, código `E8`): una llamada en `1cc8:0f70` a `1cc8:987a` la
mostraba como llamada a `1000:64fa`, y el descompilado seguía esa flecha
falsa. `tools/ghidra/FixNearCalls.java` recalcula cada una como lo hace el
procesador (mismo segmento) y la corrige en el proyecto: 131 llamadas
corregidas y 10 funciones nuevas (848 en total). **Al importar de nuevo el
ejecutable, pasar este script antes que nada** (`run.ps1 -Write FixNearCalls.java`).

## Archivos .DAT e imágenes (2026-12-12)

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1cc8:0ef7` | `open_dat_file` | Forma el nombre del archivo y lo abre; si no está, pide el disco y lo vuelve a intentar. |
| `1cc8:0f56` | `open_dat` | Abre un `.DAT` y lo añade a la lista de archivos abiertos. |
| `1cc8:8892` | `load_from_opendats_alloc` | Carga un recurso por su número desde los `.DAT` abiertos. |
| `1cc8:104a` | `load_sprites_from_file` | Carga un grupo de imágenes ("chtab"): el primer recurso tiene el número de imágenes y la paleta; las imágenes son los siguientes. El tercer parámetro dice en qué filas de la paleta VGA van sus colores (si es 0, busca filas libres con `alloc_palette_rows`). |
| `1cc8:7f62` | `alloc_palette_rows` | Reserva filas libres de 16 colores (bits de `DS:34fe`). |
| `1cc8:84fc` | `find_first_pal_row` | Número de la primera fila marcada (el bit más bajo). |
| `1cc8:80aa` | `copy_palette` | En VGA copia las filas elegidas; en CGA/EGA prepara tablas de colores. |
| `1cc8:8572` | `set_loaded_palette` | En VGA pone los 16 colores de cada fila marcada en la tarjeta (fila × 16 en adelante). |
| `1cc8:1216` | `load_image` | Carga el recurso de una imagen y lo guarda (comprimido) o lo descodifica. |
| `1cc8:81b6` | `decode_image` | Descodifica una imagen: calcula el ancho en bytes, la descomprime y la adapta al modo gráfico. |
| `1cc8:83f6` | `calc_stride` | Bytes por fila: (bits por píxel × ancho + 7) / 8. |
| `1cc8:7c54` | `decompress_image` | Elige el descompresor según los bits 8-11 de las banderas (0 a 4). |
| `1cc8:75ac` | `decompr_rle_lr` | RLE por filas. |
| `1cc8:75e2` | `decompr_rle_ud` | RLE por columnas (cada columna, un byte de ancho). |
| `1cc8:79c0` | `decompr_lzg_lr` | LZG por filas. |
| `1cc8:7a73` | `decompr_lzg_ud` | LZG por columnas. |
| `1cc8:77fc` | `conv_to_8bpp` | VGA: pasa de 4 bits a 1 byte por píxel (el de la izquierda en los 4 bits altos); el 0 se queda en 0 y los demás valores pasan a fila × 16 + valor. |
| `1cc8:13ba` | `draw_image_transp` | Dibuja una imagen saltando los píxeles 0 (en CGA/EGA lo hace con máscara + OR). |
| `1cc8:2270` | `draw_image_transp_vga` | La versión VGA: copia solo los píxeles distintos de 0, recortando al rectángulo de dibujo. |

`DS:3135` es el modo gráfico elegido: 1 = CGA, 2 = Hercules, 3 = EGA,
4 = Tandy, 5 = VGA (ver «Modos EGA y CGA»).

## Secuencia del título (2026-12-12)

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:22c6` | `load_title_images` | Abre `title.dat` y carga el grupo 40 en la fila de paleta 11 (`0x800`, en `DS:4eaa`) y el grupo 50 en la fila 12 (`0x1000`, en `DS:4ec0`). En VGA cambia además el color 14 de la fila 11 (el de los textos de la historia). |
| `1000:1e08` | `draw_title_image` | Dibuja la imagen n de un grupo: parámetros (modo, y, x, tabla de colores, grupo, n). Modo `0x10` con transparencia; los demás, con la tabla de dibujadores del modo gráfico (`DS:3160`). El modo 0 copia sin transparencia (confirmado en el dibujador VGA, ver «Dibujadores VGA»). |
| `1000:19b8` | `show_title` | La secuencia del título: el palacio, "Broderbund Software presents" (y=106, x=96), "a game by Jordan Mechner" (y=122, x=96), el nombre del juego (modo `0x10`, y=107, x=24) y la línea de abajo (y=184, x=48); luego las páginas de la historia (grupo 40: marco y textos). |
| `1000:1df5` | `free_title_images` | Libera los dos grupos. |

El motor reproduce la secuencia entera (`core/pop1dos/titleSequence.cpp`),
paso a paso; ver «Secuencia del título, entera».

## Niveles (2026-12-12)

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:1027` | `load_level` | Abre `levels.dat`, carga el recurso `2000 + nivel` (2.305 bytes) en `DS:5174` y llama a `alter_mods_allrm`. El nivel actual está en `DS:10b0`. |
| `1000:ba03` | `alter_mods_allrm` | Para cada habitación usada, cada una de sus 30 baldosas pasa por `alter_tile`. |
| `1000:ba5a` | `alter_tile` | Prepara el modificador de cada baldosa (ver `docs/FORMATOS.md`, «Niveles»). |
| `1000:bed8` | `get_room_address` | Apunta a las baldosas de una habitación: `DS:5b56` = habitación, `DS:677a` = su primer plano, `DS:6178` = sus modificadores. |
| `1000:95b3` | `get_doorlink_timer` | `doorlinks2[n] & 0x1F`: si un botón está pulsado. |

## Gráficos del nivel (2026-12-12)

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:0e70` | `load_level_graphics` | Forma el nombre con `"%s%s.DAT"`: letra del modo gráfico (`"V"` en VGA, `DS:382`) + `DUNGEON` o `PALACE` según `tbl_level_type` (`DS:256`, 16 bytes: 0 mazmorra, 1 palacio). Carga el grupo 200 en el hueco 6 (fila de paleta 5) y el 360 en el hueco 7 (fila 6), y el guardia del nivel en el hueco 5. |
| `1000:152d` | `load_chtab_slot` | Carga un grupo en su hueco (`DS:4534 + hueco*2`). |
| `1000:15bf` | `load_more_opt_graf` | 8 grupos de imágenes opcionales: si `DS:[186 + grupo*16 + nivel]` no es 0, carga las imágenes `primera..última` (`DS:3de`, `DS:3e6`) con los recursos `1201 + índice`, en lugar de las del grupo 200. |
| `1cc8:12e8` | `load_opt_sprites` | Carga esas imágenes una a una; la que falta queda vacía. |

El grupo 1 (llamas, pociones) es `PRINCE.DAT` 150, fila de paleta 3; se carga
al arrancar (`1000:0381`; Ghidra pone mal el principio de esa función, en `038d`).

**Imágenes vacías**: los recursos de 2 bytes (un `0` de 16 bits) y los que no
existen dan un puntero nulo; el dibujo lee entonces la altura en `DS:0`, que
vale 0, y no dibuja nada.

## Dibujo de una habitación (2026-12-12)

Nada se dibuja directamente: cada trozo de cada baldosa se apunta en una
tabla (grupo, imagen, x en bloques de 8 + x fina, y de abajo, dibujador), y
luego se dibujan las tablas en orden. Así una pieza de delante tapa al
príncipe sin tener que ordenar nada.

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:a1f1` | `draw_room` | Filas de abajo arriba (2, 1, 0), cada una de izquierda a derecha (`draw_main_y = fila*63+62`, `draw_bottom_y = fila*63+65`); después la fila de abajo de la habitación de arriba, con y = −1 / 2 (`draw_tile2`). |
| `1000:a101` | `load_room_links` | Habitaciones de alrededor: izquierda, derecha, arriba, abajo y las de las esquinas. |
| `1000:a4e6` | `load_leftroom` | Guarda la columna 9 de la habitación de la izquierda (sin habitación: muro). |
| `1000:a52c` | `load_rowbelow` | La fila de debajo, desplazada una columna (la columna 0 sale de la habitación de abajo a la izquierda). |
| `1000:a487` | `load_curr_and_left_tile` | La baldosa actual y la de su izquierda; sin habitación, muro (suelo en la fila 2). La x sale de `DS:25d8 + col*2`. |
| `1000:a3ca` | `get_tile_to_draw` | Lee baldosa y modificador; un botón pulsado se dibuja como otro. |
| `1000:a293` | `draw_tile` | Las partes de una baldosa, en este orden: `draw_tile_floorright`, `draw_tile_anim_topright`, `draw_tile_right`, `draw_tile_anim_right`, `draw_tile_bottom`, `draw_loose`, `draw_tile_base`, `draw_tile_anim`, `draw_tile_fore`. |
| `1000:a2be` | `draw_tile2` | Las partes que se ven de la habitación de arriba. |
| `1000:a606` | `can_see_bottomleft` | Baldosa vacía, parte alta de columna, dintel o celosía. |
| `1000:a5c6` … `1000:ade1` | `draw_tile_*`, `draw_loose` | Cada parte (ver el código del motor, `roomRenderer.cpp`, con las mismas funciones y nombres). |
| `1000:a96c`, `1000:b0c2` | `get_spike_frame`, `get_loose_frame` | Cuadro de pinchos y baldosas sueltas. |
| `1000:b85a`, `1000:b883`, `1000:b98a` | `calc_gate_pos`, `draw_gate_back`, `draw_gate_fore` | La reja: altura según el modificador (0..188, en pasos de 4). |
| `1000:bdf5` | `draw_leveldoor` | La puerta de salida. |
| `1000:c7a3` | `wall_pattern` | Las marcas de los muros, al azar pero siempre iguales: la semilla es `fila*10 + habitación + columna`. |
| `1000:afde`, `1000:b05a` | `draw_right_mark`, `draw_left_mark` | Las grietas de los muros de la mazmorra. |
| `1cc8:0406` | `prandom` | `semilla = semilla * 0x343FD + 0x269EC3`; devuelve `(semilla >> 16) % (máximo+1)`. |
| `1000:b0e3`, `1000:b174`, `1000:b206`, `1000:b320` | `add_backtable`, `add_foretable`, `add_midtable`, `add_wipetable` | Apuntan una pieza (imagen 0 = nada). Atrás `DS:483a` (≤200), delante `DS:61e4` (≤200), en medio `DS:3f34` (≤50, para personajes y espada), borrados `DS:36cc` (≤300). `DS:28f2` apunta a la de atrás o a la de delante (lo cambia `wall_pattern`). |
| `1000:bcb7` | `draw_tables` | Orden: restaurar, borrados(0), atrás, en medio, borrados(1), delante; sobre la pantalla oculta (320×200, `DS:2a70`). |
| `1000:b387`, `1000:b407`, `1000:b747` | `draw_table`, `draw_back_fore`, `draw_image` | Dibujan cada pieza con su dibujador. |

### Tablas del dibujo (en el segmento de datos)

`DS:2386` primera baldosa de cada fila; `DS:25d6` x de cada columna (desde la
−1); `DS:26ae` tabla de baldosas (31 × 12 bytes: imagen base, borde
izquierdo, y base, imagen derecha, borde derecho, y derecha, franja, esquina,
abajo, delante, x delante, y delante); `DS:2822`–`DS:28bc` cuadros de
baldosas sueltas, guillotinas, pinchos, rejas, dinteles, líneas azules,
muros y burbujas de las pociones; `DS:28fe`, `DS:2908` alturas de las grietas.

**El motor no copia estas tablas**: las lee al arrancar del `PRINCE.EXE` del
jugador (`core/pop1dos/princeExe.cpp`, que comprueba que mida 129.472
bytes), igual que los gráficos de los `.DAT`. Así ningún dato del juego
entra en el código. Para verlas: `python tools/princeExe.py PRINCE.EXE 26ae 372`.

## Dibujadores VGA (2026-12-12)

El modo VGA tiene su tabla de funciones en `1cc8:5df0` (se copia a
`DS:3156`): `DS:315a` dibuja de un color (`1cc8:619b`) y `DS:3160` dibuja
una imagen (`1cc8:6384`). Lo que hace cada dibujador con los valores de 8
bits de la pantalla:

| Dibujador | Qué hace |
|---|---|
| `0` | Copia la imagen (sin transparencia). |
| `2` / `3` | OR / XOR con lo que hay. |
| `9` | Negro donde la imagen no es 0 (sombras). |
| `0x10` | Transparente: el 0 no se dibuja (`1cc8:2270`). |
| `0x40 + c` (y el resto) | Pinta el color `c` donde la imagen no es 0 (`0x40` negro). |

## Al empezar un nivel (2026-12-12)

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:4e1b` | `do_startpos` | Pone al príncipe en su sitio de salida (`DS:59b4` habitación, `DS:59b5` baldosa, `DS:59b6` dirección). En el nivel 3, si ya pasó el punto de control, sale en la habitación 2, baldosa 6, mirando a la izquierda. **En el nivel 1 pulsa solo el botón de la habitación 5, baldosa 2, fila 0** (`get_tile(5, 2, 0)` + `trigger_button(0, 0, -1)`) y toca el sonido 7: es la reja que se cierra de golpe detrás del príncipe. Visto también en un vídeo del original: la reja ya sale cerrada. |
| `1000:714e` | `get_tile` | Busca una baldosa (habitación, columna, fila). |
| `1000:9650` | `trigger_button` | Pulsa el botón de la baldosa encontrada. |

## Arranque y teclas (2026-12-12)

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:0000` | `pop_main` | Arranque. Lee las palabras de la línea de órdenes: `demo` (`DS:12a`), `bypass`, `digi`, **`improved`** (trucos, `DS:12c`), `draw` (con `improved`, `DS:3f0e`), `pack`/`unpack`; con `improved`, un número de 0 a 14 es el nivel de salida (`DS:44b2`). **En la versión 1.3 la palabra de los trucos es `improved`, no `megahit`** (que no está en el ejecutable). |
| `1000:0417` | `start_game` | Si no hay nivel de salida (`DS:44b2` = 0) muestra el título (`show_title`); si lo hay, empieza ese nivel directamente. |
| `1000:05a1` | `process_key` | Lee la tecla (`1cc8:0e31`). En el título (nivel de salida 0), cualquier tecla pone el nivel 1 y empieza el juego; **Ctrl+L** carga la partida guardada. Ghidra la parte en trozos (es un `switch`); se lee mejor desensamblada entera (con capstone). |

Teclas de `process_key` (el valor es el carácter; mayúscula = con Mayúsculas):

| Tecla | Qué hace | Condición |
|---|---|---|
| Ctrl+R (`0x12`) | Vuelve al título | — |
| Ctrl+A (`1`) | Reinicia el nivel | no en el nivel 15 |
| Ctrl+G (`7`) | Guarda la partida | niveles 3 a 13 |
| Ctrl+J / Ctrl+K | Mando / teclado | — |
| Ctrl+S (`0x13`) | Sonido sí/no | — |
| Ctrl+V (`0x16`) | Muestra la versión («PRINCE OF PERSIA V1.3») | — |
| Esc | Pausa | — |
| Espacio | Muestra el tiempo que queda | — |
| Mayús+L | Pasa de nivel (`DS:3f12`): del 14 al 1; en el 15 nada; sin trucos deja el tiempo en 15 minutos como mucho | niveles 1-3, o cualquiera con trucos |
| `h` `j` `u` `n` | Mira la habitación de la izquierda, derecha, arriba, abajo (`DS:4eb8` = siguiente habitación; antes llama a `1000:1314(0, 10)`, probablemente un sonido) | trucos, no en el nivel 15 |
| `c` / Mayús+C | Escribe los números de las habitaciones: `S%d L%d R%d A%d B%d` / `AL%d AR%d BL%d BR%d` | trucos |
| `k`, `r`, `+`, `-`, Mayús+B/I/S/T/W | Matar guardia, resucitar, tiempo ±1 minuto, ciego, dar la vuelta, curar, más vida, pluma | trucos |

Por confirmar: qué hace el juego si la habitación de al lado no existe (0). El motor la ignora.

## Secuencia del título, entera (2026-12-12)

**El reloj**: el arranque programa el temporizador del PC a **60 ticks por
segundo** (`1cc8:7376(0x3c)`: divisor = `0x1234DD / 60`; la rutina de
interrupción `1cc8:74d3` descuenta los relojes `DS:34c6`, `DS:34c8`…).

| Dirección | Qué hace |
|---|---|
| `1cc8:0edd(n, t)` | Pone el reloj `t` a `n` ticks y espera (`1cc8:0ea7`): vuelve cuando llega a 0 o cuando se pulsa una tecla (que, en el título, empieza el juego). |
| `1cc8:0ea7(t)` | La espera: llama a `DS:2a78` (= `1000:1650`, que lee las teclas con `process_key`) hasta que el reloj `t` llega a 0. |
| `1cc8:19e5(filas, imagen)` | Fundido de entrada (VGA, `1cc8:1a47` + `1b7e`): las filas de la paleta empiezan en negro, se copia la imagen oculta a la pantalla y en 64 pasos de 2 ticks, en el paso s (63..0), cada valor de color mayor que s sube 1. |
| `1cc8:1cbf(filas)` | Fundido de salida (`1d1e` + `1de7`): cada 2 ticks cada valor de color baja 1 hasta que todos son 0; entonces borra la pantalla y repone la paleta. |
| `1000:1d99` | Transición de izquierda a derecha: copia la imagen oculta a la pantalla de 2 en 2 columnas **sin esperar al reloj** (su velocidad depende del PC; en un vídeo del original tarda 10 ticks). |
| `1cc8:6698(sonido)` / `1cc8:6723` | Toca un sonido / dice si aún suena. `show_title` espera a que acabe la música antes de seguir. |
| `1000:0d7b(hasta, desde)` | Carga los sonidos `10000+n` (n = desde..hasta) de `ibm_snd2`, `midisnd2`, `digisnd2`/`mt32snd2` en `DS:5084 + n*4`. El título carga 50-55; suena el 54 y luego el 55. |
| `1cc8:7ba5(índice, r, g, b, esperar)` | Cambia un color de la paleta VGA. `load_title_images(1)` pone el color 14 de la fila 11 (fondo de las páginas) a (4, 0, 24). |
| `1cc8:8532(filas, c, …)` | Color c de la fila: los textos de la historia (imágenes de 1 color) se dibujan con el color 191 (fila 11, color 15). |
| `1000:3638(…, 1000:2f3c)` | La escena de la princesa (falta en el motor). |
| `1000:4c70(0)` | Al acabar, la demostración (el nivel 0 jugado solo; falta). |

Orden de `show_title` (ticks): fundido del palacio → música 54 → 130 →
«presents» → 205 → palacio → 65 → «a game by» → 270 → palacio → 235 →
nombre del juego; se prepara la página 1 y se espera a que acabe la música →
transición → música 55 → 600 → fundido de salida → escena de la princesa →
página 2 con fundido de entrada → espera a la música → transición al nombre →
120 → transición a los créditos → 360 → (si `DS:4258`: otra pantalla) →
espera a la música → fundido de salida → demostración.

Comprobado con un vídeo del original a 60 imágenes por segundo: cada cambio
cae en el tick que da el código (p. ej. «presents» dura 3,45 s = 207 ticks;
el código dice 205). **Ese vídeo es de otra versión**: los créditos y la
página 2 tienen otro texto que el `TITLE.DAT` de la 1.3.

## El juego: un cuadro de juego (2026-12-12)

**Ritmo**: `play_level_2` (`1000:5170`) pone el reloj 1 a **5 ticks** (6 con
la espada en la mano, `Kid.sword == 2`): 12 cuadros de juego por segundo. En
cada vuelta: `play_frame` (`1000:09d0`), `draw_game_frame` (`1000:0aa3`) y
espera al reloj. `DS:44ca` = empezar el nivel otra vez (Ctrl+A).

**Personajes** (16 bytes): `Char` `DS:3f1e` (el que se mueve ahora), `Kid`
`DS:4556`, `Guard` `DS:44d6`, `Opp` `DS:4f70`. Campos: frame, x, y,
direction (0 derecha, -1 izquierda), curr_col, curr_row, action, fall_x,
fall_y, room, repeat, charid, sword, alive (<0 vivo), curr_seq (palabra).

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:09d0` | play_frame | objetos que se mueven, príncipe, guardia, vida, salir de la habitación, cambio de habitación, final de nivel |
| `1000:1063` | play_kid_frame | teclas (`play_kid`), secuencia (`play_seq`), caída, choques, acciones, pinchos |
| `1000:7e25` | control_kid | teclas guardadas → `do_paused` → `read_user_control` → `user_control` → guardar |
| `1000:1650` | do_paused | pone a 0 next_room y los controles, lee el teclado (`1000:16c3`) y `process_key` |
| `1000:16c3` | read_keyb_control | estado de cada tecla en `DS:299e[código]` (lo escribe la interrupción del teclado `1cc8:00db`); arriba = 8/7/9, abajo = 5/2, izquierda = 4/7, derecha = 6/9; Mayús de la BIOS `0:417` |
| `1000:8003` | read_user_control | una tecla pulsada vale -1 una vez; usada (1) hay que soltarla (0) para que cuente otra vez |
| `1000:7f14` | user_control | si mira a la derecha da la vuelta a izquierda/derecha antes de `control` |
| `1000:6487` | control | elige según el cuadro: de pie `65d0`, girando `6807`, empezando a correr `6a77`, salto arriba `6a8a`, corriendo `68c1`, colgado `6be0`, agachado `655f` |
| `1000:739c` | play_seq | intérprete de secuencias (`DS:199a` = tabla de secuencias): 0xFF..0xF1 = saltar, sonido, x, y, acción, cambiar de fila, morir… |
| `1000:728c` | load_fram_det_col | cuadro (`DS:10f2` tabla del príncipe) y columna |
| `1000:786b` | set_char_collision | caja del personaje en pantalla |
| `1000:57b8` / `5a51` | check_collisions / check_bumped | paredes delante y detrás; chocar (`bumped`, `bumped_fall`, `bumped_floor`) |
| `1000:7715` | check_action | caer cuando no hay suelo, aterrizar (`land`: suave si cae menos de 22, si no -1 vida o muerte) |
| `1000:3ec7` / `4004` / `3f86` | exit_room / leave_room / goto_other_room | salir por un lado: x ± 140, y ± 189 |
| `1000:1178` | check_the_end | la habitación mostrada cambia (`drawn_room` ← `next_room`) |
| `1000:1436` | do_delta_hp | vida = vida + cambio, entre 0 y el máximo |
| `1000:4c70` / `4ccc` / `4e1b` | start_level / play_level / do_startpos | 3 vidas al empezar partida; dónde aparece el príncipe: nivel 1 cae (secuencia 7), 13 corre (0x54), los demás se dan la vuelta (5) |

**Tablas del segmento de datos** (se leen del `PRINCE.EXE` del jugador):
`DS:23a1` delante {-1, 1}, `DS:23a3` detrás {1, -1}, `DS:23a4` y de recorte
por fila, `DS:23ae` y del suelo por fila {-8, 55, 118, 181, 244},
`DS:23b8`/`24b8` columna y resto por x, `DS:25bd` x de cada columna,
`DS:25cc`/`25d2` distancia a la pared, `DS:2386` primera casilla de cada fila.

**Dibujo** (`draw_game_frame`): el original no repinta la pantalla entera;
marca las casillas que hay que repintar (`DS:4260` todo, `45de` la parte de
delante de la de al lado, `4e18` el suelo encima del príncipe al trepar,
`60ee` lo de delante, `3680` objetos) y las pinta en tres listas (fondo,
medio, delante: `add_backtable`/`add_midtable` `1000:b206`/`add_foretable`).
El príncipe se apunta en `1000:c404`: su casilla (`8547`), lo que va delante
de él (`51f6`, también donde estaba el cuadro anterior), lo que lo tapa al
trepar o saltar (`52c5`), su recorte (`clip_char` `8385`) y la lista de
objetos (`c49c`). x de pantalla = x × 320 / 280 para los personajes
(`1000:b4d8`); si mira a la izquierda la imagen se da la vuelta.

**Falta** (partes siguientes): guardias, sombra y combate; escenas.

## Objetos (2026-12-12)

Código en `playObjects.cpp`. Cada cuadro, antes del príncipe: `do_mobs`
(`1000:9a60`, lo que cae: baldosas sueltas) y `process_trobs` (`1000:8a00`,
lo que se anima: hasta 30 «trobs» de casilla, habitación y tipo).

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:8a00` / `8aaf` | process_trobs / animate_tile | anima cada casilla según su tipo: antorcha, poción, espada, cuchillas, pinchos, rejas, puerta de salida, botones, baldosas sueltas |
| `1000:8f22` / `8fe3` | animate_door / gate_stop | reja: sube (sonido 5), se queda arriba (7), baja despacio (4); velocidades al cerrar de golpe `DS:28c4` |
| `1000:8ff1` / `976f` | animate_leveldoor / start_level_door | puerta de salida: sube con su botón; al empezar algunos niveles se cierra (`DS:28ca`) |
| `1000:9650` / `9329` / `93e2` | trigger_button / trigger_gate / do_trigger_list | botones: abren o cierran las rejas de su lista de enlaces (`doorlink`, `1000:95ca`, `9623`) |
| `1000:979a` / `9852` / `98d2` | animate_loose / loose_shake / make_loose_fall | la baldosa tiembla (sonidos 20-22, nunca el mismo dos veces) y cae: se vuelve un «mob» (`add_mob` `1000:9a0d`) |
| `1000:9a60` / `9b23` / `9be5` | do_mobs / move_loose / loose_land | cae (acelera hasta 29), aterriza (sonido 2) y deja escombros; si cae sobre un botón lo pulsa |
| `1000:9f8e` / `9fd0` | check_loose_fall_on_kid / fell_on_your_head | la baldosa cae sobre el príncipe: pierde vida |
| `1000:82ed` / `77a0` / `7805` | check_spike_below / check_spiked / take_hp | pinchos: salen al acercarse; matan al correr, saltar o caer encima |
| `1000:9910` / `5f1f` / `5f73` | start_chompers / check_chomped_kid / chomped | cuchillas: se ponen en marcha al llegar a su fila; muerte partido (sonido 46) |
| `1000:823a` | check_press | pisar un botón o una baldosa suelta |
| `1000:85b7` | proc_get_object | coger: espada (sonido 37, destello amarillo 8 cuadros) y pociones (0 cura, 1 vida máxima +1 (`add_life` `1000:13a7`), 2 caída lenta, 3 pantalla al revés, 4 veneno, 5 abre la reja enlazada) |
| `1000:9dab` / `9de2` | draw_mobs / draw_mob | lo que cae se dibuja en su habitación o en la de arriba y abajo (imágenes `DS:2822/282e/283a`) |
| `1000:b98a` | draw_gate_fore | la reja va por delante del príncipe cuando él está justo a su izquierda |
| `1000:88f8` | add_sword_to_objtable | la espada en la mano: mientras la coge (cuadros 229-237) o la lleva desenvainada; tabla `DS:1824` (3 bytes: imagen, dx, dy) y grupo 0 (`PRINCE.DAT` desde 700, cargado en `1000:036a`) |
| `1000:882e` | draw_hurt_splash | la mancha de sangre al perder vida (imagen 218 del grupo del príncipe) |

## Barra de abajo (2026-12-12)

Código en `playStatus.cpp`. El original pinta la barra solo cuando cambia;
aquí se pinta en cada cuadro con el mismo estado.

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:12a5` | draw_kid_hp | triángulos de vida: 7 píxeles cada uno en y 194, imagen 216 (llena) y 217 (vacía) del grupo del príncipe |
| `1000:13c6` | | con 1 de vida, el triángulo parpadea según `rem_tick` |
| `1000:c6bc` | show_level | «LEVEL n» (`DS:a9a`) al empezar los niveles 1 a 13 (el 13 dice 12), 24 cuadros; después enseña el tiempo |
| `1000:c5bc` | show_time | el reloj: `rem_min` (`DS:516e`, 60) y `rem_tick` (`DS:5172`, 719 cuadros el minuto) corren mientras vive, hasta que se abre la puerta del nivel 13; avisa cada 5 minutos, en los últimos 5 y por segundos en el último |
| `1000:0b74` | (en draw_game_frame) | el tiempo del texto (`DS:617a`, `4e56`): al acabar se borra; tras «Press Button to Continue» (288 cuadros) el juego vuelve al título; en sus últimos 72 cuadros parpadea con el sonido 38 |
| `1000:7d36` | play_kid | tras la muerte: música (`1000:8715`: 32 contra la sombra, 28 con la espada, 24 si no), luego «Press Button to Continue» |
| `1000:c758` / `c781` | display_text_bottom / erase_bottom_text | texto en el rectángulo `DS:10a8` (arriba 193, izquierda 69, abajo 202, derecha 257), centrado y pegado abajo |

**La fuente** está dentro del ejecutable: puntero lejano en `DS:3152`
(`1aec:0000` de la imagen del programa). Formato en `docs/FORMATOS.md`.
El color del texto es el 15 (`DS:3150`); los colores 0-15 son los que deja
la BIOS en VGA (la tabla EGA de `DS:2cba`).

**Los textos que enseña** (2026-12-13, los que cambian las traducciones):
`DS:0a5a` «1 SECOND LEFT», `0a68` «%d SECONDS LEFT», `0a78` «%d MINUTES
LEFT», `0a88` «TIME HAS EXPIRED!», `0a9a` «LEVEL %d», `0aa4` «Press Button
to Continue», `0b78` «GAME PAUSED», `0b1e` / `0b28` «SOUND ON» / «SOUND
OFF», `0b56` «JOYSTICK NOT FOUND», `0b6a` «KEYBOARD MODE», `0ba2` / `0bae`
«GAME SAVED» / «UNABLE TO SAVE GAME»; `0112` «PRINCE OF PERSIA  V1.3» se
queda como está. La fuente tiene los caracteres 32 a 131, pero del 128 al
131 no son letras sino cuatro dibujos; no tiene tildes ni ñ (las nuestras
se dibujan encima de sus letras: ver `textFont.cpp`). El rectángulo del
texto de abajo llega a la fila 202: con el texto pegado abajo, la línea
base queda en la 200 y las colas (g, j, p, q, y) caen fuera de la pantalla;
los textos ingleses no tienen ninguna. Para las traducciones la línea sube
una fila (la 192 de la barra está libre) y la letra con cola pierde una
fila repetida de su cuerpo.

## Sonido (2026-12-12)

Código en `sound.cpp`. Un efecto digitalizado y una música a la vez: un
efecto nuevo solo corta el efecto que suena (`1cc8:6954`), y una música
nueva solo la música (`1cc8:69d7`).

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:1480` | play_sound | pide un sonido (`DS:425e`) si no hay otro pedido con más prioridad (`DS:2626`, un byte por sonido: menos es más importante) |
| `1000:14bf` | play_next_sound | al final de `draw_game_frame` (`1000:0b71`): lo empieza si el que suena se puede cortar (`DS:25ec`) y no tiene más prioridad |
| `1cc8:6698` / `667f` / `6723` | play_sound_from_buffer / stop_sounds / check_sound_playing | empezar ya, parar, ¿suena aún? |

Los punteros a cada sonido están en `DS:5084` (4 bytes cada uno); el sonido
n es el recurso 10000 + n. Con Sound Blaster y General MIDI: efectos 0-23,
44-49 y 51 digitalizados (`DIGISND1-3.DAT`), música 24-43, 50 y 52-56 MIDI
(`MIDISND1-2.DAT`). Música: 24 muerte, 25 principio del nivel 1, 28 muerte
en combate, 32 muerte contra la sombra, 54 y 55 introducción. Un MIDI se da
por terminado unos 53 ticks después de su último evento (medido en el vídeo:
54 dura 1458 y el juego espera 1513; 25 dura 148 y espera 200).

## Música de la AdLib (2026-12-12)

Código en `adlibMusic.cpp`. `PRINCE.EXE` lleva sus propios controladores de
música; al arrancar elige uno según la tarjeta (`1000:2790`) y le carga sus
instrumentos de `PRINCE.DAT`: AdLib `1cc8:b048` (recurso 1), Game Blaster
`b650` (1), IBM PS/1 `bbea` y Tandy `c34c` (2), MPU-401 `c09e` (0). Ver
"Tandy y Game Blaster".
Al empezar le pone el volumen 15 (`1cc8:6560`, función 5).

El secuenciador (`1cc8:6fd0`, lee eventos en `71bf`, cuenta el tiempo en la
interrupción del reloj `70d7`) llama al controlador (`lcall [DS:328c]`) con
`al` = estado & F0, `ah` = canal, `dl`/`dh` = datos; el sistema exclusivo
va con su longitud en `cx` y los datos en `es:bx` (`7205`). Los meta
eventos: 2F fin de pista, 51 tempo, 07 (texto) guarda su primer byte en
`DS:3189`. Antes de cada canción reinicia el controlador.

Controlador AdLib (datos en `1b4c:0000` de la imagen; tabla de funciones en
`1b4c:0004`):

| Función | Dirección | Qué hace |
|---|---|---|
| 0 / 1 | `b068` / `b075` | detectar; empezar (registro 01=20, BD=0) |
| 2, 4 | `b172` | reiniciar: todas las voces calladas, canal n = instrumento n, sin trasponer, sin curvas de tono |
| 5 | `b1ad` | volumen 0-15: atenuación `3F − v·4` (15 → 0) |
| 6 | `b246` | instrumentos (`ah` cuántos, `es:bx` dónde) |
| 8 | `b325` | soltar nota: la voz con esa nota y canal, quitando el bit de tecla (`B0`) |
| 9 | `b2b4` | tocar nota: busca voz libre de forma rotatoria (`b5f0`; si no hay, la nota no suena), carga el instrumento (`b423`), frecuencia y tecla (`b55d`) |
| B | `b383` | controladores: solo el rango de la curva de tono (RPN 0 con 64/06/26); el volumen (7) se ignora |
| C | `b256` | cambio de instrumento |
| E | `b3ae` | curva de tono: semitonos y fracción, vuelve a dar frecuencia a las voces del canal |
| F | `b11c` | sistema exclusivo del juego (ver FORMATOS) |

- 9 voces de 2 operadores; los operadores de cada voz, en `1b4c:0197`.
- El nivel (registro 40) del portador, y del modulador si suenan los dos,
  sigue a la fuerza de la nota: `((nivel & 3F) + 40) · E1 / (fuerza + A1)`,
  entre 40 y 7F, menos 40.
- Frecuencias: tabla de 14 palabras en `1b4c:0030` (una nota por debajo y
  una por encima de la octava); la nota 31 es el do de la octava 0. La curva
  de tono interpola entre dos notas de la tabla.
- Rango de la curva al empezar: 12 semitonos (`1b4c:0215`).

## Guardias y combate (2026-12-12)

Traducido en `core/pop1dos/playGuards.cpp` y `playFight.cpp`. El guardia es
el personaje `Guard` (`DS:44d6`), con la misma forma que el del príncipe
(`DS:4556`); `charid` dice quién es: 1 sombra, 2 guardia (también el gordo y
Jaffar: cambia solo el dibujo), 4 esqueleto, 0x18 ratón. Los datos de cada guardia salen del nivel (ver
`FORMATOS.md`).

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:7597`…`7636` | `loadkid`, `savekid`, `loadshad`, `saveshad`, `loadkid_and_opp`… | Copian al príncipe o al guardia a `Char` (`DS:3f1e`) y al otro a `Opp` (`DS:4f70`). |
| `1000:3c12` | `enter_guard` | Al entrar en una habitación pone a su guardia: sitio, habilidad, color, vida (`tbl_guard_hp`, `DS:0fec`). |
| `1000:3df5` | `leave_guard` | Al salir, guarda dónde quedó el guardia en los datos del nivel. |
| `1000:3e9e` | `follow_guard` | El guardia persigue al príncipe a la habitación de al lado. |
| `1000:3d69` | `check_guard_fallout` | El guardia que cae por debajo de la habitación desaparece (y la sombra del nivel 12 vuelve). |
| `1000:1103` | `play_guard_frame` | El cuadro del guardia: `play_guard` (`1000:7ed9`, control según habilidad), secuencia, caída, choques. |
| `1000:4276`… | `autocontrol_opponent` y los demás `autocontrol_*` | Lo que hace solo cada personaje: guardia (ve, avanza, ataca, para), esqueleto, sombra de los niveles 4, 5, 6 y 12, Jaffar, ratón. Las probabilidades salen de las tablas por habilidad: `strikeprob DS:0f44`, `restrikeprob 0f5c`, `blockprob 0f74`, `impblockprob 0f8c`, `advprob 0fa4`, `refractimer 0fbc`, `extrastrength 0fd4` (12 palabras cada una). |
| `1000:481a` | `check_sword_hurting` | Si la espada del príncipe toca al guardia (o al revés) en el cuadro del golpe. |
| `1000:46cd` | `hurt_by_sword` | Quita vida (más con `extrastrength`), empuja hacia atrás o mata; sonido 12 si es el guardia, 13 si es el príncipe (visto en las pruebas). |
| `1000:4856` | `check_hurting` | El golpe de uno contra el otro: parado (sonido 11) o herida. |
| `1000:1516` | `check_sword_vs_sword` | Las dos espadas a la vez. |
| `1000:6e95`… | `draw_sword`, `control_with_sword`, `swordfight`, `sword_strike`, `parry`… | Sacar la espada y las teclas en combate. |
| `1000:491f` | `check_skel` | En el nivel 3, el esqueleto del suelo se levanta cuando el príncipe vuelve con la puerta de salida abierta. |
| `1000:541c` / `548e` | `check_mirror` / `jump_through_mirror` | El espejo del nivel 4: la imagen del príncipe y la sombra que sale al atravesarlo. |
| `1000:c438` | `add_guard_to_objtable` | Dibujo del guardia; la sombra (tipo 1) se dibuja con OR y luego XOR un píxel a la derecha. |
| `1000:1314` / `13c6` | `draw_guard_hp` | La vida del guardia abajo a la derecha (imagen 0 de su grupo, cada 7 píxeles desde x 314); con un solo triángulo parpadea. |

**Uniones con la sombra** (nivel 12): `united_with_shadow` (`DS:5080`) cuenta
hacia atrás; mientras es par el príncipe se dibuja como la sombra, y con 2
suena el 41. Después el suelo escondido aparece al pisar el vacío
(`check_on_floor`).

## Escenas (2026-12-13)

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:3638` | `cutscene` | Prepara una escena: grupos 8 (`PV.DAT` 950), 9 (980), 3 (800), 4 (850, o 900 con la princesa de las escenas); habitación, alfombra (OR) y 6 estrellas; espera al sonido; llama a la escena (`DS:44c4 = 1` mientras dura). |
| `1000:2944` | `play_cutscene_frame` | Un cuadro: `play_seq` del príncipe y de la princesa/visir, destello, dibujo, estrella que brilla, sonido siguiente; una tecla corta la escena. |
| `1000:3998`, `1000:3a9c` | | Fundido de entrada y de salida de las filas `0x6689` (2 ticks por paso) con los cuadros en marcha. |
| `1000:2f3c` | | La escena del título (la princesa, el visir, el reloj). |
| `DS:10b2` | | Tabla de escenas por nivel (16 punteros lejanos): 2 y 6 `2f08`, 4 `2ed4`, 8 `2c95`, 9 `2cff`, 12 `2e75`. |
| `1000:2e1f` | | Tiempo agotado (`1000:35ff`, salvo en la demostración). |
| `1000:2d64` | | El final; después `1000:333a`: música 56, página 3 de la historia, palacio, Salón de la Fama, título. |
| `DS:ed4`, `DS:ef8`, `DS:efe` | | Estrellas (x, y, estado), sus colores y los umbrales del reloj de arena (6, 17, 33, 65 minutos). |

## Teclas y partidas (2026-12-13)

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:05a1` | `process_key` | Las teclas: Ctrl+A (1), Ctrl+G (7) guardar, Ctrl+J (`0x0a`), Ctrl+K (`0x0b`), Ctrl+R (`0x12`) reiniciar, Ctrl+S (`0x13`) sonido, Ctrl+V (`0x16`) versión, Esc (`0x1b`) pausa, Espacio tiempo, Mayús+L; trucos en `1000:07ca` si `DS:12c != 0`. |
| `1000:1650` | `do_paused` | Lee las teclas; con `DS:507a` enseña «GAME PAUSED» (`DS:b78`) y espera otra tecla. |
| `1cc8:66d5` | | Sonido sí/no (`DS:3188`). |
| `1000:1f13`, `1000:1ff3` | `save_game`, `load_game` | `PRINCE.SAV`: 4 palabras: minutos (`DS:516e`), ticks (`DS:5172`), nivel, vida al empezar el nivel (`DS:4806`). «GAME SAVED» `DS:ba2`. |
| `1000:17ac`, `1000:17bb` | | Trucos I (pantalla al revés) y W (caer como una pluma). |

Textos: `DS:b1e` «SOUND ON», `DS:b28` «SOUND OFF», `DS:112` versión,
`DS:b32`/`b48`/`b56` joystick, `DS:b6a` «KEYBOARD MODE», `DS:268` y `DS:27c`
los formatos de los trucos c y C.

## Salón de la Fama y demostración (2026-12-13)

| Dirección | Nombre | Qué hace |
|---|---|---|
| `1000:38db`, `1000:3886` | | Leer y escribir `PRINCE.HOF` (`DS:f38`): número (`DS:4258`) y 6 entradas de 29 bytes en `DS:5a8a`. |
| `1000:3803` | | La lista: nombre a la izquierda, tiempo a la derecha (`"%d:%02d"`, `DS:f2f`, minutos − 1 y ticks / 12). |
| `1000:3932` | | Un texto con sombra negra (un píxel abajo y a la derecha), color `0xb7`. |
| `DS:ea4` | | Rectángulos de las 6 líneas. |
| `1cc8:0538` | | Escribir el nombre: caja de color `0xb7`, letras `0xbe`, «_» que parpadea cada 6 ticks; Retroceso borra, Intro acaba (no vacío), Esc vacía. |
| `1cc8:3e99` | | Coloca un texto en un rectángulo: vertical y horizontal (−1, 0, 1). |
| `1000:7e9d` | | La demostración: movimientos de `DS:1034` (tiempo, movimiento); con la espada pelea como un guardia de habilidad 10; muerto el guardia, se para. |
| `1000:0a16` | | En el nivel 0, al llegar a la habitación 24 se vuelve al título. |
| `1000:5db5` | `clear_coll_rooms` | Al empezar un nivel, las paredes recordadas a −1. |

## Altavoz del PC (2026-12-13)

Código en `pcSpeaker.cpp`. Con el altavoz (`stdsnd`), todos los sonidos
salen de `IBM_SND1-2.DAT` y por un solo altavoz: uno nuevo para el anterior.

| Dirección | Qué hace |
|---|---|
| `1cc8:6698` | play_sound_from_buffer: tipo con bit 0 → digitalizado (`6954`), bit 1 → MIDI (`69d7`), si no → altavoz (`6a6c`) |
| `1cc8:6a6c` | Empieza un sonido del altavoz: para el anterior (`6919`), pone el reloj a la palabra del sonido (interrupciones por segundo, `7392`), primera nota en la primera interrupción, sin vibrato (`DS:3241`=0), canal 2 del reloj en modo cuadrado (`out 43, b6`) |
| `1cc8:6add` | En cada interrupción: resta 1 a la duración (`DS:3240`, un byte); al llegar a 0 lee la nota siguiente (`6b45`); si no, con vibrato, mueve el divisor |
| `1cc8:6b45` | Nota: frecuencia 0 → apaga el altavoz; ≥ 0x13 → lo enciende (si el sonido está activado, `DS:3188`) y divisor = 0x1234DC / frecuencia; 1 → vibrato = duración, sigue; 2 → `DS:3189` = duración, sigue; otra → fin: vuelve a la primera nota si el tipo lleva `0x80` (y nadie pidió parar, `DS:31b4`, siempre 0), si no para (`6919`) |
| `1cc8:6919` | Para el altavoz (`in 61` & FC) |

Vibrato (`6b19`): al empezar una nota, paso = (divisor / 128) / vibrato en
coma fija 8.8 (`DS:323e`), contador = vibrato (`DS:323c`). En cada
interrupción el contador baja; al llegar a 0 vale 2·vibrato y el paso cambia
de signo; la parte fraccionaria se acumula en `DS:3242` y la entera (con su
acarreo) se suma al divisor.

La puerta de salida (15) se repite mientras se abre; cuando acaba de abrirse
`animate_leveldoor` (1000:8ff1) llama a `stop_sounds`.

## Tandy y Game Blaster (2026-12-13)

Código en `tandyMusic.cpp`, `gameBlasterMusic.cpp` y `musicDriver.cpp` (el
secuenciador común). `1000:254e` convierte el nombre de la línea de órdenes
(lo que escribe `SETUP.EXE`) en un número de aparato para la música y otro
para los efectos: stdsnd 0, adlib 1, gblast 2, sblast 3, ibmg 5, midi 6,
tandy 7, disney 8, mvpas 9, compuadd 10. La tabla `DS:31be` (8 bytes por
aparato − 1) tiene el controlador digital y el de música (punteros lejanos):

| Aparato | Digital | Música | Instrumentos |
|---|---|---|---|
| 1 adlib | `1cc8:6cfe` | `b048` | recurso 1 |
| 2 gblast | — | `b650` | recurso 1 |
| 3 sblast | `c82e` | `b048` | recurso 1 |
| 5 ibmg (IBM PS/1) | `cbdc` | `bbea` | recurso 2 |
| 6 midi | — | `c09e` (MPU-401) | — |
| 7 tandy | `cd8e` (su DAC) | `c34c` | recurso 2 |
| 8 disney | `c9fc` | — | — |
| 9 mvpas | `d570` | `b048` | recurso 1 |
| 10 compuadd | `c92c` | `b048` | recurso 1 |

`1cc8:6560` los arranca: función 1 de cada uno (bit 1 de `DS:3187` = hay
digital, bit 2 = hay música; lo que devuelve el de música son las llamadas
por segundo a su función 3, `DS:31b0`), función 6 con los instrumentos
(`ah` cuántos, `es:bx` tras ese byte) y volumen 15. Sin controlador digital
los efectos salen por el altavoz (`IBM_SND*.DAT`): con el Game Blaster, la
música por sus chips y los efectos por el altavoz.

### Tandy (`1cc8:c34c`, datos en `DS:351c-3551`)

Funciones 0-6 por número; los mensajes, por la tabla `1cc8:c36a`
(estado − 80, de 10 en 10).

| Función | Dirección | Qué hace |
|---|---|---|
| 0 / 1 | `c46f` / `c3a3` | detectar (puerto C0 o 1E0); empezar: volumen 15 (`3551`), un instrumento propio (`1ba1:0000`, 5 bytes), reiniciar; devuelve 60 (llamadas por segundo) |
| 2, 4 | `c63e` | reiniciar: rango de curva 12 (`354a` = 0C00), RPN FFFF, sin trasponer; voz n = canal n con el instrumento n (o el 0), calladas |
| 3 | `c3f4` | un paso de la envolvente de cada voz |
| 5 | `c3db` | volumen máximo de las voces (0-15) |
| 6 | `c3cd` | instrumentos |
| 80 / 90 | `c4ac` / `c4a8` | soltar / tocar nota (90 con fuerza 0 = soltar) |
| B0 | `c438` | solo el rango de la curva de tono (RPN 0 con 64/65, 06 y 26) |
| C0 | `c61b` | cambio de instrumento |
| E0 | `c596` | curva de tono: interpola el divisor entre la nota y la siguiente |
| F0 | `c68c` | sistema exclusivo, tipos 0 y 7: solo trasponer |

- 3 voces fijas: el canal MIDI n (0-2) es la voz n; los demás canales no
  suenan. 13 bytes por voz desde `DS:351c`: nota, fuerza (fuerza/16 − 4),
  número de voz, puntero al instrumento, etapa, pasos que quedan, nivel
  (8.8) y paso (8.8).
- Divisor de cada nota: 128 palabras en `1cc8:c72e` (0 = no suena; la
  primera es la nota 33, divisor 3F9 = 110 Hz: todo suena una octava por
  encima de la nota MIDI). Se escribe al chip SN76496 con `out dx, ax`: el
  byte 80 | voz·20 | 4 bits bajos y luego los 6 altos.
- Envolvente (`c509`), de los 5 bytes del instrumento: sube en byte 0 pasos
  hasta el nivel del byte 1, baja en byte 2 pasos hasta el del byte 3, se
  queda ahí, y al soltar baja en byte 4 pasos hasta 0 (0 pasos = se calla
  ya). Sin subida, la bajada se hace dos veces (la etapa sigue en 1). Paso =
  diferencia · 256 / pasos (`c52a`); el primero se da al empezar.
- Volumen (`c6f8`): nivel + fuerza, entre 0 y el volumen máximo; el byte
  90 | voz·20 | (15 − volumen).
- Partes del original que no se alcanzan: la máscara de canales
  (`DS:3543`) no la cambia nadie (el código del sistema exclusivo que lo
  haría, `c6bd`, no se alcanza); la dirección negativa de la curva de tono
  depende de un bit que siempre es 0. El controlador 26 (centésimas) divide
  25600 entre el valor: por debajo de 101 el procesador se para (aquí se
  deja como estaba).

### Game Blaster (`1cc8:b650`, datos en `1b6e:0000` de la imagen)

Funciones por la tabla `1b6e:0004` (mensajes: estado / 16).

| Función | Dirección | Qué hace |
|---|---|---|
| 0 / 1 | `b686` / `b698` | detectar (`d4c9`); empezar: 13 pares registro-valor (`1b6e:0054`) a los dos chips, instrumento propio (`1b6e:003b`), reiniciar; devuelve 60 |
| 2, 4 | `b743` | reiniciar: voces libres y calladas, copia de registros a 0, 9 pares (`0056`), canales (`b778`: máscara FFFF, sin trasponer) |
| 3 | `b9ea` | escribe lo que dejó el paso anterior (`bb3c`) y da un paso a las 12 voces |
| 5 | `b74d` | volumen: solo importa si es 0 (no suena nada nuevo) |
| 6 | `b752` | instrumentos, y vuelve a preparar los canales |
| 80 / 90 | `b815` / `b7d2` | soltar / tocar nota |
| C0 | `b764` | cambio de instrumento (vuelve a preparar el canal) |
| F0 | `b6c6` | sistema exclusivo, tipos 0 y 2: trasponer, callar o volver a oír un canal |
| A0, B0, D0, E0 | `b6c5` | nada (sin controladores ni curva de tono) |

- Dos SAA1099 (puertos base y base+2; registro en base+1, valor en base),
  6 tonos cada uno: 12 voces de `0x1e` bytes desde `1b6e:008c`. Al tocar,
  la primera voz libre y callada, si no la primera libre; si no, no suena.
- **Fallo del original** (`b86c`): prepara el canal desde el instrumento
  del programa sumando su posición a `bx`, pero lee con `si`: todos los
  canales usan el primer instrumento. Se hace igual.
- Del instrumento (bytes de AdLib): `0A` (4 bits altos → subida por la
  tabla `0224`, bajos → bajada `0234`), `0B` (altos → nivel que se queda
  `0244`, bajos → caída al soltar `0254`), `03` bit 40 vibrato (6 pasos con
  `0D` bit 40, si no 3), `08` bit 80 trémolo (12 con `0D` bit 80, si no
  6; cada 5 pasos), `08` & 0F > 1 → una octava más.
- Nota (`b906`): (nota + trasponer como byte sin signo + 3) / 12 − 2 +
  octava de más, entre 1 y 7; la frecuencia del resto, en `1b6e:01f4` (un
  byte de cada 4). Al ser un byte sin signo, trasponer hacia abajo sube la
  nota casi 200 notas (fallo del original).
- Lado: canal par → solo derecha (amplitud & F0), impar → solo izquierda
  (& 0F).
- Paso (`b9ea`): subida hasta FF, bajada hasta el nivel que se queda, y
  ahí trémolo; vibrato sobre el byte de frecuencia (pasando de byte cambia
  la octava). Una voz soltada queda libre y baja su volumen en su caída (11
  si no tiene). Lo calculado va a una copia de los registros (`1b6e:006e`,
  15 por chip) que se escribe en el paso siguiente.

## Modos EGA y CGA (2026-12-13)

| Dirección | Qué hace |
|---|---|
| `1000:17df` | Elige el modo: palabras de la línea de órdenes `mcga`/`vga` → 5, `tga` → 4, `ega` → 3, `cga` → 1, `hga`/`herc` → 2; si no hay, el de `SETUP.CFG`. Luego `1cc8:388d` lo pone. |
| `1cc8:388d(modo)` | Pone el modo de vídeo y copia la tabla de dibujadores del modo a `DS:3156` (8 punteros): CGA `1cc8:24d4` (tabla `CS:2535`), Hercules `348f`, EGA `5083` (`CS:5166`), Tandy `4163`, VGA `5d8e`. |
| `1cc8:24d4` | CGA: modo 4 de la BIOS (320×200, 4 colores). La paleta queda la de la BIOS: la 1 brillante (negro o fondo, cian claro, magenta claro, blanco). |
| `1cc8:5083` | EGA: modo `0Dh` y registros de paleta `CS:506a`: `00 01 02 03 04 05 06 07 10 11 12 13 14 00 16 17` = los 16 colores de siempre, salvo el **13, que es negro** (un negro que no es transparente). |
| `DS:382` | Letra de los decorados por modo: 1 y 2 → `C`, 3 y 4 → `E`, 5 → `V` (`CDUNGEON.DAT`, `EPALACE.DAT`...). Los demás archivos (príncipe, guardias, título) son los mismos en todos los modos. |
| `1cc8:80aa` | `copy_palette`: en EGA y Tandy lee los 32 bytes de la cabecera del grupo a partir del byte 68 (64 cifras de 4 bits, la alta primero, `1cc8:8060`) y hace dos tablas de 256 bytes (dos píxeles por byte). En CGA lee los 16 bytes desde el byte 52 (64 números de 2 bits, los altos primero, `1cc8:8004`). |
| `1cc8:7652` | EGA: pasa cada imagen de 16 colores a los colores de la tabla. |
| `1cc8:7745` | Tandy: lo mismo, sin planos. |
| `1cc8:7514` | CGA: lo mismo, a 2 bits por píxel. |
| `1000:326b` | Destello de color c: VGA cambia el color 0; EGA pone el registro de paleta 0 a `DS:2c9a[c]` (el color c de siempre); Tandy `DS:2caa[c]`; CGA cambia el color de fondo a c (`int 10h AH=0Bh`, con el bit de brillo). `1000:32e4` lo deshace (negro). |
| `1cc8:13ba` | `draw_image_transp`: en EGA dibuja la imagen como máscara (negro donde no es 0) y luego con OR, así que es transparente donde el color **ya convertido** es 0. En CGA la máscara sale de la imagen original con la tabla `DS:2a8a` (0 → 0, el resto → 3): transparente donde el píxel **original** es 0; el negro del dibujo tapa. |
| `CS:3053` | CGA, dibujar con un modo: solo cuenta `modo & 7` (0 copiar, 1 borrar, 2 OR, 3 XOR; 4-7 lo mismo con la imagen invertida) y el 9 (negro donde la imagen no es 0). Sin colores sueltos. |

La tabla de colores de cada grupo de imágenes (cabecera, ver FORMATOS)
tiene **cuatro** versiones de los 16 colores: una para los píxeles de
columna par y otra para los de columna impar, y otro par para las filas
alternas. Así un color se puede dibujar con una trama de 2×2 de dos colores
(«dithering»). En EGA las filas se cuentan desde abajo de la imagen (la de
abajo, primer par); en CGA, desde arriba. En los decorados EGA la tabla es
la identidad (`0123...ef`): ya están dibujados en colores EGA.

Otras diferencias por modo, en el dibujo:

| Dirección | Qué cambia |
|---|---|
| `1000:aa3d`, `1000:af0a` | Los muros (grupo 7, parte de abajo y de delante) se dibujan en la mazmorra y, **fuera de VGA, también en el palacio**. `wall_pattern` no se llama en CGA ni Hercules. |
| `1000:c7a3` | `wall_pattern`: las marcas propias del palacio solo en VGA; fuera de VGA el palacio usa los ladrillos de la mazmorra (imágenes 11-13), sin las marcas. |
| `1000:ba5a` | `alter_tile`: en CGA y Hercules no mira los muros vecinos y deja a **todos los muros la variante 3** (sus archivos solo traen esa pieza, la 3 abajo y la 4 delante). |
| `1000:c196` | La sombra de espaldas al príncipe se pinta como silueta (`0x4f`) salvo en EGA. |
| `1000:22c6` | `load_title_images` en EGA y Tandy: el valor 14 del grupo de la historia (fondo de las páginas) pasa al color 1 (azul) con el parámetro 1 y al 4 (rojo) con el 0. |
| `1000:333a`, `1000:3932` | Textos del Salón de la Fama: `0xb7` y `0xbe` en VGA; 15 y 0 en los demás modos. |
| `1000:3c12` | Los colores de cada guardia (`DS:5a7a`), solo en VGA. |
| `1000:02fe` | Los colores 12 y 6 cambiados al empezar, solo en VGA. |
| `1cc8:19e5`, `1cc8:1cbf`, `1000:3998`, `1000:3a9c` | Los fundidos son de VGA; los demás modos usan `1cc8:18af` (sin estudiar). |

Más (2026-12-13):

| Dirección | Qué hace |
|---|---|
| `1cc8:18af(espera, pasadas, rect, imagen)` | Los fundidos fuera de VGA: en 5 pasadas de 4 ticks, la pasada p copia de la imagen oculta las filas p, p+5, p+10... (o las pone negras si no hay imagen). |
| `1000:3998`, `1000:3a9c` | Escenas fuera de VGA: al entrar se dibuja un cuadro y se muestra con la persiana (en EGA/Tandy antes se ponen negros los colores 1-15 y se borra la pantalla); al salir, persiana a negro. Los cuadros se paran durante la persiana. |
| `1cc8:4163` | Tandy: modo 9 de la BIOS (320×200, 16 colores) y registros de paleta `CS:4152` = `0..12, 0, 14, 15` (el 13 negro, como en EGA). Dibuja como EGA (tablas de `copy_palette`, transparente donde el color convertido es 0, tabla de máscaras `CS:4f29`). |
| `1cc8:348f` | Hercules: pantalla de 360×348 a 2 bits por punto doble (`CS:350f`: alto `0x15c`, ancho `0x168`), con los dibujadores del CGA; `1000:18c8` centra los 320×200 del juego (desplazamiento 20, 74). Cada valor de 2 bits son dos puntos (apagado/encendido). El color de fondo de los destellos no existe en su BIOS. |
| `1000:18fe` | Palacio en VGA: al cambiar de habitación, los colores de las piedras de los muros: 3 filas × 4 líneas × 11 piedras, `0x66+azar(3)` en las líneas pares y `0x61+azar(3)` en las impares, sin repetir el anterior; semilla = la habitación. |
| `1000:b320`, `1000:b7fc` | `add_wipetable`: rectángulos de un color (hasta 300); se pintan antes de la tabla de atrás (capa 0) o antes de la de delante (capa 1). |
| `1000:c7a3` (palacio, VGA) | Cada muro: 5 rectángulos con los colores de sus piedras y los bordes (imágenes 3-17 del grupo 7, una de dos al azar) pintados con el color 6 (`0x46`). |

## La versión 1.0 (2026-12-13, rama `dos10`)

Copia de trabajo: `PRINCE.EXE` de 129.504 bytes (CRC `2EA59CC1`, texto
«PRINCE OF PERSIA  V1.0»), de trabajo en la carpeta `pop1-data-10`. La
otra 1.0 (123.335 bytes, `D:\Abandonware\Prince of Persia\PoP1`, de trabajo
en `pop1-data-10es`) es **la misma 1.0 traducida al español**: ver «La 1.0 en
español» al final.

- **Archivos**: `LEVELS.DAT`, `KID.DAT`, los guardias, `PV.DAT`, `FAT.DAT`,
  `SHADOW.DAT`, `VIZIER.DAT` y los de EGA/CGA son iguales que en la 1.3.
  Cambian (mismos números de recurso, otro contenido): `VDUNGEON.DAT` (72
  imágenes), `VPALACE.DAT` (5), `TITLE.DAT` (3), `SKEL.DAT` (2), los
  `DIGISND*.DAT` y los `MIDISND*.DAT`. `PRINCE.DAT` no trae los recursos 20
  (el tinte de los niveles) ni 65535. No hay `MT32SND*.DAT` ni `SETUP.EXE`.
- En Ghidra: `PRINCE10.EXE` en el mismo proyecto (`run.ps1 -Program
  PRINCE10.EXE ...`), con `FixNearCalls` pasado (34 llamadas, 2 funciones
  nuevas): 830 funciones. Cabecera de 0x18b0 bytes; entrada `26ac:02bc`;
  **DGROUP `2ace`** (`MOV DI,0x1ace` del arranque; en la 1.3, `2ba3`).
- **El código está repartido en muchos más segmentos** (`124f`, `1368`,
  `147f`, `1532`, `15de`, `16cb`, `1855`, `19c2`, `1c79`, la biblioteca de C
  en `28d5`-`29f8`...): las direcciones de código de la 1.3 no sirven.
- **Funciones emparejadas** por su huella (`tools/ghidra/FunctionPrints.java`:
  instrucciones sin direcciones): de las 848 de la 1.3, 418 son idénticas en
  la 1.0, 168 casi (parecido ≥ 0,85) y 102 con cambios; 160 no tienen
  pareja (sobre todo `1cc8:65xx`-`74xx` y `1cc8:d1xx`-`e1xx`, y teclas y
  opciones en `1000:02xx`-`0axx`). En la 1.0 quedan 142 sin pareja (gran
  parte en `1c79:6exx`-`8cxx`: otro código de sonido).
- Cambiadas entre las que ya tienen nombre: `pop_main`, `load_level_graphics`
  (sin tinte), `start_game`, `process_key`, `do_startpos`, `load_level`,
  `save_game`/`load_game`, `get_tile`, `get_tile_to_draw`, `trigger_button`,
  `alter_tile`, `draw_tile_anim`, `show_title` y las de abrir y descomprimir
  los `.DAT`. Falta ver en cada una si cambia lo que hace o solo cómo está
  compilada.
- **Datos (DS)**: unos 11.700 de los 13.904 bytes de la 1.3 están en la 1.0,
  en tramos corridos (p. ej. `DS:10e6`-`199c` de la 1.3 = `DS:0fd6`-`188a`
  de la 1.0, −0x112; `DS:2386`-`2910` = −0x112). Tablas del motor sin
  pareja en la comparación: `DS:0378` (nombres de los guardias), `DS:03b2`
  (tinte, no existe), `DS:0f44` y `DS:0fbc` (habilidades de los guardias),
  `DS:10b2` (escenas: punteros al código) y las de los controladores de
  música (`DS:0215`, `DS:0224`, `1b4c`, `1b6e`, `c72e`...).

### Lo que se hace distinto con la 1.0 (comprobado en Ghidra)

- **Direcciones de datos**: el motor pregunta con las de la 1.3 y
  `PrinceExe` las traduce por tramos (`kStretches10` en `princeExe.cpp`):
  `0112` → `0a06`; `0186`-`0214` +108; `0231`-`02a5` +92; `02ea`-`03b2` +66;
  `03d2`-`03ff` +34; `0a5a`-`0b32` −300; `0b32`-`0c51` −276; `0c51`-`2a78`
  −274; `2a82`-`2fca` −276; `3116`-`316a` −276. En cada tramo todos los
  bytes distintos son punteros movidos o diferencias reales que se leen
  solas: el sonido 49 se puede cortar (`DS:261d`), la prioridad de los
  sonidos 10 y 48 (`DS:2630`, `DS:2656`). Los punteros que guardan los
  propios datos (secuencias, nombres de los guardias) se leen con
  `nativeByte`/`nativeWord` en la dirección de la 1.0.
- **Escenas**: la tabla `DS:10b2` (en la 1.0 `DS:0fa0`) guarda punteros
  lejanos al código, `124f:xxxx` en la 1.0. El código de las escenas es el
  mismo instrucción a instrucción (comparado: solo cambian las direcciones y
  una llamada a `stop_sounds`); el motor convierte `034d`, `03b7`, `0525`,
  `0584`, `05b8` en `2c95`, `2cff`, `2e75`, `2ed4`, `2f08` de la 1.3
  (`cutsceneBeforeLevel`).
- **Espada del esqueleto** (blitter `0x4f` en el nivel 3): no existe en la
  1.0 (`19c2:20ca`).
- **Tinte de los niveles**: no existe (sin `DS:03b2` ni el recurso 20).
- **Créditos**: la página se dibuja en x = `0x1a` (la 1.3, `0x17`) y trae
  otros nombres (Leila Bronstein; sin Michael Barrett). Traducciones: clave
  `credits10`.
- **Teclas** (`process_key`, `1000:04cd`): los trucos funcionan también en el
  nivel 15. En el nivel 15, Shift+L va al nivel de `DS:009e` (el nivel de la
  protección contra copia, como `DS:012e` de la 1.3): sin protección, el
  motor no lo usa. La palabra de los trucos es `megahit` (la 1.3,
  `improved`); el motor acepta las dos.
- **Guardar** (`save_game`, `1000:1d45`): si falla, además del texto suena
  un pitido del altavoz que el exe guarda en `1a90:0000` (1000 Hz, 20
  interrupciones de 60 Hz); el motor lo toca con `play_speaker_data`.
- **Arranque**: no lee `SETUP.CFG`; los números de la protección se sacan
  antes del título (no importa: el motor no tiene protección).

### Sonido y música de la 1.0

- **Dispositivos** por la línea de órdenes (`1000:1f7b`): `stdsnd` 0,
  `adlib` 1, `gblast` 2, `sblast` 3, `covox` 4 (Covox Sound Master; el motor
  no lo tiene), `ibmg` 5 (PS/1), `tandy` 6. Instrumentos: los 1-3 usan el
  recurso 1 de `PRINCE.DAT` (18 instrumentos en la 1.0, ninguno de
  percusión), los 4-6 el recurso 2 (igual que en la 1.3).
- **Secuenciador** (`1c79:866c`, `8855`; reloj en `877b`): cuando la pista 0
  llega a su final, la canción acaba (y puede repetirse): lo que quede de
  las otras pistas se corta. Solo las canciones 35 y 36 tienen pistas más
  largas que la 0. `readMidiFile(..., endWithFirstTrack)`.
- **AdLib** (`1c79:68fe`, datos en el segmento de imagen `1a73`): igual que
  el de la 1.3 (escala de volumen, reparto de voces, sysex), pero sin
  controladores ni curva de tono (funciones B y E vacías) y con 12
  frecuencias en `0x30` (0x200…0x3c7). Ranuras en `0x192`.
- **Tandy** (`1c79:890e`, datos en `1ac9`): mismas voces y envolventes, 60
  interrupciones por segundo, sin controladores, curva de tono, sysex ni
  transporte. Su tabla de notas (`0c79:8a59` del código) viene ya preparada
  para el chip (byte bajo `0x80 | 4 bits`, alto 6 bits); deshecha, da los
  mismos divisores que la 1.3. Instrumento por defecto en `1ac9:002c`.
- **Game Blaster** (`1c79:7a28`, datos en `1a92`): el 97,7 % del código es
  el de la 1.3; datos iguales salvo la tabla de funciones.
- **Altavoz** (`1c79:7640`, interrupción `76a0`): igual que la 1.3.
- `play_sound_from_buffer` (`1c79:7220`): como el de la 1.3 (tipo por los
  bits bajos; digitalizado en `1c79:74f0`, que solo toca 8 bits).

### La 1.0 en español

`PRINCE.EXE` de 123.335 bytes (CRC `15F474BB`) **comprimido con EXEPACK**
(el compresor del enlazador de Microsoft). Descomprimido
(`util/exepack.cpp`) es la misma imagen de 123.184 bytes que la 1.0 inglesa,
con el mismo arranque, y solo 389 bytes distintos: los textos del
segmento de datos traducidos en su sitio («NIVEL 2», «FALTAN 60 MINS.»,
«EN PAUSA»...) y un parche que salta la protección contra copia (código en
`DS:0008`, llamado desde `0496:0000`; `DS:009e` = 2). De los demás
archivos solo cambia `TITLE.DAT` (51.924 bytes: los dibujos de la historia,
créditos «Traducido por» y letreros en español). El motor la lee como la
1.0 (`PrinceExe` sin cabecera), así que todo lo de arriba vale igual.

