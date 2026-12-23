# Prince of Persia de FM Towns (Riverhill Soft, 1992, Japón)

Estudio de la versión de FM Towns, la que sigue después de DOS y Super
Nintendo. Aquí va lo aprendido de su CD y de su código (con direcciones).

## La copia de trabajo

- Del usuario: una imagen de CD CloneCD (`.img` con `.ccd`, `.cue` y `.sub`),
  «Prince of Persia (1992)(Riverhill Soft)(Jp)». Copia de trabajo en
  `D:\decompilados\pop1-fmtowns` (la de Descargas no se toca).
- Archivos sacados para estudiar: `pop1-fmtowns\files` (los del CD) y
  `pop1-fmtowns\files\PRI1` (los de dentro de `PRI1.DAT`), con
  `tools/fmtownsCd.py` y `tools/fmtownsDisk.py`.
- `PRI.DOC`: «Prince of Persia (CD-ROM), (C) 1992 Riverhill Soft, (C) 1990
  Broderbund, (C) 1989 Jordan Mechner; según la versión de 1989».

## El CD

- 17 pistas: la 1 de datos (ISO 9660, sectores de 2352 bytes, unos 4 MB) y
  de la 2 a la 17, **audio de CD** (unos 40 minutos: la música grabada).

| pista | segundos | pista | segundos |
|---|---|---|---|
| 2 | 336 | 10 | 21 |
| 3 | 129 | 11 | 60 |
| 4 | 358 | 12 | 15 |
| 5 | 65 | 13 | 139 |
| 6 | 169 | 14 | 68 |
| 7 | 86 | 15 | 170 |
| 8 | 66 | 16 | 394 |
| 9 | 150 | 17 | 228 |

- La pista de datos arranca su propio sistema (`IO.SYS`, `TBIOS.SYS`,
  `TBIOS.BIN`, `DRIVE_R.IMG`, un disco en memoria de «TOWNS SYSTEM
  V1.1L30»); `CONFIG.SYS` termina en `shell=q:main.com`: el juego es
  **`MAIN.COM`** (51.512 bytes, código x86 de 16 bits).
- Otros: `RHLOGO.DAT` (logo de Riverhill), `TITLE3.DAT`, `ENDING4.DAT`,
  `PRI.TON` (sonidos del chip FM), `TMD.DAT` y `END.TMD`, `TPLAY_R.COM`,
  `SUBPROG.COM`, `IPL98.COM` (el nombre apunta a la PC-98), `CONTROL.EXE`,
  `TMENU.*`, `RUN386.EXE`, `T_OAK2.EXE` y diccionario (el sistema de
  Fujitsu), y **`PRI1.DAT`** (1.261.568 bytes).

### Las formas de la imagen (`util/cdImage`)

Los jugadores la tienen de varias formas; todas se leen igual:

- `.ccd` con su `.img` (CloneCD, la del usuario): la tabla de pistas del
  `.ccd`, todo en el `.img`.
- `.cue` con un solo `.bin`/`.img`: cada pista desde su `INDEX 01`. El
  `.cue` del usuario lo escribe `INDEX 1` (sin el cero): antes no se
  entendía y, sin el `.ccd`, la música habría salido mal.
- `.cue` con un archivo por pista (como las copias de Redump: «Track
  01.bin», «Track 02.bin»…, cada pista de audio con 2 segundos de pausa
  delante, `INDEX 00` e `INDEX 01 00:02:00`): cada pista se lee de su
  archivo, desde su `INDEX 01`. También pistas en `.wav` (`FILE … WAVE`, si
  son de CD: PCM, 2 canales de 16 bits a 44.100 Hz) y la de datos en una
  `.iso` (`MODE1/2048`).
- `.iso` sola: solo la pista de datos. El juego va entero, sin la música
  del CD (el chip FM sí suena); el launcher lo avisa.

Comprobado con las cuatro formas hechas de la imagen del usuario: el
sonido de los dos primeros minutos, igual byte a byte que con el `.ccd`
(salvo la `.iso` sola, sin música); el launcher las reconoce.

## PRI1.DAT: el «GAME DISK»

Es la imagen de un disquete japonés de 1,2 MB (77 cilindros × 2 caras × 8
sectores de 1024 bytes = 1232 sectores) con un sistema de archivos propio:

- **Sector 0**: código de arranque, empieza `EB 0A "GAME DISK"`.
- **Sectores 1-3**: la tabla de cadenas, una palabra de 16 bits por sector:
  el siguiente sector del mismo archivo. `0xFC00 + n` termina el archivo, con
  `n` bytes usados en ese último sector (detrás, ceros). Los sectores 0-7 son
  `0xFFFF` (reservados).
- **Sectores 4-5**: la lista de archivos, 16 bytes cada uno: nombre (8),
  extensión (3), 3 bytes que crecen poco a poco (fecha u hora), primer
  sector (2). `0xFF`: libre.

108 archivos (`tools/fmtownsDisk.py` los lista):

- Programa: `MAIN.PRG` (50.768 bytes, la versión del disquete del juego;
  casi del tamaño de `MAIN.COM`), `SUBPROG.PRG`, `BJLOGO.PRG`, `MUSIC.SYS`.
- Niveles: `LEV00.MAP` a `LEV15.MAP` (unos 2,4-4 KB cada uno; los de DOS son
  de 2.304 bytes en `LEVELS.DAT`), y los gráficos de los decorados
  `LEV01/04/07/10/12/14/15.CHR` (uno por cada grupo de niveles, como en DOS
  calabozo y palacio).
- Personajes: `CHTAB1-3`, `CHTAB4F/G/K/S/V/X` (los guardias de cada nivel),
  `CHTAB5-7.DAT`: los mismos nombres que en el código de Apple II y DOS.
- Escenas: `OPEN*.DAT`, `JAFFER*.DAT`, `JAF_S*`, `JAF_E*`, `PROOM.DAT`
  (el cuarto de la princesa), `ENDING1-6.DAT`, `TITLE*.DAT`.
- Decorado y objetos: `TRAP.DAT`, `PLATE*.DAT`, `MOYOU.DAT`, `VCLIP.DAT`,
  `FIRE.DAT`.
- Letras: `FONT.DAT`, `EFONT.DAT`. Paleta: `PALET.DAT` (14 bytes: 7
  colores de 12 bits, 4 por componente).
- Sonido: unas 30 músicas `*.MUS` (`MUSIC1-4`, `FIGHT*`, `DEAD*`, `END1-3`,
  `MENU`, `TIMEOUT`...) y los efectos `SOUND.EFC`, `BEEP.EFC`.
- La demostración: `DEMOPLAY.KEY` (208 bytes: las teclas).

`TITLE.DAT` empieza con 80 y 400: **imágenes de 640 × 400** (80 bytes por
fila de un plano), la resolución de la PC-98. Todo apunta a que esta versión
es la de PC-98 de Riverhill llevada a FM Towns. Por confirmar en el código.

## MAIN.COM (el del CD)

En Ghidra como `FMT_MAIN.COM` (y el del disquete como `FMT_MAIN.PRG`):
importados en bruto como x86 de 16 bits en `1000:0100` (como un `.COM`),
`tools/ghidra/DosCom.java` y `FixNearCalls.java`. Unas 450 funciones cada uno.

- `1000:0100` (entrada): escribe en los puertos de FM Towns `0x448`/`0x44A`
  (salida de vídeo), `0x480`, `0x404` (memoria); borra `CC00` (variables),
  prepara y entra en el bucle del juego (`1000:053e` y `1000:0608` hasta que
  `[CD1E]` cambia).
- Los nombres de archivo están dentro del programa: `rhlogo.dat` (`0x22C`),
  `tplay_r.com`, `pri.ton`, `tmd.dat`, `ipl98.com`, `subprog.com`, y los del
  disquete (`BJLOGO.PRG` `0x533`, `DEMOPLAY.KEY` `0x5EE`, `PALET.DAT`
  `0x8CC7`, `SOUND.EFC` `0x8E0B`, `EFONT.DAT`, `ENDING1.DAT`...).
- `1000:01ef`: el logo (usa `rhlogo.dat`). `1000:8c7e`: carga la paleta
  (`PALET.DAT`) llamando a `1000:0247`.
- **Cargar archivos**: `1000:0423` abre con DOS (`INT 21h` 3Dh, el nombre en
  `SI` con una unidad delante, en `CS:0486`) y lee el archivo entero en
  `ES:BP`. `1000:0247`: los del disquete; si `CS:[027E]` es 0 salta al
  módulo de `2000:0000`, si no a `1000:03d2` (lo mismo que `0423`, en
  trozos de 1 KB). `1000:9076`: carga en el siguiente hueco de una lista de
  archivos cargados (`[CC9C]` el número, sus direcciones en `CC1A+`).
- **Los módulos** que carga al arrancar (segmentos guardados en `CS:01B0`,
  `CC04`, `CC06`, `CC16`): `IPL98.COM` en `2000:0000` (lee el disquete),
  **`SUBPROG.COM` en `2810:0000` (los dibujos)**, y el sonido (`tplay_r.com`,
  `pri.ton` en `+2200h`, `tmd.dat` en `+4200h`, `1000:027f`). `MAIN.COM`
  llama a una función de un módulo con su número en `AX` saltando a
  `segmento:AX` (`PUSH seg; PUSH AX; RETF`, p. ej. `1000:9b38`).
- **El vídeo**: el modo de la FMR (640 × 400) con **3 planos, 8 colores**:
  el puerto `0xFF81` elige el plano en que se escribe (`0x01`, `0x42`,
  `0x84`; `1000:04de`-`0506`), la memoria de vídeo en `C000:0000`, 80 bytes
  por fila.
- `1000:9c34`: el título: carga `TITLE.DAT` y lo dibuja (`1000:a0d8` →
  `SUBPROG` función `0xC`), y después la lista de `1000:9c94`.

## El arranque (logo y presentación)

- **Dos páginas**: el juego dibuja en la que no se ve y la pasa a la vista
  con un fundido. `1000:03ad` elige la página que se ve (puerto `0xFF82`) y
  `1000:03c2` aquella en la que se escribe (`0xFF83`, bit 4).
- **Paleta**: `1000:8685` pone 8 colores (puerto `0xFD90` el número,
  `0xFD92/94/96` azul, rojo y verde) de una tabla de palabras `0GRB`, con
  un brillo en `BP` (`0x100`, el color entero).
- **El logo** (`1000:01ef`, llamado desde `1000:0516`): pone los colores de
  la tabla `1000:0237` (negro, blanco, rojo, rojo oscuro y tres grises), lee
  `rhlogo.dat` del CD, lo dibuja en la página escondida y llama a
  `1000:097b`: espera 80 cuadros (`0x50`), lo funde a la vista y sigue.
- **El fundido por tramas** (`1000:ad8a`, hacia la imagen; `1000:aca9`,
  hacia negro): 16 pasos de 3 cuadros. Cada paso toca una de cada 8 filas
  (en el orden 0, 4, 2, 6, 1, 5, 3, 7: tabla `1000:afd5`) con una máscara
  de 4 de sus 8 píxeles (tabla `1000:afe5`; el segundo paso de cada fila,
  la máscara contraria).
- **Esperas**: `1000:a0f8` espera hasta que el contador de cuadros
  `[CDAA]` llega a `AX`; una tecla la corta (y salta la presentación).
- **La presentación** (`1000:053e`): `1000:9c34` dibuja `TITLE.DAT` (la
  ciudad) en la página escondida y carga una lista de imágenes (`1000:9c94`:
  `JAFFER1-3`, `OPEN1-3`, `OPEN11/12/32/33`, `JAF_S1-2`, `JAF_E1-4`,
  `TITLE2`, `TITLE3` del CD, `TITLE4`, numeradas desde 0 a partir de
  `[CD06]`); funde el logo a negro y pone los colores de `PALET.DAT`.
  Después: `1000:9d97` (la música), `1000:9d9d` (Jaffar: `JAFFER2` arriba y
  `JAFFER3` abajo), `1000:9de5` (la historia en la bola, `OPEN1-3` en
  `DI = 0x0C94` con los textos de `SUBPROG` función `0xE`), `1000:9e8c`
  (`JAFFER1` que baja 2 filas a cada paso), `1000:9f8f` (los ojos de Jaffar,
  `JAF_E1-4`, y su cara, `JAF_S1-2`) y `1000:a0c1` (el menú). Dónde salen las
  letras del título (`TITLE2-4`), por estudiar.
- Lo hecho por ahora en `core/pop1towns/game.cpp`: el logo con sus esperas
  y fundidos, la ciudad fundida a la vista, y ahí se queda.
- Los cuadros se cuentan a 60 por segundo; falta comprobar con Tsugaru la
  frecuencia real de este modo de vídeo.

## La música

- **Las pistas del CD** las toca la `INT 51h` propia del juego (instalada en
  `1000:10e0`, en el vector `0:0144`; sus funciones en `1000:114e`, tabla
  `1000:115c`), sobre la BIOS de CD de la FM Towns (`INT 93h`, `AL=C0h`):
  - `BL=0`: toca la pista `AL` desde su principio hasta el de la siguiente
    (`AH=50h`, con la tabla de tiempos de `1000:1267` leída del CD con
    `AH=54h`); si `AH` no es 0, sin parar (`CH=FFh`).
  - `BL=1` parar (`52h`), `BL=2` pausa (`55h`), `BL=3` seguir (`56h`),
    `BL=4` si suena (`53h`).
- **Las canciones** (`1000:8722` en `MAIN.COM`, y su copia `2810:591d` en
  `SUBPROG.COM`): `AL` es el número (0 a 33) en una tabla de un byte cada
  una (`1000:87f0`; la de `SUBPROG.COM`, `2810:59eb`, cambia la última): con
  `0x80`, una pista del CD (los 6 bits bajos; `0x40`, sin parar); si no, una
  canción del chip FM con el controlador de sonido (`INT 50h`, `AL=2`).
- El título toca la canción 18 (`2810:49c9`): la **pista 5** (65 s, una
  vez). La historia, la **pista 6** (`1000:9e05`, directamente con la
  `INT 51h`). Las pistas: 2 (5:36), 3 (2:09), 4 (5:58), 5 (1:05), 6 (2:49),
  7 a 15 (de 0:15 a 2:50), 16 (6:34), 17 (3:48).
- Hecho en `core/pop1towns/cdMusic` (las pistas leídas de la imagen) y
  `game.cpp` (la canción del título); las del chip FM, en `fmMusic` (ver «El
  sonido del chip FM»).
- Antes de cada canción (del CD o del chip) `1000:8722` para la del chip
  (`1000:87b1`: `INT 50h` `AL=4`, y si suena, `AL=3`, `AH=0`); una del chip
  para además el CD (`INT 51h` `BL=2`). `1000:87c9` para las dos a la vez;
  `1000:8706` dice si suena alguna (la del chip o el CD).

## El sonido del chip FM

La versión de CD **no** usa `MUSIC.SYS` ni los `.MUS`/`.EFC` del disquete:
lo toca todo **`TPLAY_R.COM`** (8384 bytes, del CD), con sus voces
**`PRI.TON`** (14336 bytes: 32 por voz) y sus canciones **`TMD.DAT`**
(13573 bytes). `MAIN.COM` lo carga en un segmento propio (en Tsugaru,
`4318`) con `PRI.TON` en `+2200` y `TMD.DAT` en `+4200`, y lo llama por la
**`INT 50h`** (`AL` la función):

- `0`: dónde están las voces y canciones; `1` (`AH≠0`) arranca: engancha la
  `INT 4Dh` (la del chip), el LFO y el DAC apagados, los temporizadores A
  (`12cb` = `0x322`) y B (`12cd` = `0xd5`) en marcha; `AH=0` lo apaga.
- `2`, `AH` = canción: su cabecera (tabla `209a`, + `4200`) da 6 pistas.
- `3`: `AH≠0` la apaga poco a poco (4 pasos de volumen cada `AH` toques del
  temporizador B); `AH=0` la para en el acto.
- `4`: `0xffff` si ninguna pista de la canción suena.
- `5`, `AH` = efecto (tabla `1978`): sus 2 pistas van a las pistas 10 y 11,
  que tapan a la 4 y la 5 de la canción en sus canales (`12f1`) hasta que
  acaban (`0c57`: la de la canción vuelve con su voz).
- `6`: una nota suelta (no la usa el juego).

**12 pistas**, una por palabra (`di` 0-22) en tablas de 12 palabras
(`12d9` dónde lee, `1309` acabada, `1321` voz, `1339` nota, `1351`
desafinado, `1369` deslizamiento, `1381` frecuencia, `13b1-1519` vibrato,
`1579` algoritmo, `15f1` niveles de los 4 operadores, `1669` volumen, `1681`
lo apagado, `1699` duración, `16b1` parte tocada, `16c9` espera, `16e1`
nota sostenida, `16f9` ligada, `1711-18a9` bucles); 6 canales del chip
(`bp` 0-2 y `0x100-0x102`, la segunda parte por los puertos `4dc`/`4de`).
La interrupción (`04ac`): temporizador B → apagado (`05c7`) y un paso de
cada pista (`0622`); temporizador A → deslizamientos (`08a3`) y vibratos
(`08c5`). Un paso: baja la espera; al llegar a 0 lee órdenes hasta una nota:
byte `≥ 0x18` nota (tabla `1119`; con `0x80`, su duración detrás), menores
órdenes (tabla `1069`): 0 fin, 1 tempo, 2 voz, 3/4 silencio, 5 ligar, 6
volumen, 7 duración, 8 parte tocada, `a`/`b` bucle, `c` solo en esa vuelta,
`d` desafinar, `f` deslizar (`10-17` son del chip SSG, que la FM Towns no
tiene). Los ritmos medidos en Tsugaru: B cada 12,39 ms y A cada 4,00 ms,
los de un chip a 8 MHz (una muestra cada 144 ciclos).

En `MAIN.COM`: los efectos (`1000:8a42`, número < `0x1b`, si `cce4` es 0)
se piden en la lista de `f180` (`1000:8866`) y se tocan al final de cada
paso (`1000:88a9`); las canciones del chip, por `1000:8722`.

**Hecho** en `core/pop1towns/fmMusic` (el controlador traducido, sobre su
misma memoria) con el chip emulado por Nuked OPN2 (YM3438), mezclado sobre
el CD. **Comprobado**: grabando en Tsugaru la memoria del controlador en
cada llamada y cada toque de temporizador durante la demo (400 paradas, 38
efectos), nuestro controlador da la misma memoria byte a byte.

## Ver el original con capturas, sin molestar

Tsugaru se arranca minimizado y sin activar (`STARTUPINFO` con
`SW_SHOWMINNOACTIVE`), con `-FMVOL 0 -PCMVOL 0` y la orden `CDDAMUTE` por su
consola; la orden `SS <archivo>.png` guarda la imagen de la máquina (sin
mirar la pantalla). Así salió la presentación entera, cada medio segundo:
logo; ciudad; «a game by Jordan Mechner» (`TITLE4`) sobre la ciudad; el
título «PRINCE of PERSIA» (`TITLE2`) con los créditos (`TITLE3`); fundido
a negro; la bola de cristal con el texto japonés que sube; las escenas
(`OPEN1`...) dentro de la bola. El título lo hace `SUBPROG` función `0xE`
con `DX=2` (`2810:49bb`; la función reparte 6 escenas con la tabla
`2810:379f`: `DX=0` el texto de la historia, `2810:37ab`).

## La escena del título

`SUBPROG` función `0xE` con `DX=2` (`2810:49bb`), sobre la ciudad que
`MAIN.COM` dejó en la página 1 (`TITLE.DAT`) y el logo ya fundido a negro:

1. Guarda el agua del lago de la página 1 (`2810:4c5e`: tres trozos, filas
   de 45, 23 y 11 bytes desde `0x5832`, `0x646c` y `0x6dd1`, 79 filas) y la
   mueve una vez; toca la canción 18 (la pista 5).
2. Funde la ciudad: 64 pasos de 3 cuadros (`2810:4e68`). Cada paso copia de
   la página 1 a la 0 un bit de una de cada 8 filas (filas en `2810:6144`:
   0 4 2 6 1 5 3 7; bits en `2810:616c`, 64 bytes).
3. Guarda la ciudad detrás de `TITLE4` (54 filas de 22 bytes en `0x321d`) y
   dibuja en la página 1 `TITLE2` (el nombre, en `0x966`), `TITLE3` (los
   créditos, el del CD, en `0x6425`) y `TITLE4` («a game by Jordan
   Mechner», en `0x321d`). Espera 80 cuadros.
4. Funde `TITLE4` (solo su trozo, filas antes de `0x4290`): 64 pasos de 5
   cuadros, moviendo el agua en cada uno; 22 pasos más con el agua; vuelve a
   poner la ciudad en la página 1 y lo funde de vuelta (64 pasos).
5. Funde la pantalla entera con el nombre y los créditos (64 pasos de 5) y
   la deja 70 pasos de 5 con el agua.

**El agua** (`2810:4cdf`, `2810:4d1d`): cada fila del agua guardada se pone
con un `AND` por una máscara de 16 bits (el byte bajo para los bytes
pares): las 79 filas toman, por turno, 8 palabras de `2810:61cc`, que cada
dos veces giran un bit (las pares a la izquierda, las impares a la derecha;
el contador en `[f279]`). Las palabras se quedan giradas en el código.

Después (`1000:9d9d`) se dibuja la bola de cristal (`JAFFER2` en la fila 0,
`JAFFER3` en la 200) en la página 1, espera hasta 0x78 cuadros desde el
último paso, funde a negro y la funde (16 pasos de 3). El vector de cuadros
(`[cdaa]`) lo sube la interrupción del retrazado vertical (IRQ 11,
`1000:8d64`, instalada con `INT AEh`); lo hacemos a 60 por segundo (la
velocidad exacta de la FM Towns en este modo está por comprobar).

Comprobado: el título entero es igual, píxel a píxel, a la captura de
Tsugaru (salvo el agua, que depende del momento), y la bola de cristal
también, salvo la línea del texto japonés de la historia.

## La historia en la bola de cristal

`MAIN.COM` `1000:9de5`: cuatro páginas de texto (`SUBPROG` función `0xE`,
`DX=0`, `BX` la página, `2810:37ab`); tras la primera, la segunda y la
tercera, una imagen en la bola (`OPEN1-3` en `0x0C94`, espera `0x3C`,
fundido); tras la primera imagen para la pista 5 y toca la **pista 6**.
Al final, la bola vacía otra vez (espera `0x78`, fundido).

Cada página (`2810:37ab`):
- Guarda lo que hay bajo el texto en la página 0 (128 filas de 64 bytes
  desde `0x5008`, fila 256, columna 64) en su memoria de trabajo (segmento
  `[f2cd]`: un plano cada `0x2000`), y la borra hasta `0xB200`.
- Página 2 (`BX=1`): guarda en la pila 3 cuadros del estanque (85 filas de
  25 bytes en `0x4DA0`: el de `OPEN1`, `OPEN11` y `OPEN12`); los pone cada
  5 pasos, 2 pasos seguidos, en orden 0 1 2. Sus 77 filas de abajo van a lo
  guardado bajo el texto (las filas vacías del texto se marcan `0xFFFE` para
  que se repongan solo esas columnas). Página 4 (`BX=3`): la torre (108 filas
  de 14 bytes en `0x16A9`: `OPEN3`, `OPEN32`, `OPEN33`), en cada paso, en
  orden 0 1 2 1.
- Espera 15 cuadros; luego, cada 4 cuadros: muestra la página dibujada y
  dibuja la otra (dos páginas por turnos, `2810:3812`), mueve la imagen,
  dibuja las 128 filas del texto (`2810:3ae4`) y lo sube una fila
  (`2810:3f32`). Termina cuando la fila de la línea llega a `0x94` (el texto
  ha salido entero).
- **Las filas** (`[f2cd]:B000`, 4 bytes cada una: dirección de la fila de la
  línea y de su color en `SUBPROG.COM`): cada línea son 24 filas: 18 de
  texto (el color avanza un byte por fila desde `2810:6118`), 2 que reponen
  el fondo (`0xFFFF`) y 4 que no se tocan (`0`; en la otra página ya están
  limpias).
- **Una línea** (`2810:4326`): hasta 32 caracteres Shift-JIS, o hasta un
  `CR LF`, en uno de 8 huecos de 20 filas (`[f2cd]:6000`); las letras son las
  de la **ROM de la FM Towns** (puertos `0xFF94-0xFF97`, `2810:48e3`), en
  negrita (cada fila `OR` ella misma un píxel a la derecha); la A-Z de ancho
  doble (`0x8260-0x8279`) sale de una fuente del juego en `[65ae]:F800`
  (no se usa en la historia). **El borde** (`2810:435a`, `0x2800` más allá):
  las letras una fila arriba, una abajo, un píxel a izquierda y derecha (lo
  que se sale por la izquierda de la primera palabra de cada fila se pierde).
- **El dibujo de una fila**: repone el fondo; el borde en negro (`AND NOT`
  en los 3 planos); las letras en rojo y verde y, en azul, solo los bits del
  byte de color (de amarillo a blanco con tramas). Las 8 filas de arriba y
  de abajo pasan por una máscara (`2810:6110`) que las va borrando.

**Nuestras letras**: la ROM es de la máquina, no del juego, y no puede ir
en el proyecto; usamos la fuente libre **Shinonome** de 16 × 16 (dominio
público, `assets/fonts`), solo los caracteres de los textos del juego
(`tools/fmtownsFont.py` → `townsFont.inc`, unos 500). Su dibujo es muy
parecido (misma altura; unos 70 píxeles distintos por carácter). La ROM se
puede usar en las pruebas (`--font-rom`) para comparar.

**La ROM de letras** (`FMT_FNT.ROM`, 256 KB, de la máquina, no del CD):
16 × 16, 16 palabras por carácter (el píxel de la izquierda en el bit
alto). Filas JIS `0x21-0x2F` al principio (como MAME); los kanji (filas
`0x30-0x6F`) desde la palabra `0x4000`, en grupos de 16 filas JIS, cada
grupo `0x6000` palabras: un tercio de las celdas (`0x20-0x3F`, `0x40-0x5F`,
`0x60-0x7F`) por bloque de `0x2000`, 32 caracteres por fila JIS.

Comprobado: siete capturas de Tsugaru de las páginas 1 y 2 son iguales,
píxel a píxel, a cuadros nuestros (con la ROM del usuario).

## Jaffar

- `1000:9e8c`: muestra la página 0, dibuja `JAFFER1` en la página 1, espera
  `0x50`; 99 pasos de un cuadro (`1000:9f0a`): las filas 1-397 de la página
  0 bajan dos filas y las filas 0-3 se copian de la página 1 desde la fila
  196, dos filas más arriba en cada paso (`cs:[9f08]`). Así Jaffar baja
  empujando la bola. Espera `0x14`.
- `1000:9f8f`: sus ojos (`JAF_E4, E1, E2, E3, E2, E1, E4` en `0x25A3`, 16
  filas de 12 bytes) y su cara (`JAF_S1`, `JAF_S2` en `0x1F66`, 100 filas),
  6 cuadros cada uno: dibujados en la página 1 y copiados a la 0.
- Después (`1000:a0c1`) la escena de la princesa.

## La escena de la princesa

`1000:a0c1` borra el estado del juego (`1000:9671`: `cd90-f2e8` a 0, las
semillas al azar `[f277]` y `[f279]` a `0x65`) y cambia de página
(`1000:6ebf`: como `[cda2]` quedó a 0, se escribe en la 0 y **se enseña la
1**, la de Jaffar con su cara). Luego `1000:a21c` salta por la tabla
`1000:a245` según `[cd90]` (0: `1000:a860`, el guion de esta escena; los
demás números, las escenas entre niveles).

**Preparación** (`1000:a860` → `1000:a408`, `1000:ab80`, `1000:aafa`,
`1000:a268`):

- Jaffar (`1000:e6c6`, personaje 6) en x `0x95`, y `0x97`, secuencia
  `0x5f`; la princesa (`1000:e706`, personaje 5) en x `0x3e`, y `0x97`,
  secuencia `0x5e`; cada uno avanza ya a su primer cuadro.
- Carga `CHTAB6.DAT` y `CHTAB7.DAT` (desempaquetados, `1000:8ff1`) y
  `PROOM.DAT` y `VCLIP.DAT` tal cual (`1000:9076`).
- Borra la página 0 (`1000:6f08`) y pone la **máscara de delante** (el
  segmento de pila `[cc02]` = `f000`, `1000:8e1e`) toda a `ff`.
- Dibuja `PROOM` en la página 1 en `0x280` (fila 8), **a la vista** (es la
  que se enseña). Así la sala aparece de golpe sobre Jaffar.
- `VCLIP.DAT` → la máscara (`1000:a3ac`/`a3c8`): 70 columnas de bytes de
  384 filas desde `0x285`, guardadas al revés (`not`). Cada columna: un
  byte; luego bytes mientras cambian; dos iguales seguidos van con un byte
  de cuántos son en total (con 2 no se repite nada y la columna pierde una
  fila: así lo hace el juego). Un 1 en la máscara: el muñeco se ve; un 0:
  hay algo delante (las columnas, la cama).
- Arma la lista de dibujos, guarda el fondo de cada uno para las dos
  páginas (ambos desde la página 1) y los dibuja en la 1. Pone la canción
  `0x13` (pista 7 del CD) y funde la 1 sobre la 0 (`1000:ad8a`, sin verse:
  se enseña la 1). Después enseña la 0 y escribe en la 1.

**Cada paso** (`1000:a431`, tantos como diga el guion):

1. La secuencia de Jaffar y luego la de la princesa avanzan hasta su
   siguiente cuadro (`1000:4f58`).
2. Si hay destello (`[f21e]`), los 8 colores pasan a `1000:b6a6[f21d]`
   (blanco) (`1000:1025`). En la máquina el color 0 sigue negro (es el
   transparente): en Tsugaru se ven los contornos negros sobre blanco.
3. En la página escrita (`[cda3]`): se repone el fondo guardado hace dos
   pasos en esa página (`1000:a4ab`), se arma la lista nueva (`1000:a496`),
   se guarda el fondo de cada dibujo (`1000:a512`/`a55e`: palabras enteras
   de 16 píxeles, recortadas a la sala) y se dibujan (`1000:a548`).
4. Espera hasta `[f1a0] / 4 + 4` cuadros desde el principio del paso
   (`1000:a7ff`; `[f1a0]` empieza en `0xc` → 7 cuadros; el guion lo pone a
   `0xa` → 6) y cambia de página: se enseña la dibujada.
5. Si había destello, `[f21e]` baja uno, vuelven los colores
   (`1000:1074`) y se espera un cuadro más.

La lista (`1000:cdb8`, 12 bytes: tipo, x, y, ancho y alto, dibujo, tabla),
en este orden: las dos **llamas** (`1000:a69e`: x de `1000:b056`
terminada en negativo, y de `b059`, su cuadro en `b05b` cambiado al azar
por `1000:5250` con `1000:4e28`, dibujo de `1000:b660`), la **arena**
(`1000:a6eb`: si `[f1a2]` ≥ 0, cuadros `0x16-0x18` en x `0x46`, y
`0x95 - [f1a4]`), el **reloj de arena** (`1000:a721`: si `[f1a3]`, dibujo
`1000:b04d[f1a4]` en x `0x42`, y `0x97`), la princesa y Jaffar
(`1000:a78c`, `1000:a794`). Para los dibujos sueltos, y es el pie: la fila
de arriba es `2y - alto` (más 1 en las llamas).

**El guion** (`1000:a860`): 0x17 pasos; princesa `0x62`; 0x19 pasos;
velocidad `0xa`; 5; Jaffar `0x60`; 6; Jaffar `0x61`; 0xa; Jaffar `0x60`;
0x24; Jaffar `0x61`; 0x12; Jaffar `0x66`; 1; princesa `0x63`; 0xd; el reloj
con el dibujo 0 (`1000:a857`); destello de 5 pasos en blanco; 5; la arena;
8; Jaffar `0x64`; 0x19; el reloj con el dibujo 1; 0x11; princesa `0x71`;
0x24; un paso más si se enseña la página 1; 0x24. Al final enseña y
escribe la página 0 y llama a `SUBPROG` función `0xE` con `BX=0`, `DX=1`
(las palabras sobre la sala), y vuelve a escribir en la 1.

Después (`1000:058d`): la canción 4 (del chip FM), `1000:ac73` (borra la
página 1 y funde la 0 a negro) y la demostración (`1000:0608`).

**Comprobado** con Tsugaru (capturas de cada segundo): los 28 segundos de
la escena, iguales píxel a píxel (también el destello).

## Los muñecos

**Compresión** (`SUBPROG` función 8, `2810:2d10`; la usan `CHTAB*`,
`TRAP`, `PLATE*`, `FIRE`, `LEV*.MAP`, `LEV*.CHR`; los archivos empiezan
casi siempre con `87`): la salida va en grupos de 4 bytes. Se guardan el
grupo hecho y los dos anteriores (`2810:36f7`); antes de cada orden pasan
un puesto atrás. Una orden: los 4 bits bajos el tipo, los altos un número
`n` (tipo 11 o más, o fin del archivo: se acaba).

- **0**: 4 bytes leídos.
- **1**: otra vez el grupo anterior (con `0x80`, el de antes); con `0x10`
  un byte más dice cuántas veces más, con `0x20` una palabra. Entre
  repeticiones los grupos pasan atrás (con el de antes salen dos grupos
  alternos).
- **2**: un byte, 4 veces.
- **3**, **4**: 2 o 3 bytes leídos repartidos según `n` (tablas
  `2810:2e81`, `2810:2f59`).
- **5**, **6**: 2 bytes; cada medio byte da un byte con `n` en la otra
  mitad (arriba en el 5, abajo en el 6).
- **7**, **8**, **9**, **10**: 1 a 3 bytes leídos y en los demás sitios
  0 (7), 255 (8), el del grupo anterior (9) o el de antes (10), según `n`
  (tablas `2810:31a3`, `2810:3412`); `n` 15 en el 7 y el 8: los 4 fijos.

Las formas de cada `n` se sacaron ejecutando cada orden del propio
`SUBPROG.COM` en un emulador de CPU (Unicorn, desde Python) y mirando de
dónde salía cada byte; después, el desempaquetado de los 43 archivos sale
idéntico al del programa (`core/pop1towns/unpack`).

**Tabla de dibujos** (un `CHTAB` desempaquetado): una palabra con cuántos;
para cada uno, desplazamiento y segmento (de 16 bytes) de sus datos
(`1000:782c`). Cada dibujo: ancho en bytes y alto en filas (un byte cada
uno), luego **columna a columna** desde arriba: un byte `n`; con `0x80`,
`(n & 0x7f) + 1` filas que no se tocan; si no, `n + 1` filas de 4 bytes
(azul, rojo, verde, máscara). `CHTAB6`: las llamas (1-9), la princesa, el
reloj de arena (13-21) y su arena (22-24); `CHTAB7`: Jaffar.

**Dibujarlos** (`1000:a5f0` → `1000:7151` y parientes): x en pasos de 4
píxeles desde el 40, y la fila desde la 8 (`0x285`). Si x es impar, medio
byte a la derecha (`1000:7ab1`, con palabras); vueltos (`dir & 0x80`), las
columnas al revés y los bits con `1000:b06a` (o `1000:b16a`, ya con las
mitades cambiadas, si x es impar). Cada byte: los planos se cambian donde
la máscara del dibujo **y** la máscara de delante (`ss:[di]`) tienen 1.
Solo se dibujan los que caben enteros en la sala (`0x96` × `0x188`) o se
salen solo por la derecha (se cortan en el borde de la pantalla, el byte
80).

**Cuadros y secuencias**: la secuencia `n` empieza en `1000:b6c6[n - 1]`
(`0x75`). Sus bytes: un cuadro (menos de `0xf1`) o una orden (`1000:4f58`,
tabla `1000:4f77`): `ff` ir a, `fe` darse la vuelta, `fb` avanzar `n`
(hacia donde mira), `fa` bajar `n`, y las del juego (`fd`/`fc` subir o
bajar de piso, `f9` acción, `f8` sitio de vuelta, `f7` saltar si hay hueco,
`f6` caer, `f5`/`f4` temblor, `f3` sonido, `f2`/`f1` fin de nivel). Los
cuadros de la princesa y Jaffar (personajes 5 y más, `1000:490e`), 6 bytes
en `1000:c7a4[cuadro - 1]`: el byte 1 es el dibujo (7 bits) y su bit alto
con los 2 altos del byte 2 eligen la tabla (`1000:5bd2`: 5 = la primera
cargada, `CHTAB6`; 6 = la siguiente); los bytes 3 y 4, cuánto se mueve el
dibujo en x y en y. Dónde va (`1000:5c13`): mirando a la izquierda,
`x - dx`; vuelto, `x - (2 × ancho - 1) + dx`; la fila, `2y - alto + 2dy`.

## Las palabras sobre la sala

`SUBPROG` función `0xE` con `DX=1` (`2810:3fd0`), texto `BX`: escribe en
la página 0 (la que se ve).

1. Oscurece la pantalla en 16 pasos de 3 cuadros (`2810:4051`): una de
   cada 8 filas (`2810:6144`), sus píxeles de `2810:615c` a 0 en los 3
   planos (al final, uno de cada dos píxeles, en columnas).
2. Cada línea (`2810:40a4`): 32 caracteres hechos en la memoria de trabajo
   como en la historia (letras desde la segunda fila y contorno aparte, en
   `+0x500`); luego 16 pasos de un cuadro (`2810:40ea`): una de cada 8
   filas con la máscara `2810:614c`: primero el contorno a 0, después las
   letras en rojo y verde y en azul según `2810:6118` (de amarillo a
   blanco). La siguiente línea va `[5a0e]` bytes más abajo (24 filas);
   espera `0x1e` cuadros entre líneas.
3. Al acabar el texto, espera `0x188` cuadros.

El texto 0 empieza en `2810:5fd6` y va en la fila 128, byte 8
(`2810:5a0c`). **Comprobado** con Tsugaru: igual píxel a píxel con la ROM
de letras de la máquina; con las nuestras, solo cambia la forma de las
letras.

## Los textos (para traducir)

Todo el texto japonés está en Shift-JIS dentro de los programas del CD
(sin comprimir) o dibujado en las imágenes. Se escribe con la ROM de letras
de la máquina (16 × 16): las traducciones usan letras nuestras («Los
textos traducidos»).

- **La historia** (`SUBPROG.COM`, tabla de 4 páginas en `2810:5A10`):
  `5A1A` (la guerra, el sultán lejos, Jaffar se rebela y quiere casarse con
  la princesa; 269 caracteres), `5C34` (llega un joven viajero y se enamora
  de la princesa; 148), `5D5C` (Jaffar los descubre en el jardín, encierra
  a la princesa en lo alto del palacio; 153), `5E8E` (al joven lo encierran
  en la mazmorra, escapa; con un `CR LF`, 164). 32 caracteres por línea.
- **Las palabras sobre la sala de la princesa** (`SUBPROG.COM` `5FD6`,
  texto 0 de la función `0xE` con `DX=1`): tres frases separadas por
  `CR LF` (Jaffar le da a elegir: boda o muerte; cuando caiga el último
  grano del reloj, dentro de una hora; la princesa confía en el joven),
  154 caracteres en 6 líneas.
- **El menú del título** (`SUBPROG.COM` `1711-1764`): empezar, cargar,
  crear disco de usuario, registrar nombre, modo de repetición, volver a la
  demostración; y sus mensajes de disco (`1773-1E1B`).
- **El menú del juego** (`SUBPROG.COM` `0496-04E4`): vista más rápida,
  registrar nombre, velocidad al moverse, velocidad en la lucha, cambiar de
  pantalla, terminar, seguir; velocidades `055D`, `05DF` (1 a 9); guardar y
  cargar (`0A76-0BF9`, `0E37-1052`: nombre del jugador de 8 letras,
  ¿seguro?, sí/no); pantalla (`0C7F`, `11B1-1254`: color, LCD de grises,
  LCD de un color, invertir colores); efectos de sonido (`10D5-1113`);
  música (`13C3-1438`: no tocar, modos 1 a 3).
- **Errores de disco** (`MAIN.COM` `9961-9AAD`): archivo no encontrado,
  inserte el disco del juego, protegido contra escritura...
- **En las imágenes**: `TITLE2.DAT` (el nombre, en letras latinas),
  `TITLE3.DAT` (los créditos en inglés; la del CD, distinta de la del
  disquete), `TITLE4.DAT` («a game by Jordan Mechner»), `RHLOGO.DAT`
  («Riverhill Soft Inc.»). Las del juego y del final (`ENDING4.DAT`,
  `END.TMD`), los letreros de nivel y de tiempo: por mirar cuando se hagan.

## SUBPROG.COM (los dibujos)

En Ghidra como `FMT_SUBPROG.COM`, en `2810:0000` (`DosCom.java` con sus 8
entradas). Empieza con 8 saltos, uno por función (`0x0` a `0xE`); la `0xC`
(`2810:0055` → `2810:24a9`) dibuja una imagen comprimida.

## Las imágenes (pantallas y escenas)

`tools/fmtownsPicture.py` las saca a PNG. Formato (`2810:24a9`):

- Cabecera: ancho en bytes (`w`, hasta 80 = 640 píxeles) y alto en filas
  (`h`), palabras de 16 bits. Cada fila ocupa 80 bytes en la pantalla
  (las estrechas se dibujan en un trozo).
- Cada fila se arma con órdenes (`2810:24da`, tabla en `2810:24f4`): un
  byte, los 4 bits bajos el **tipo** y los 4 altos un número `n`. Cada orden
  da uno o más bytes de pantalla (8 píxeles en los 3 planos) hasta llenar
  `w`:
  - **0**: repetir la orden siguiente `n + 1` veces (si `n` es 0, el número
    va en el byte siguiente).
  - **1**: un byte, el mismo en los 3 planos.
  - **2**: dos bytes A y B en los planos: `n` 0 = A A B, 1 = A B A, 2 = A B B.
  - **3**: tres bytes, uno por plano.
  - **4** y **5**: uno o dos bytes leídos y el resto 0 (tipo 4) o 255 (tipo
    5), según `n` (tabla `2810:25c2`): 1 = C R C, 2 = R C C, 3 = C R R,
    4 = R C R, 5 = R R C (C fijo, R leído; el 0 no se usa).
  - **6**: color liso: los bits de `n` son los 3 planos.
  - **7**: copiar de `n + 1` filas más arriba tantos bytes como diga el
    byte siguiente.
- El primer plano es el azul, el segundo el rojo y el tercero el verde: el
  color de un píxel (0-7) es azul + 2 × rojo + 4 × verde.
- **La paleta** (`PALET.DAT`): los colores 1 a 7 en palabras `0GRB` de 4
  bits (azul, rojo, magenta, verde, cian, amarillo, blanco); el 0, negro.
- 30 imágenes salen exactas (todos los bytes usados): `TITLE`, `TITLE2-4`
  (letras del título y créditos), `OPEN*` (la historia en la bola de
  cristal), `JAFFER*`, `JAF_S*`/`JAF_E*` (la cara y los ojos de Jaffar),
  `PROOM` (el cuarto de la princesa), `MOYOU` (atardecer), `ENDING1-5`, y
  en el CD `RHLOGO`, `TITLE3` y `ENDING4` (otras que las del disquete: el
  `TITLE3` del CD pone «© 1992 Riverhill Soft», el del disquete
  «Programmed by Arsys Software»).

## El juego

Todo el juego trabaja en el segmento de `MAIN.COM` (`1000:xxxx`), y nuestro
motor lo imita con la misma memoria (`core/pop1towns/playRam`): cada cosa en
la dirección donde la guarda el original, para comparar byte a byte con la
memoria grabada en el emulador. La lógica es la del original de Apple II
(secuencias, objetos), con sus nombres donde la rutina es la misma.

**Memoria** (las principales): `cd90` el nivel (0 el de la demo), `cd91` la
sala, `cd92-cd95` sus vecinas; `cda2`/`cda3` la página que se ve y la que se
dibuja; `e6c6` el príncipe y `e706` el guardia (64 bytes cada uno: `+2`
cuadro, `+3` mira, `+4` x, `+6` y, `+8` secuencia, `+0x1b` fila, `+0x23`
acción, `+0x24`/`+0x25` vidas y vida); `e74a-e7d9` el guardia de cada sala
(casilla, mira, x, secuencia, habilidad); `e7dc` los objetos que se mueven
(14 bytes, cuántos en `e7da`); `efde` las llamas; `f046-f04a` la casilla
mirada; `f279` la semilla del azar (`1000:4e28`); `cdaa` los cuadros (1/60 s)
contados por la interrupción y `cdac`, `cdae`, `cdb0` los relojes que los
suman. El mapa del nivel, en otro segmento (`cc0c`, `1000:9385`):
piezas `000`, tipos `a00`, casillas `b00` (24 salas de 3 × 10), modificadores
`dd0`, vecinas `12a0`, principio del príncipe `1340` (sala, sitio,
dirección) y guardias `1347`.

**Arranque** (`1000:8c7e`): velocidades (`cd08` = 3 cuadros, `cd0a` = 6 en
una pelea), la paleta normal en `cd30` (0 y los colores 1-7 de `PALET.DAT`)
y la de la caída lenta en `cd50` (de `1000:b6b6`); las tablas de dibujos
fijas: `CHTAB1`, 2, 3, 5 y `FIRE.DAT` (la única sin empaquetar) como 0-4.

**La demostración** (`1000:0595`): `cd1c` = 1 y `1000:0608`: las dos
páginas borradas (`1000:6f21`), las variables del juego a 0 (`cd90` a
`f2e7`, `1000:9671`), nivel 0 con 4 vidas y una hora, las teclas grabadas
(`DEMOPLAY.KEY`, `1000:05b7`), los archivos del nivel (`LEV??.CHR`,
`LEV??.MAP`, `TRAP.DAT`, `PLATE?.DAT`, el guardia: `1000:92cf`, `8f05`,
`8f6b`) y `1000:0b2d`: el príncipe donde dice el mapa (`1000:969e`, con su
primera secuencia), la sala, las rejas abiertas o cerradas (`1000:9631`),
el guardia de cada sala (`1000:98c3`), los objetos y llamas de la sala
(`1000:3f38`), la puerta por la que entró cerrada (`1000:47cc`) y la
canción del nivel (`1000:893a`, tabla `1000:895b`). Acaba sola cuando se
acaban las teclas grabadas (vuelve la presentación desde el título,
`1000:053e`) o con cualquier tecla (`1000:a123`: `cd1c` = `ffff`).

**El juego** (`cd1c` = 0): nivel 1 con 3 vidas, `cd24` = 0 (las teclas de
verdad). Al acabar la presentación, `1000:0199` → `0608` → `067e` (`cd26` =
`ffff`), el fondo `MOYOU` (`929e`) y el **menú del título** (`SUBPROG`
función 1, `146a`; ventana `f02a-f030`, texto `1711`): empezar, cargar,
hacer el disco de usuario, nombre, repetición, volver a la demo. Al elegir
«empezar» el original pide **meter el disco de usuario en la unidad 0 y
pulsar Intro** (ahí guarda las partidas). Ver «Los menús y el disco de
usuario».
- Una vida perdida: los mensajes (`1000:0dac`) devuelven acarreo → `0bb9`
  (el nivel otra vez, `0709`). Sin vidas: `07be` → canción 8, fundido y al
  menú. Se acaba el tiempo: igual.
- Fin del nivel (`07fe` → `0c0c`): los mejores tiempos (`SUBPROG` función
  2, `1ac3`), páginas borradas, nivel + 1, la escena entre niveles
  (`1000:a21c`, tabla `a245` por nivel nuevo: 2 `a860`... aún no hechas) y
  el nivel nuevo.
- **Los letreros** (`1000:53c1` los pone, `540d` cuenta, `5491` la caja
  negra con su borde blanco, `5586` las letras): «PUSH SPACE BAR»
  (`0e33`), «LEVEL n» (`0e7e`), «nn MINUTES/SECONDS LEFT» (`0ee9`/`0ef9`);
  las letras de `FONT.DAT` (segmento `f800`, 32 bytes cada una: 0-9, A-Z,
  `.` `,` `/` `#`).
- **Las teclas** (`e6c2`, juntadas por la interrupción de cada cuadro,
  `1000:8a86`): 1 arriba, 2 abajo, 4 izquierda, 8 derecha, `0x10` acción
  (Espacio, o el botón A del mando), `0x20` el botón B, que es arriba
  (saltar) mientras `cd26` es 0.
- **El logo**: entre que acaba de aparecer y empieza a irse pasan 49
  cuadros (lo que tarda el original en cargar; medido en Tsugaru,
  `1000:0985` → `0549`).

**Cada paso** (`1000:074c`): relojes (`0c76`), muerte (`0d2c`), mensajes
(`0dac`), la cuenta atrás (`0fd0`), el turno (`0f8c`: el príncipe, el
guardia, los objetos), el destello de un golpe (`1025`: la paleta de `cd40`
llena del color de `b6a6`), el dibujo con su espera (`5632`), los sonidos y
la música (`88a9`), la paleta de vuelta (`1074`), las teclas de la demo y
el fin del nivel.

**La espera** (`1000:6e2b`): un paso dura 3 cuadros más 1 (6 más 1 en una
pelea; en el juego, las velocidades del jugador), uno más en los cuadros
`0x28` y `0x29` del príncipe y 3 más una vez cuando lo pide `f22f`. La
interrupción de cada cuadro (`1000:6ed3`) cambia de página justo al llegar,
y entonces los cuadros pasan a los relojes (`1000:6eac`). Al entrar en una
sala nueva (`f21c`) la sala se dibuja **dos veces**: con la pantalla
apagada (`1000:5691`), cambio de página en el acto, la paleta de vuelta, y
otra vez con su espera; al acabar se enciende la pantalla (`1000:5681`) y
los relojes vuelven a 0.

**Las paletas** (`1000:8685`): 8 palabras `0GRB` (4 bits cada color), como
las de `PALET.DAT`; con `cce0` negativo, invertidas.

**Comprobado**: grabando la memoria en Tsugaru en cada paso (punto de
parada en `074C`, 1344 pasos: la demo dos veces), nuestro paso desde la
memoria grabada da la del paso siguiente byte a byte (segmento y mapa), y
encadenando nuestros pasos desde nuestro propio arranque también llega igual
hasta el final de la demo. Lo que no se compara: la pila, las listas de
dibujo (se comprueban por la imagen), los contadores de cuadros, la página,
y el búfer de estado del CD (`1000:13f7`, la `INT 93h` de `1000:11d5`, que
nuestro `cdMusic` sustituye). Cuatro pasos salen grabados dos veces (cosa
del emulador) y se saltan.

**Con otras teclas**: la demo se puede jugar en Tsugaru con teclas nuestras
cambiando `AL` en `SUBPROG 1c7c` (donde la demo pone su tecla grabada en
`e6c2`; el segmento de `SUBPROG` está en `1000:cc04`, en Tsugaru `3818`)
con `LET AL n` en cada paso; nuestro motor con las mismas teclas da la
misma memoria (160 pasos comprobados: girar, correr, cambiar de sala).

## El dibujo de cada cuadro

`1000:56a1`: las casillas de la sala que cambiaron (en cada página guarda
cuáles: `d5ce`, aquí se dibuja la sala entera, que da la misma imagen), las
llamas de las antorchas (`50ee`), una lista de lo que se mueve (objetos,
príncipe, guardia, sus espadas: `5cb9`, `5753`, `582c`) ordenada para que
cada cosa quede delante o detrás de las otras (`59d2`, `5a02`, `5ac1`),
cada una dibujada a través de la máscara de lo que tapa (`68af`, `698b`);
después el frente de los pinchos (`6246`) y las vidas (`52c5`). Los datos
de cada entrada se escriben en la memoria donde los escribe el original
(`cdb2-cdb8`, `d5b8-d5cd`, `f122-f12a` la espada). Comprobado píxel a píxel
en los 1343 cuadros de la demo.

## Los menús y el disco de usuario

Todo en `SUBPROG.COM` (función 1 `2810:146a` el menú del título; función 0
`2810:03f5` el del juego; función 2 `2810:1ac3` los mejores tiempos; función
3 `2810:1c2b` grabar o repetir las teclas). Sus variables, en la memoria de
`MAIN.COM`; algunos datos, en la propia de `SUBPROG.COM` (se cambian al
jugar: `65b0`, `65b4`, el número de la unidad del texto).

**Las ventanas** (`2810:0071`): la caja en `f02a` (izquierda, en bytes),
`f02c` (arriba, en filas: el texto empieza 2 filas más abajo, el marco 13
más arriba), `f02e`, `f030`, el texto en `f032`. Primero oscurece la
ventana anterior (`0129`: sus bytes `AND 0xAA` en los 3 planos; `f034-f03c`
la recuerdan), luego la sombra (`01a6` con el patrón `0xAAAA`, 8 filas y un
byte más allá), el marco azul y su línea dorada (piezas de 8 bytes en
`651a`, la línea en `655e`: esquinas, bordes de arriba y abajo, de los
lados cada 10 filas), el fondo (plano 0 `0xAA`, planos 1 y 2 a 0) y el texto
(`0388` de `SUBPROG`, `038c` de la memoria de `MAIN`): `0x0D` otra línea (20
filas), `0x1E`/`0x1F` medio paso, los caracteres Shift-JIS de la fuente (en
negrita, blancos) y los demás de `FONT.DAT` (`22a1`: 0-9, A-Z, `. , / #`;
los que van antes del `0` leen de antes de la fuente). Marca las baldosas
de debajo para que el juego las dibuje otra vez (`d5ce`/`d9ce`). El puerto
`FF81` elige el plano que se escribe (bits 0-3) y el que se lee (bits 6-7).

**Elegir** (`2810:1ecf`): `f198` la opción; cada 2 cuadros (`1f83`, que
lee `e6c2 | e6c4` y guarda en `e6c5`) mira lo pulsado; la opción parpadea
(colores al revés, `211c`) cada 16 vueltas; arriba/abajo dan la vuelta, A
(`0x10`) elige (`2098`: letras rojas), B (`0x20`) la deja (-1). El teclado
(`21df`, `INT 90h`): Esc como B. El nombre (`0cab`) se escribe con el
teclado (`1fbf`: letras, cifras, `- . /`, espacio, borrar, flechas, Intro;
el A del mando es Intro, el B sale).

**El menú del título** (`146a`): canción `0x19`, la ventana
`(0xA,0x2C)-(0x20,0xA4)`, texto `1711`; antes pone nivel 1, 3 vidas, 60
minutos y `cd24 = 0` (grabar las teclas).
- *Empezar* (`1a3f`): el disco de usuario en la unidad 0; si es otro, «haz
  primero el disco de usuario».
- *Cargar* (`05f4` con 1): la lista de las 10 partidas (`08c1`), una con
  datos (la vacía no se puede: `0688`), «¿seguro?» (`0874`) y la partida
  (`06cb`): nivel, vidas, tiempo, velocidades y sus teclas.
- *Hacer el disco* (`18f7`): «¿listo?», formatea 36 pistas (`2999`) y
  escribe el primer sector.
- *Nombre* (`0cab`): hasta 8 letras en `cce8`.
- *Repetición* (`0e9c`, `1563`, `15d3`): la lista de los mejores tiempos;
  el elegido se juega con sus teclas grabadas (`cd24` 1, o 2 y 3 en los
  niveles de dos y tres partes).
- *Volver a la demo*: `f2cb = 0xFF`.
Al empezar: las dos páginas borradas (`23d4`). `MAIN.COM` (`1000:067e`)
pone antes `cd26 = 0xFFFF` (el B del mando no es arriba) y dibuja
`MOYOU.DAT` (`929e`); después sigue en `069e`.

**El menú del juego** (`03f5`, texto `048d`, ventana `(0xA,0x26)-(0x18,0xC6)`):
se pide con el RUN o el SELECT del mando (arriba y abajo, o izquierda y
derecha, a la vez y solos: `1000:8bfd`) o la tecla `0x5C` del teclado
(`1000:9b94`; nosotros Esc), en `f227`; `MAIN.COM` lo abre al final de la
pasada (`1000:9aed`), sobre la página que se ve, y luego pone a 0 sus
contadores de cuadros y dibuja en la otra. *Guardar* (`05f4` con 0: no en
una repetición; el disco con la misma marca que al empezar, o «¿escribir
encima?»; el sitio con el nivel y las vidas del principio del nivel
(`cd28`), el tiempo, las velocidades, el nombre; «¿seguro?»; el primer
sector y las teclas del sitio), *los mejores tiempos* (`0e9c` con 0: una
tecla), *el nombre*, *la velocidad al moverse y al luchar* (`cd08`, `cd0a`,
de 1 a 9), *la pantalla en negro al cambiar de sala* (`cd0e`, «ON/OFF»),
*terminar* (`0fd1`: «¿seguro?», `f2cb = 0xFF`: canción 8, fundido y el
menú del título) y *seguir*.

**Lo nuestro en el menú del juego y en el del título** (no está en el
original): *Opciones* (en el del juego tras la pantalla en negro; en el del
título antes de *volver a la demo*), y al final *Volver al launcher* (o
*Salir del programa* si no lo abrió el launcher; en el del juego pregunta
«¿seguro?» con la ventana de *terminar*, en el del título no hay partida que
perder).

**Las ventanas que se dejan** (diferencia con el original): en el original
una ventana cerrada se queda en pantalla, oscurecida (`2810:0129` solo
oscurece la última al abrir otra), y se van acumulando hasta volver al
juego o a la demo. Aquí, al volver al menú del título, al del juego o al de
las opciones, la pantalla vuelve a estar como antes de abrir la ventana
elegida (`MenuWindow::keep`/`putBack`: la página y cuál es la última
ventana). Opciones abre *Sonido* (el volumen de la música y el de los
efectos, de 0 a 10: se elige uno y se cambia con las flechas, se oye al
momento; A lo deja, B lo devuelve) y *Vídeo* (cada línea ON/OFF con A:
pantalla completa, también con Alt+Enter, y el filtro suave de Super
Nintendo; *FPS*: ORIGINAL, 30, 60 o 120, el movimiento suave).

**El movimiento suave** (nuestro, `PlayDraw::between`): el juego dibuja
cada paso en la página que no se ve y la muestra al acabar la espera (4
cuadros o más), así que mientras se ve un paso el siguiente ya está
dibujado. Cada dibujo guarda lo suyo (`DrawnFrame`: la sala con las llamas,
la lista de lo que se mueve con de quién es cada entrada, y lo que se pinta
después de la lista: pinchos delanteros, vidas, letreros, como los bits que
cambió). Entre dos pasos se rehace la página que se ve con el príncipe y el
guardia (y sus espadas) desplazados hacia donde están en la otra, la parte
de la espera que ha pasado: sin retraso, la imagen llega al paso siguiente
justo cuando el juego lo muestra. Se sigue el centro de los puntos de cada
dibujo y su fila de abajo; no se desliza al girarse, al cambiar de sala ni
en saltos de más de 48 puntos a lo ancho o 96 filas. Los muñecos se pueden
dibujar punto a punto (el original, de 4 en 4). Se dibuja con la memoria del
juego y su máscara, que se guardan y se devuelven. Comprobado: rehecha sin
mover a nadie, la página es igual punto a punto (nivel 1 y la demo entera,
`--test-smooth`); el príncipe al correr no avanza más de 4 puntos de un
cuadro al siguiente (sin la opción, hasta 13).

También en las escenas de la princesa (`PrincessScene::between`): cada paso
se dibuja igual en la página que no se ve y se cambia al acabar su espera;
cada página guarda su lista de dibujos, y entre dos pasos se rehace la que
se ve (el fondo guardado bajo los dibujos puesto de vuelta) con la princesa
y el otro personaje (Jaffar, el ratón o el príncipe) desplazados hacia los
de la otra. Comprobado igual punto a punto en todas las escenas; en la del
final, los saltos del príncipe al entrar pasan de 10 a 1. Los 9 trozos de
partida del final son juego y ya se suavizan.

**Controles** (nuestros, en Opciones): *Teclado* (arriba, abajo, izquierda,
derecha y acción: se elige la línea y se pulsa la tecla nueva en 3
segundos; la línea que la tenía se queda con la vieja; Esc lo deja) y
*Mando* (acción, saltar y menú, que son el A, el B y el RUN del mando de
FM Towns; con el dibujo del mando de los otros menús en el dorado y el azul
de estas ventanas). El teclado numérico sigue como en el original, y en los
menús funcionan siempre también las teclas y botones de siempre. Se guardan
en `options.ini` (`keys=`, `pad=`). Se probaron y se quitaron el filtro CRT (las tramas de 8 colores
ya se parecen a la rejilla de un monitor: era el doble) y suavizar las
tramas (mezclar los puntos alternados en el color que imitan: se veía mal). Se guardan en `UserData\pop1towns\options.ini`. El
chip FM toca a la vez las canciones y los efectos: un efecto suena en los
canales 4 y 5 del chip (las pistas 10 y 11) mientras calla las pistas de la
canción en ellos (`12f1`), así que su volumen se aplica canal a canal en la
salida del chip emulado (Nuked OPN2 saca cada canal en su turno de 4 de sus
24 pasos); la música del CD lleva el volumen de la música. Los textos
japoneses de estas ventanas son nuestros (`translation.cpp`), con sus
letras añadidas a `townsFont.inc`.

**El disco de usuario** (`INT 93h`: `AH=5` leer, `AH=6` escribir, `AH=0Ah`
formatear; `2907`, `2999`): pistas de 8 sectores de 1 KB, dos caras.
- Pista 0, sector 1 (`f400`, 1 KB): `f400` la palabra 1, `f402` «USER DISK»
  (el disco del juego dice «GAME DISK»), `f40c` 4 bytes (la marca del disco,
  se comparan al guardar), `f410` las 10 partidas (8 bytes: nivel, vidas,
  minutos, segundos×8, velocidades), `f460` su tiempo al empezar el nivel
  (3 bytes), `f480` los mejores tiempos de los 12 niveles (16 bytes:
  minutos, segundos×8, nombre de 8, `+0xC` si hay, `+0xE` vidas, `+0xF` sus
  partes), `f610` los nombres de las partidas.
- Pistas 1 a 12: las teclas grabadas del mejor tiempo de cada nivel (8 KB);
  `0xD` a `0xF`, las segundas y terceras partes.
- Pistas `0x10 + 2n` y la siguiente: las teclas de la partida `n` (16 KB).
Nuestro disco es un archivo en `UserData\pop1towns\userdisk.img`, siempre
«metido». Sin archivo es un disco de usuario recién hecho (formateado, con
su primer sector como lo escribe `1902`): el jugador no tiene que hacerlo
desde el menú (el original, sin disco, pide meterlo una y otra vez y el
juego no sigue). El archivo se escribe con lo primero que se guarda.
Por eso el menú del título **no tiene «crear disco de usuario»** (ni en
japonés: se quita su tercera línea; las traducciones dan cinco): solo
borraba el disco. Si el archivo no es un disco de usuario (dañado), al
empezar sale el aviso de «haz primero el disco de usuario»; en español,
que se borre el archivo.

**Las teclas grabadas** (`1c2b`, en los segmentos `cc10`, `cc12`, `cc14`,
8 KB cada uno): pares (teclas, pasos − 1); con `cd24 = 0` se graban,
con `cd24 > 0` se repiten, con `cd24 = 0xFFFF` nada (lleno).

## Al acabar un nivel

`MAIN.COM` `1000:07d4`: en la demo, fin. En una repetición (`cd24 > 0`), las
teclas del nivel siguiente: las de los niveles 13 y 14 ya están en memoria
(`0b7f`: `cc12` → `cc10`; `0b9c`: `cc14` → `cc10`); las demás las lee la
función 5 de `SUBPROG` (`1820`: el disco, su marca, la pista del nivel);
si no hay, canción 8 y fin. Luego `07fe` (fin de la grabación, el tiempo
con que acabó en `cd14`/`cd16`) y, jugando, `0c0c` guarda aparte las
teclas de los niveles 12 y 13 (`cc10` → `cc12`, `cc14`): el mejor tiempo de
los tres últimos niveles es uno solo. En el nivel 3, sala 6 (`2c2a`), la
primera vez se guardan las teclas hasta ahí (`cc10` → `cc12`, `f216 = 1`:
el nivel tiene dos partes).

**El mejor tiempo** (función 2, `1ac3`): no en una repetición ni en los
niveles 12 y 13. El tiempo (minutos y toques, `0x1e0` el minuto) contra el
de la tabla `cs:65b4` (16 bytes por nivel, el 14 en el sitio 12): si es
mejor, el tiempo, sus partes, `0xFFFF` si las teclas están enteras, las
vidas, el nombre; el disco (su marca: «¿escribir encima?»), las pistas de
teclas (`1bbc`) y el primer sector.

Después, el fundido, la escena del nivel siguiente si tiene (`a21c`) y el
nivel.

## Las escenas entre niveles

`1000:a21c` con el nivel que viene: 2, 4, 6 (la princesa espera), 8 (llega
el ratón), 9 (se va), 12 (la princesa en el reloj si quedan 5 minutos o
menos), 15 (el príncipe llega: el final), 16 (se acabó el tiempo). La
canción `0x14`, `0x15` en el final, `0x18` en la del tiempo. Antes del
nivel 15 una tecla la corta. El reloj, por los minutos que quedan (`a832`).
Hechas en `princessScene` (la de la presentación es la del nivel 0).

## El final

`1000:082b`, tras la escena del nivel 15 (`cd1e = 0xFFFF`: los personajes
no suenan). Hecho en `core/pop1towns/ending`:
- Fundido, la **pista 11** del CD (sin parar) y tres imágenes
  (`ENDING1-3.DAT`) dibujadas en la página 1 y fundidas sobre la 0: el
  trono (en 0, 0x310 cuadros), el balcón y la pareja (en `0xc93`, sobre el
  marco de la primera, 0x310 y 0x4b0).
- **9 trozos de partida** (`0952`, `cd1c = cd1e` = 1 a 9): cada uno un nivel
  con sus vidas (tabla `1000:0a08`: 1, 3, 3, 6, 4, 11, 12, 13, 14) y sus
  teclas (`SUBPROG` función 7, 4: `56d5`, palabras), sin borrar las
  páginas, hasta que se acaban sus teclas. El primero toca la canción
  `0x16`.
- Tras cada uno, **los nombres** (función 7, 3, `50ca`): un marco negro que
  se cierra en 16 pasos de 2 cuadros hasta una ventana (`61dc`), una pausa
  (`6236`) y las líneas de texto (`62e7`, en inglés: «Original Game / Jordan
  Mechner», «Programming / Akihiro Hino»... y «Special Thanks») con las
  letras de `EFONT.DAT` (24 filas, anchos en `62ba`), que suben fila a fila
  (24 pasos de 2 cuadros) con un tramado por fila (`612a`). La pausa movería
  el principio de la pantalla (`f2d3`), pero el vertical de `MAIN.COM`
  (`a1c6`) no escribe al chip de vídeo (`0a32`, que lo haría, no lo llama
  nadie): la pantalla se queda y los nombres van donde la habría movido.
- **El palacio**: `ENDING4.DAT` en la página 1 mientras siguen los últimos
  nombres (0x230 cuadros), la página 0 a negro en 64 pasos finos (`ad03`),
  la canción `0x17` (pista 14), el palacio fundido (función 7, 5, `579f`),
  «The End» (`ENDING5.DAT`), las dos banderas que ondean (`ENDING6.DAT`, 2
  juegos de 6 dibujos, cada 5 cuadros), la música parada, fundido y la
  presentación otra vez. (La espera de una tecla de `0935` mira las banderas
  de la llamada anterior: no espera.)

## Los textos traducidos (nuestros)

El original solo está en japonés. Una traducción es un archivo nuestro,
`Languages/pop1towns-<código>.txt` (como los de DOS: `clave = texto`, en
UTF-8; el launcher la elige y pasa `--language <código>`; el original es
`ja`). Hay inglés, español, portugués, francés, alemán y ruso. Sin archivo,
o sin una clave, sale el texto japonés del CD (en inglés, los letreros y
los títulos del final del original, que ya lo están).

- **Las letras de los menús y de la historia**: las latinas y cirílicas de
  anchura completa de la misma fuente libre Shinonome (filas `0x23` y
  `0x27` de JIS, signos de la `0x21`, «» como ≪≫) y una ß nuestra, movidas
  a la izquierda de su casilla y cada una tan ancha como es
  (`townsLatin.inc`, de `tools/fmtownsFont.py`), con 2 píxeles entre letras
  y 5 de espacio. Las tildes, la diéresis, la ñ, la ç y ¿ ¡ se dibujan
  encima (`util::splitLetter`, como en DOS), con una fila más arriba de la
  casilla para las de las mayúsculas. Se escriben como las japonesas: en
  negrita y, en la historia, con su contorno negro.
- **En los bytes del juego**: una letra traducida ocupa dos bytes, como una
  japonesa: `F0` y su código Latin-1, o `F2` y el byte bajo de su código
  cirílico (`U+04xx`); `F1 n` lleva al byte `n` de la línea. Las páginas de
  la historia del CD no usan esos primeros bytes, y en las ventanas solo se
  leen en los textos traducidos.
- **Los menús y mensajes**: cada clave sustituye un texto de `SUBPROG.COM`
  (lista en `core/pop1towns/translation.cpp`). Los menús escriben sus
  números y nombres en bytes fijos de la ventana: el texto traducido deja
  su sitio con `[n]` (p. ej. la lista de partidas: nivel en el byte 8,
  vidas en el 16, tiempo en el 22, nombre en el 34). Con un texto traducido
  más ancho (o con más líneas) que el japonés, la ventana se hace tan
  grande como haga falta: hacia la derecha (o, en el borde, hacia la
  izquierda) y hacia abajo. La cabecera de la lista de partidas tiene dos
  textos: `saves.save` y `saves.load`.
- **La historia y las palabras sobre la sala**: cada página se reparte en
  líneas de 512 píxeles (lo que ocupan las 32 letras japonesas), y cada
  `|` empieza un párrafo con su espacio ancho. Van a una copia de
  `SUBPROG.COM` pasado su final (`0x8000`), con su tabla (`5A10`) apuntando
  a ellas; las escenas leen esa copia.
- **Los letreros** («LEVEL n», «nn MINUTES LEFT», «PUSH SPACE BAR»): las
  letras del juego (`FONT.DAT`) solo tienen mayúsculas sin tildes y
  números. Los traducidos se escriben con letras nuestras al estilo de
  esas (`townsSign.inc`, de `tools/fmtownsOwnFonts.py` a partir de PT Serif
  Bold, licencia OFL): casillas de 16 píxeles, trazo fino, mayúsculas con
  tilde y cirílicas, 4 filas más arriba para las tildes (caben en el borde
  negro de la caja). `PlayRam` guarda el texto traducido por la dirección
  del original; al poner el letrero (`1000:53c1`) se compone con su número
  (`%`) y se mueve para que su centro quede donde el del original.
- **Los títulos del final** (la primera línea de cada uno de los 9 bloques:
  «Original Game», «Programming»...): la fuente del final (`EFONT.DAT`)
  solo tiene `()-.ABCDEFGHIJKLMOPSTY` y `abcdefghiklmnoprstuvwyz`. Los
  traducidos se escriben enteros con letras nuestras de 24 filas
  (`townsHeading.inc`, de Kurale, licencia OFL, de aire caligráfico como
  la original), cada una tan ancha como es, con su centro donde estaba el
  original; los nombres siguen con las letras del juego.
- **Sin traducir**: los errores de disco de `MAIN.COM` (con el CD bien leído
  no salen) y lo que está dibujado en las imágenes (el nombre del juego,
  «a game by», «The End»).
- **Diferencia con el original**: al escribir el nombre, el original da el
  nombre por acabado si el botón A o B está apretado (`2810:2076` lee el
  mando tal cual); en la máquina, dibujar la ventana tardaba lo bastante
  para que el jugador lo soltara. Aquí se dibuja al instante, así que se
  espera a que se suelte el botón con el que se eligió.

## Lo que falta

- Más opciones (las mejoras): los controles.

## Ver el original: Tsugaru

- Emulador libre de FM Towns (`github.com/captainys/TOWNSEMU`, versión
  v20260522) en `D:\decompilados\tsugaru`. Necesita las ROM de la máquina:
  un juego coherente del usuario (las `_a`: `FMT_SYS`, `FMT_DOS`, `FMT_FNT`,
  `FMT_F20`, `FMT_DIC`, más `MYTOWNS.ROM`) en `D:\decompilados\fmtowns-rom`;
  mezclar ROM de modelos distintos no sirve.
- Arranque (rutas con `/`; con `\` sin comillas, la consola de Git Bash las
  pierde y dice «Unable to load ROM images»):
  `Tsugaru_CUI.exe D:/decompilados/fmtowns-rom -CD "<imagen>.cue" -GAMEPORT0 KEY -SCALE 150`.
  El mando con el teclado: flechas, Z, X, A, S. Comprobado por el usuario:
  arranca el juego, con imagen y sonido.
- Lo que no tiene: quitar el sonido ni guardar capturas. Para pruebas sin
  molestar habrá que silenciar su sesión de audio de Windows y capturar su
  ventana con PrintWindow; las teclas y la depuración, por su consola
  (`TYPE`, `BP`, `PRINT`...: ver su `command.md`).
