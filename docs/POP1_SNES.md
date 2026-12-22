# Prince of Persia para Super Nintendo: la ROM

Lo aprendido de la ROM y de su código (65816), con sus direcciones
(`banco:dirección` de la consola). Los formatos de los datos, cuando se
conozcan, van a `docs/FORMATOS.md`.

## Las copias

| Versión | Archivo | Tamaño | CRC-32 | Copia de trabajo |
|---|---|---|---|---|
| EE. UU. | `Prince of Persia (USA).sfc` | 1.048.576 | `891BB2BB` | carpeta de trabajo `pop1-snes` (también como `POPSNES.SFC`) |
| Japón | `Prince of Persia (Japan).sfc` | 1.048.576 | `CFC71E89` | carpeta de trabajo `pop1-snes-jp` |

Cabecera (`00:ffc0`): título `PRINCE OF PERSIA`, mapa `0x20` (LoROM, lenta),
sin RAM de cartucho (las partidas son contraseñas), 8 Mbit; región 1 (EE.
UU.) y 0 (Japón). Las dos ROM difieren en 485.270 bytes: no es solo el
texto.

## Ghidra

- Lenguaje `65816:LE:24:snes` (de `joshleaves/ghidra-snes`, MIT), compilado
  en `Ghidra/Processors/65816`. Importada como binario en bruto y preparada
  con `tools/ghidra/SnesLoRom.java`: cada 32 KB de la ROM en
  `banco:8000-ffff` desde el banco 00 (y su espejo en 80+), la RAM
  (`7e`-`7f`, sus primeros 8 KB también en `00:0000`), los registros del PPU
  (`2100`) y de la CPU (`4000`-`43ff`). Programa `POPSNES.SFC` del proyecto
  `Prince`; `run.ps1 -Program POPSNES.SFC ...`.
- Tras el análisis automático, 1.139 funciones.
- **El descompilador es ruidoso** con este procesador: escribe cada byte que
  se mete en la pila y cada registro. Sirve para ver la forma (qué llama a
  qué); los detalles, mejor con `Disassemble.java`.

## Arranque y bucle

- Vectores: reset `00:8000` (modo emulación), NMI `00:a34a`, IRQ `00:a92a`
  (nativos); COP y BRK `00:a92b`.
- `reset` (`00:8000`): pasa a modo nativo, pila en `01ff`, página directa 0,
  banco de datos = el del código; apaga la pantalla (`INIDISP` = 0x80), las
  interrupciones y el HDMA; prepara (`00:98aa`, `9a7e` borra la memoria de
  vídeo, `9b7c`, `f84b`, `f122`, `a931`, `a331`, `02:91f4`, `00:cf22`,
  `8055`) y repite para siempre `03:8000` y `01:ed23` (el bucle del juego).

## Vídeo

- Las copias a la memoria de vídeo usan el DMA con `X = 4300` y
  direccionamiento `dp,X` (no aparecen como `STA $4302`).
- La NMI vacía una cola en RAM (`$0800` modo, `$0801` cuenta, `$0802`
  puntero, `$0804` tamaño; datos en el banco `7f`), `00:a71e`-`a7f3`.

## Sonido

- El chip de sonido (SPC700 con su mezclador de 8 voces) está escrito en
  `util/snesApu` a partir de su comportamiento documentado; toca el programa
  de sonido de la propia ROM. Sin la ROM de arranque del chip: el programa
  se copia directo a su memoria.
- La biblioteca de sonido (`02:9219`, una función por número; llamada desde
  `00:f84b`-`f9c5`), en `core/pop1snes/sound`:
  - `02:9826`: el programa (`02:99a1`, 0x10ae bytes) a `0460` y arranca allí.
  - Recursos de sonido en `1d:8000` (3 bytes cada uno, `00:99a1`): 0
    instrumentos de los efectos, 1 los efectos, 2 instrumentos de la música,
    3 en adelante las canciones (0-0x21).
  - Al encender (`02:91f4`): `f910`, `f8d6`, `f87c` (instrumentos de la
    música a `3f00`: lista de muestras y muestras), `f8f1` (`02:95ff`: 0x2e
    ajustes de 11 bytes de los efectos y sus instrumentos desde `0000`).
  - Órdenes por el puerto 0 con el 1 de aviso (`98ac`), bytes (`98ca`),
    tamaños por los puertos 2-3 (`9906`) y datos de tres en tres (`9929`).
    0 parar canciones, 1 tocar (sitio 0: la del nivel; 1: la corta encima),
    2 instrumentos, 3 cargar canción, 4 bajar volumen, 0x0c ajustes de
    efectos, 0x0d efecto en un canal, 0x0e parar canal, 0x10/0x11 pausa,
    0x12 qué canales suenan (respuesta en el puerto 2). El puerto 3 del
    chip no es 0 mientras suena la canción corta.
  - Efectos: `01:c93a` → `02:9263` guarda los dos de más prioridad del turno
    (prioridad: primer byte de su entrada; entradas de 3 bytes desde el
    desplazamiento en `+0x13` del recurso 1); `02:92f3` los manda a los
    canales 6 y 7 (sus bytes hasta el 0). `01:ef03` los olvida cada turno.
  - Canciones: la de cada nivel en `02:945c` (`02:9429`); las cortas
    (`01:ea4d`, número y tipo) las toca `01:f6f4`: tipos 0, 3 y 5 dejan sin
    mando mientras suenan (`$0574`); al terminar vuelve la del nivel
    (`02:9410`), salvo tras los tipos 2 (muerte) y 5 (siguiente nivel). El
    cambio de nivel espera a que acabe (`01:ef9d`). La pelea cambia la
    canción (`02:9361`).
- Comprobado: la música del logo y del título y la del nivel 1 suenan (WAV
  de prueba, `--test-sound`); el efecto de la reja suena en el canal 6.

## Textos que se ven en la ROM (ASCII)

`TRAINING MODE !!` (`00:90f5`), la pantalla de contraseña (`ENTER
PASSWORD`, `02:d4dd`; letras `BCDFGHJKLMNPQRSTVWXYZ`), `BEST TIME`, `CLEAR
TIME`, `OK  CANCEL  INITIALIZE`. Los textos de la historia no están en
ASCII (dibujos o con otra codificación).

## Cómo se estudia

- **Mesen 2** (solo para estudiar) en modo de
  prueba: `Mesen.exe --testrunner <rom> <script.lua>`, sin sonido y sin
  dibujar (abre una ventanita negra que se cierra al acabar). En
  `settings.json`: acceso a archivos para los scripts, sin sonido, sin
  buscar actualizaciones, sin guardado automático ni rebobinado. Los scripts
  de prueba (en `build/tmp/snes`): capturas cada N cuadros, registro de cada
  DMA (`420b`), quién lee cada trozo de la ROM, y **cada instrucción que se
  ejecuta con sus banderas** (8 o 16 bits).
- `tools/snes65816.py` desensambla con esas banderas (o, para el código que
  no se ejecutó, en línea desde unas banderas dadas siguiendo `REP`/`SEP`).
  Ghidra se pierde cuando una subrutina vuelve con otro tamaño de registro
  (p. ej. tras `00:aaba`).

## Lo que enseña el arranque (primer minuto, capturas de Mesen)

Logotipo de Konami, título («Programmed by Arsys Software, Inc.», «© 1992
Konami», «Licensed by Nintendo»), la historia en texto sobre dibujos (luna y
mar, el jardín del palacio con el príncipe detenido) y el palacio.

## Recursos: la tabla de `04:8000`

92 punteros de 3 bytes (`04:8000`-`8113`); los datos empiezan en `04:8114` (el último, el 91, en
`0e:eb26`) y cada recurso empieza donde acaba el anterior. `00:98f2` y
`00:997f` dan el puntero de un número (el segundo suma 0x4b: los
**dibujos de pantalla completa** son los recursos 75-91).

### Dibujos de pantalla (`00:b519`, `00:b5c7`)

Primero la **disposición de las casillas** (palabras de pantalla de la
consola: casilla, paleta, prioridad, volteos) comprimida por palabras
(`00:b561`): palabra `Y`; si su bit 13 es 0, o sus bits 14-15 valen 3, se
copia tal cual; si no, `Y & 0x3ff` veces la palabra siguiente: igual (bits
14-15 = 0), subiendo de 1 en 1 (= 1) o bajando (= 2). `b519`: 0x380
palabras (32×28) en `7e:2000`; `b5c7`: dos de 0x700 (64×28) en `7e:2000` y
`7e:2e00`. Después una palabra con el número de casillas y las casillas
(`00:afee`) en `7e:2800` / `7e:3c00`.

**Casillas** (32 bytes, 4 bits por punto: filas de los planos 0-1 en los
bytes 0-15 y de los planos 2-3 en 16-31): un byte de orden por casilla
(tabla `00:b00f`, 26 órdenes):

| Orden | Qué hace |
|---|---|
| 0 | 32 bytes tal cual |
| 2 | dos palabras: la primera se repite en las 8 filas de los planos 0-1, la segunda en las de los planos 2-3 |
| 1 | un byte repetido 32 veces |
| 3-6 | de 1 a 4 grupos (máscara de filas, 4 bytes de fila que se ponen en esas filas); las filas que no tocó ningún grupo, 4 bytes cada una |
| 7 | un byte: cada bit 0-3 pone un plano entero a 0 o a 0xff (casilla de un color) |
| 8 | máscara de filas: en las marcadas, un byte con 2 bits por plano (00, 55, aa, ff); en las otras, 4 bytes |
| 9-23 | `orden - 8`: bit por plano; si está, un byte de relleno y una máscara (filas con relleno, las demás un byte cada una); si no, 8 bytes del plano |
| 24, 25 | una casilla anterior del mismo bloque (número de 1 byte o de 2) y una máscara: las filas marcadas se copian de ella, las otras 4 bytes |

Comprobado: **todos los dibujos de pantalla (75-91) se descomprimen** y
acaban justo donde empieza el siguiente. De 32×28: 75 (logotipo de Masaya),
79 (cielo de noche), 80 (marco ornamental), 81, 82 (letras del título),
83, 85-87, 88-89 (nubes), 90 (una **fuente japonesa**, kana y kanji, que
quedó en la ROM americana). De 64×28 (`00:b5c7`): 76, 77, 78, 84 y 91
(logotipo de Konami).

### Gráficos de nivel (`00:aa9d` y `00:af09`)

Los llama `00:aa35` (desde `03:b400`) al empezar un nivel; el número de
recurso va sin el 0x4b (nivel 1: recurso 37 con `aa9d` y 39 con `af09`).
Comprobado byte a byte contra la memoria de Mesen justo al acabar cada
llamada: bloques, casillas y lo que se copia a la memoria de vídeo, y los
dos recursos acaban donde empieza el siguiente.

1. Una palabra: cuántos **bloques** distintos hay.
2. **Lista de 256** (`aaeb`): palabras; si los bits 14-15 del byte alto
   son 0, la palabra va tal cual; si el bit 15 está, una serie creciente
   (valor = byte bajo, cuántos = bits 0-6 del byte alto, 0 = 128); si solo
   el bit 14, el mismo valor repetido (bits 0-5, 0 = 64).
3. `ab42`: para cada número de bloque, el primer sitio de la lista donde
   sale.
4. **Bloques** (`ab76`): 256 bloques de 24 palabras de pantalla (48 bytes,
   en `7e:8000`; `af09`, en `7e:b000`). La primera vez que sale un número
   en la lista se lee su bloque; las siguientes se copia. Cada palabra: un
   byte de orden; `001xxxxx` = una palabra (bytes al revés) repetida x
   veces; `011xxxxx` = la misma, sumando 1 cada vez; `101xxxxx` = la palabra
   x de este bloque; si no, el byte es el alto y el siguiente el bajo.
   `af09` además pone a cada palabra el bit 13 (delante) y suma 2 a la
   paleta.
5. Otra palabra (cuántas casillas) y **otra lista** (`ac56`, 512 entradas
   de 9 bits; en `af09` es como la del paso 2, de 256).
6. **Casillas**: `aa9d`, de 2 bits por punto (16 bytes, `acaf`, tabla
   `00:acd3`, 21 órdenes); `af09`, de 4 bits (las del dibujo de pantalla).
   Van a `7f:4000`.
7. `aeb7` copia a la memoria de vídeo la casilla que dice cada entrada de
   la lista (`aa9d`: palabra `0x4000`; `af09`, `b264`: `0x3000`).

Órdenes de las casillas de 2 bits (filas: plano 0 en los bytes pares,
plano 1 en los impares):

| Orden | Qué hace |
|---|---|
| 0 | 16 bytes tal cual |
| 1 | un byte repetido 16 veces |
| 2 | una palabra repetida en las 8 filas |
| 3 | 8 bytes, cada uno en los dos planos de su fila |
| 4, 5 | 1 o 2 grupos (máscara, byte) del plano 0 y el resto de filas byte a byte; el plano 1, igual al 0 |
| 6-9 | 1 a 4 grupos (máscara, palabra) por filas; las demás filas, una palabra |
| 10-14 | plano 0 y plano 1 por separado: tal cual (8 bytes) o con 1-2 grupos (máscara, byte) |
| 15 | nada: la casilla no se escribe (no avanza) |
| 16-19 | relleno 00, 55, aa o ff; una máscara de 16 bits dice qué bytes son relleno, los demás se leen |
| 20 | una casilla anterior (palabra) y una máscara: filas copiadas o leídas (2 bytes) |

## Paletas

No están comprimidas: **filas de 16 colores** (32 bytes, color de 15 bits
como los guarda la consola) seguidas. `03:a7ee` (A = grupo, X = fila)
toma el grupo como un recurso (`0x45 + A`: el grupo 0 es el recurso 69,
`0a:dfc4`) y la fila `X` de 32 bytes, y la pone en `$0b99`; `03:a8d7` la
escribe en la paleta de la consola. Ejemplo: el logo de Konami usa las
filas 0x1a-0x20 del grupo 0 (`0a:e304`...), en las filas 0-6 de la
paleta. También hay paletas en `00:a130`-`a18f`.

## Cómo se dibuja la pantalla

Todo lo visto del principio (logo, título, historia, palacio) usa el
**modo 1** de la consola: dos capas de 16 colores (BG1, BG2), una de 4
(BG3), los muñecos y la mezcla de colores (sumar la "pantalla de debajo"
o un color fijo). `build/tmp/snes/ppu.py` (provisional) dibuja un cuadro a
partir de la memoria de vídeo, la paleta, los muñecos y los registros que
da Mesen: el título sale **idéntico píxel a píxel**; en las demás quedan
menos de 1 % de puntos distintos (cambios a mitad de cuadro).

Copias a la memoria de vídeo del logo de Konami (lista en `03:a171`, la
lee `03:a787`; 9 bytes: dirección en palabras, modo, registro, origen de
3 bytes, tamaño): casillas `7e:3c00` → `0x0000` (0x4000 bytes), mapas
`7e:7c00` → `0x2000` y `7e:8c00` → `0x3000`.

## Fundidos y esperas

- `03:aa65`: espera A veces X cuadros (`03:a286` espera un cuadro con
  `03:a2b7`, cuenta con `$00`, que sube cada interrupción de pantalla).
- Brillo: en cada interrupción de pantalla (`00:a3f7`), si el bit 0 de
  `$0215` está, se suma la velocidad (`$0217`, bits 0-6) a `$0219`; al
  llegar a `$0218`, se le resta y el brillo (`$0216`) sube uno (bit 7 de
  `$0217` a 0) o baja uno (a 1), entre 0 y 15. Se escribe en `$2100` al
  empezar la siguiente.
- `03:a2d3`: aclarar desde negro (velocidad 1, divisor 2: un paso cada
  2 cuadros). `03:9ef0`: oscurecer (velocidad 1, divisor 1) y esperar
  20 veces X cuadros.

## Secuencia del principio (`03:8000`)

`03:802a` → `9ca9` (logo de Konami: `9f18` lo carga, `9cb4` lo anima y
`9ef0` lo apaga) → `95e6` (título) → `8083` (historia). Cargas vistas en
Mesen (cuadro: rutina, recurso): 143 `b5c7` 91 (Konami); 676 `b519` 79 y
685 `b519` 82 (título: cielo en BG2, letras en BG1, `$2130=02`,
`$2131=24`: el cielo se suma donde el título es transparente); 1495-1510
79 y 80; 2332 y 2768 `b5c7` 78; 3355 `b5c7` 84; 3988 `b52b` 71 y 72;
6687 y 6703, nivel 1.

## Ajustes de pantalla (`00:9b87`)

Tabla en `00:9fda`, 57 bytes por ajuste (A = número). Lo que escribe:
byte 0 → `$2100` (y `$020c`), 1 → `$2133`, 5-7 → `$2130-$2132`, 0x18-0x19 →
`$212c-$212d` (pantallas principal y de debajo), 0x1c-0x1d → `$2101`
(muñecos), 0x1e-0x1f → `$2105` (modo), 0x2d-0x30 → `$210b-$210c` (casillas
de cada capa), 0x31-0x38 → `$2107-$210a` (mapas y su tamaño). Desplazamientos
a 0 y verticales a `ffff`; toda la paleta desde `00:a130`. El logo usa el 3,
el título el 1.

## El motor (`core/pop1snes`)

El principio ya se juega en el motor propio, paso a paso como la ROM (ver
`src/core/pop1snes/README.md`). Comprobado contra Mesen: el título y el
logo de Konami salen idénticos punto por punto en el cuadro equivalente;
cada parte dura lo que dice el código (deslizamiento 32 cuadros, giro de
colores 12, subida 128, brillo del fondo 31, espera 256 + 20; título: onda
224, espera 300, salida 228). Lo único medido y no leído: los cuadros que la
consola tarda en descomprimir con la pantalla apagada (12 en el logo, 30 en
el título) y en mandar la música (8).

Título: BG3 es una sola casilla repetida (`03:9828`: 8 bytes de la tabla
`03:992f` por nivel, 0x20 = todo puntos) que tapa el nombre con puntos
negros a los que se suma el cielo; el nivel baja de 0x20 a 0 cada 5
cuadros. Una onda (`03:9a30`, 224 palabras) mueve BG1 y BG3 de lado línea a
línea (HDMA a `$210d` y `$2111`, tabla en `7f:f3b4`) y sube una línea por
cuadro.

## La historia (`03:8083` a `03:93a9`)

Cada escena es un programa propio del banco 03 (en el motor, `story.cpp`):

| Escena | Dirección | Primer cuadro en Mesen |
|---|---|---|
| Preparación del cielo | `9671` (al final del título) | 1495 |
| Cielo con dos páginas | `8083` | 1523 |
| Jardín (los dos juntos) | `8337` | 2329 |
| Jardín (el arresto) | `86b0` | 2765 |
| Salón del palacio | `9096` | 3352 |
| Habitación de la princesa | `93a9`: llama al motor del juego (`02:c821`) | 3985 |

- **Jardín** (`8337` y `86b0`, el mismo bucle): turnos de 2 cuadros; cada
  5 turnos se mira si la lista de órdenes (`03:86a4` / `03:8a21`: orden y
  turnos) llegó a su 0. Órdenes: 1-3 página, `ff`/`fe` letras que se
  oscurecen o aclaran, `80` nada. Los dibujos de las figuras avanzan cada 5
  turnos (`$0c29`-`$0c2b`). Medido: un turno con 4 filas o más de muñecos
  que mandar a la memoria de vídeo tarda un cuadro más.
- **Salón** (`9096`): BG1 (pared, `$0b86`, mapa en `4000`) avanza un punto
  por turno y BG2 (suelo, `$0b88`, `4800`) uno cada dos; cada 8 puntos entra
  una columna (`03:a5f1` / `a699`, copia de tipo 5 de la cola: una columna
  de 28 palabras). Las columnas se repiten: `03:a741` (30 y luego 30-59) y
  `03:a754` (18 y luego 18-29). Antorchas en las columnas 0x1a y 0x26 del
  suelo (`$0b93`-`$0b98`; llamas: dibujo `0x43f` fijo en la memoria de
  vídeo `7a00`, dos muñecos de 8x8). El que camina (`$0b7f`) sale por la
  izquierda; el salón acaba cuando su x es negativa. Turnos de 1 cuadro.
- **Texto** (`00:c045`): fila = `((~n + 0x1c) & 0xff) >> 1` (n, primer
  byte de la página); letras como palabras `0x2200|c` en `7e:e000`; las
  letras van a la memoria de vídeo `3000` con el ajuste 4 y `5000` con los
  demás (`00:9f6b`).

## Muñecos (sprites)

- Dibujos: punteros de 3 bytes en `0f:8000 + n*3`. Cabecera: tamaño
  (columnas y filas de casillas de 16x16; el byte alto también sube el
  dibujo), luego las casillas empaquetadas por planos (`00:ef01`).
- Se desempaquetan en un almacén `7f:9dc0` (13 filas de 8 casillas, 0x400
  bytes la fila); al acabar el cuadro (`01:c5ee`) la tabla de muñecos se
  arma ordenada por profundidad (`00:f25e`) y las filas usadas van a la
  memoria de vídeo desde `6000`.
- Un muñeco con `y` en la pantalla empieza en la línea `y` (no `y+1`).

## El juego (motor de los niveles)

La lógica es la del original de Apple II traducida: las mismas variables
por personaje (16 bytes) y los mismos guiones de animación.

- **Personaje** (`$0457`-`$0466`, el que se mueve ahora; `$0467`-`$0476`
  copia): postura, x, y, mira (0 / ff), columna, fila, acción, vel. x, vel.
  y, puntero del guion (2 bytes), habitación, ... (orden de Apple II).
- **Guiones** (`seqtable`): punteros en `02:e9a7` (115, `01:ae42` =
  `jumpseq`), los guiones en el banco 02 (`01:ae54` = `getseq`). Mismas
  órdenes que DOS: `ff` ir a (2 bytes), `fe` darse la vuelta, `fd` arriba,
  `fc` abajo, `fb` x, `fa` y, `f9` acción, `f8` caída, `f7` si pesa poco,
  `f6` morir, `f5`/`f4` golpes, `f3` objeto, `f2` sonido, `f1` fin de nivel.
- **Cuadro del juego**: `01:f44a`-`f4d8` (príncipe, guardia, objetos,
  muñecos, `01:c5ee` fin del cuadro).
- **Nivel**: recurso `0x29 + nivel` (`$024c`, desde 0), desempaquetado por
  `00:b737` en `7f:e440` en 11 trozos (0x2d0 ×3, 0x100 ×4, 0xf4, 0x100 ×3).
  Cada trozo: byte `c`; bit 7: `c & 0x7f` bytes tal cual (0 = 0x80); 1: n
  y un valor repetido; 2/3: n y un valor que sube/baja; si no, n y un
  desplazamiento (byte si `c` = 4, si no palabra) desde el principio del
  trozo: copia de lo ya escrito. Comprobado contra Mesen (nivel 1).
  - `7f:e440`: el bloque de fondo de cada casilla (24 habitaciones × 30);
    `e710`: el tipo; `e9e0`: el modificador; `e170 = eeb0[e710]`
    (tabla del nivel); `ecb0` tipo → bloque de delante; `edb0`
    propiedades; `efb0` otra tabla por tipo; `f0b0` 4 vecinas por
    habitación (izq., der., arriba, abajo; ≥ 0x18 ninguna).
- **Gráficos de nivel** (`00:b677`): `$024d = 00:b6ee[nivel]` (juego de
  gráficos: 0,0,0,1,1,1,...,6,7,8,9,0,1), `$024e = $024d*4 + 1`. Los tres
  empiezan igual: una cuenta, una lista de 256 números (palabras; bit 14:
  tramo del mismo valor, bit 15: tramo que sube) y los bloques (el primer
  número nuevo de la lista se lee, los repetidos copian el primero).
  - `aa9d($024e)`: fondo (BG3): 256 bloques de 3×8 palabras de mapa en
    `7e:8000`; 0x200 losetas de 2 bits (orden propio `00:acaf`, 21
    órdenes) a vídeo `0x4000`.
  - `af09($024e+2)`: delante (BG1): bloques en `7e:b000` (con prioridad y
    paleta + 2), losetas de 4 bits (`00:afee`) a vídeo `0x3000`.
  - `b2b8($024e+1)`: piezas del medio (BG2): 256 piezas de 6×8 números de
    loseta en `7e:2000` (en cada fila, 3 de la casilla y 3 que caen sobre
    la casilla de la derecha); sus losetas en `7f:0000`, 64 bytes cada una:
    el dibujo (32), 8 bytes extra (`00:b401`: leídos, todo 0 o todo 1)
    doblados y la máscara (filas donde el dibujo es color 0) doblada.
  - Paleta (`$024e+3`, `00:b709`): 28 colores desde el 0, se saltan 4
    palabras, 96 colores desde el 0x20.
  - Pantalla de juego: ajuste 0 (`00:9b87`): BG1 losetas `0x3000` mapa
    `0x5800`; BG2 `0x0000` / `0x5c00`; BG3 `0x4000` / `0x7c00`; muñecos
    `0x6000`.
- **Habitación** (`00:b63c`; al empezar el nivel se dibuja primero la 0 y
  luego la de salida, `$024f`; la del nivel 1 es la 0x16):
  - `ba51`: vecinas en `$0250`-`$0257` y `7f:e020`-`e028` (la habitación,
    izq., der., arriba, abajo, arriba-izq., abajo-izq., arriba-der.,
    abajo-der.).
  - `bb13` + `bc6f`: ventana de 16×5 casillas: fila 0 la última fila de
    la de arriba, 1-3 la habitación (columnas 3-12), 4 la primera de la
    de abajo; columnas 0-2 y 13-15 los bordes de las vecinas. `e030`
    tipo (0xff ninguna), `e080` modificador, `e120` objeto, `e0d0` pieza
    (`edb0[tipo]`).
  - `b885`: mapa del fondo `7e:e000` (BG3): cada casilla, su bloque de
    3×8 desde la fila 2 y la columna 1; en la fila 1, la última fila de
    los bloques de la habitación de arriba (el bloque 0 si no hay).
  - `b940`: mapa de delante `7e:f000` (BG1), igual con `ecb0[tipo]`.
  - `bc8e`: el medio `7e:e800` (BG2, lleno de `3eff`): para cada casilla
    se fabrican sus 24 losetas (`c14c`; 3 en la fila de arriba, `c269`):
    la loseta propia encima de lo que deja caer la pieza de la izquierda,
    donde la propia es color 0 (`cac4`). Se guardan en `7f:4000 + n*0x300`
    (`00:864b`; fila de arriba `00:8687`), van a vídeo como losetas
    `n*24` (`00:85ab`, paleta 6) y al mapa donde dice `00:85fb`. Una caché
    (`c908`) reutiliza losetas iguales. Con objetos (rejas, pociones...:
    `e7fd`/`e7d8` con la tabla `00:e822`, `e4c1`), se dibujan entre la
    capa de la izquierda y la propia (`c57e`).
  - Después: `d0cc`, `02:abd9`, `cd4e`, `cdbf`, `cf3c` (por estudiar).
  - Comprobado: la habitación 0x16 del nivel 1, igual punto por punto
    que Mesen salvo lo que va encima (reja, llamas, príncipe, letrero).

- **El príncipe** (`01:f033` = `DoKid`, en el orden de Apple II):
  `LoadKidwOp` (`b5ad`), `rereadblocks` (`a970` = datos del cuadro
  `b194` + columna `b55b`), `unholy` (`cfad`), `ctrlplayer` (`f33b`; el
  mando: `PLAYERCTRL` `a07f`, `UserCtrl` `a0b6`, `GENCTRL` `a101`),
  `animchar` (`958a`), `gravity` (`dec3`: +3 hasta 0x21; +1 hasta 4 sin
  peso), `addfall` (`deed`), `setupchar` (`b0f1`), `rereadblocks`,
  `getedges` (`b4c7`), `firstguard` (`cc10`), `checkbarr` (`96e2`),
  `collisions` (`9875`), `checkgate` (`9aef`), `CHECKFLOOR` (`a976`),
  `checkpress` (`ad4c`), `checkspikes` (`b6ec`), `9f4e`, `9d70`, `f7fd`,
  `f09c`, `f0da`, `SaveKid` (`b571`). El juego avanza cada 4 cuadros.
  - `startkid` (`01:e01b`): habitación `7f:f110`, casilla `f111`,
    mirando al revés de `f112`; x = `BlockLeft` (`01:ece5`, 58 + 14 por
    columna) + 14; y = suelo de la fila (`01:ecff`: 0x3e, 0x7e, 0xbe; las
    filas van de 64 en 64); secuencia 5 (dar la vuelta) y un `animchar`.
    En el nivel 1 empieza en la fila 1 sin suelo: cae, aterriza agachado
    (`softland`) y se levanta (`standup`).
  - Casillas: `rdblock` (`01:aef5`; vecinas por `af4a`), clase física
    `efb0[tipo] & 3` (0 nada, 1 suelo, 2 bloque, 3) y objeto `e170`;
    `cmpspace` `ae78`, `cmpwall` `aee1`, `getunderft` `b321`,
    `getinfront` `b32d`, `getbehind` `b35e`, `getdist` `b433`.
  - Secuencias: `stepfall` 7, `stepfall2` 0x13, `jumpfall` 0x12,
    `rjumpfall` 0x15, `fightfall` 0x51, `patchfall` 0x68, `softland` 0x11,
    `medland` 0x14, `hardland` 0x16, `landengarde` 0x3f, `standup` 0x31,
    `crawl` 0x4f.
  - Mando: `$0551` JSTKX, `$0552` JSTKY, `$0511`-`$0515` pulsaciones
    nuevas (adelante, atrás, arriba, abajo, botón), `$0572` botón.
  - Dibujo (`01:b0f1` + `01:bfac`): tabla de cuadros `02:8000` (6 bytes:
    imagen, espada, dx, dy, banderas, x de espada, igual que DOS); juego de
    imágenes y primer dibujo (`01:beff`); x = `00:83ab[x de Apple]`
    (unos 1,71 puntos por unidad), mirando a la derecha 15 menos y del
    revés; y = y + dy − alto + 8; paleta de muñecos 0 = recurso 0x44
    fila 0 (`00:f3c3`).
  - Mando (`01:bb3a`): la cruceta de `$027f` a `$0570`/`$0571`; los
    botones A, B, X, Y, L, R (máscaras `00:a9f9`) con sus acciones
    (`$0e1d`, por defecto `51 62 4a 81 06 06`, `00:aa0a`) a `$0553`.
    `01:ba47` los convierte en el joystick y el botón de Apple II según lo
    que hace (`01:bb11`): 0x10 agarrar/acción, 0x20 saltar (de pie: salto
    hacia delante), 0x04 agacharse, 0x01/0x02 con la espada. `01:e890`:
    pulsaciones nuevas (`clrF`... = −1 nueva, 1 usada, 0 suelta); `01:e908`
    pone "adelante" hacia donde mira.
  - `GENCTRL` (`01:a101`): de pie `a2ff` (arriba `a3be`, abajo `a3fd`),
    girando `a4be`, arrancando `a4a2`, `a4b0`, corriendo `a4d3`, colgado
    `a518`, agachado `a47c`; `DoStartrun` `a71f`, `DoStepfwd` `a8e0`,
    `DoJumpup` `a7c7`, `DoJumpedge` `a829`, `DoJumphigh` `a90d`,
    `DoRunjump` `a860`, `DoTurn` `a74e`, `DoCrouch` `a796`, `TryPickup`
    `a5cc`; `getbarrdist` `9b92`; `checkledge` `b643`; `fallon` `aaab`.
  - Choques (`COLL` de Apple II): `CHECKBARR` `96e2` (tablas `$05a5`-`$0626`
    de este turno, el anterior, la fila de abajo y la de arriba),
    `COLLISIONS` `9875`, `collide` `98f9`, `CHECKGATE` `9aef`; bordes del
    muñeco `getedges` `b4c7` (tamaño del dibujo, `$04ef`-`$04fa`).
  - Cambio de habitación: `cutcheck` `01:8122` (`checkcut` `81c4`, mover
    `8472`), y `01:f664` dibuja la nueva; la consola tarda 11 cuadros más
    en ese turno.
  - Objetos (`7f:e170`): 0x02 suelo que se cae, 0x04 botón, 0x05 botón que
    cierra, 0x06 reja (modificador: altura), 0x07 puerta de salida, 0x08
    espejo, 0x0a espada, 0x0e pinchos, 0x10 cuchillas, 0x12-0x16, 0x1a,
    0x1c pociones, 0x18 pared de cara, 0x23 otra salida.
  - Comprobado: con las pulsaciones de una grabación de Mesen (correr,
    caer a la habitación de abajo, aterrizar, girarse, correr, frenar,
    saltar hacia arriba), el príncipe, sus bordes y las tablas de choques
    iguales a Mesen en todos los turnos (salvo el tamaño del dibujo en el
    turno tras cambiar de habitación, que Mesen aún tiene del anterior).
- Objetos dibujados en la capa del medio (`00:c57e`): pieza de la izquierda,
  su objeto, la pieza propia encima (con su máscara) y su objeto. La imagen
  de cada objeto según su estado (`00:e4c1`, base `00:e6f0`, sus partes por
  `00:e822`); las rejas con su propio dibujo (0x45) recortado por arriba
  según lo abiertas que estén (`00:e8bf`). Los dibujos de objetos (`00:9949`,
  direcciones en `0f:8ea3`) van por columnas comprimidas (`00:ed2c`: filas
  con máscara y dos palabras, o filas vacías). `$057e`: el grupo de dibujos
  del nivel (`01:ed08`).
- Objetos que se mueven (`MOVER`, `playObjects.cpp`): lista en `$04d2`
  (sitio `$0697`, habitación `$06b7`, estado `$06d7`; `01:dcfa` añade,
  `01:d4e4` mueve). Rejas `d93a` (estados 0-2 suben, 3-8 caen, tablas
  `d214`/`d21d`), puerta de salida `d9b5`, botones `d918` (tiempo en
  `7f:f2a4`), enlaces de botones `d2d4` (`7f:f1a4`: sitio, habitación, último),
  suelos que tiemblan y caen `d70f` y su caída (lista `$0535`, `d58b`),
  pinchos `d77c` (los saca `01:b6ec`), cuchillas `d8b5`, dientes `d7e0`. La
  reja por la que entra el príncipe se cierra al empezar (`01:eeb2`). Al
  entrar en una habitación se ponen en marcha espada y pociones (`01:e22c`)
  y las cuchillas de su fila (`01:e1d7`). Cambiar un sitio: `01:bc60` tipo,
  `01:bcc2` objeto, `01:bd19` modificador (también en la ventana de sitios,
  `00:88db` dice dónde). Comprobado: la reja de la primera habitación baja
  como en Mesen (b8, 7c, 2c, 0 cada turno); en la consola el dibujo va 2
  turnos por detrás.
- Espada y pociones son sprites (`00:d159`): posición por sitio `00:889f`
  (x) y `00:88bd` (y); paletas de sprites del nivel (`00:f3c3`): 0 el
  príncipe, 1 fila 0x16, 2 fila 0x17, 3 fila 0x18 (pociones), 4 fila 2.
- Llamas de las antorchas (`00:cf7d` al dibujar la habitación, `01:c330`
  cada cuadro): hasta 8, dos sprites de 8x8 (fichas 0x1a0-0x1b7, dibujo
  0x43f); posición por tipo de antorcha y nivel (`01:c4f4`).
- La vida (`playLife.cpp`): fuerza `$0508`, máxima `$050a`, cambio del
  turno `$0509` (lo aplica `01:f865`); la de cada nivel en `$051d`. Coger
  (`01:a5cc`, `a605`): primero se agacha, luego coge; `01:e37f` lo quita.
  Efectos (`f3` de las secuencias, `01:cfdd`): espada, curar, vida más,
  flotar, voltear la pantalla, veneno. Muerto (`01:f33b`): cualquier botón
  vuelve a empezar el nivel (`$0579` = ff); `f1` de la secuencia de la
  escalera pide el siguiente (`$0544`). Barra de vida: `00:d0cc` en la fila
  26 de la capa del medio (fichas 0x2fc-0x2ff del recurso 0x46, paleta 7).

- Trampas que matan (`playKills.cpp`), en el turno del príncipe tras
  `checkspikes` (como en Apple II): `checkimpale` `01:9f4e` (pinchos al
  correr o saltar sobre ellos, `b69b`; la trampa 0x20 que atrapa `9f98`; la
  0x1e de al lado `a00c`), `checkslice` `9d70` (mandíbulas 0x0c/0x0d cerradas
  `9dc1`, aplastador 0x10 `9e00`, trampa 0x19 `9e4d` que lo sujeta: `f0da`),
  `shakeloose` `f7fd` (un aterrizaje hace temblar los suelos sueltos). El
  aterrizaje (`01:a9e0`): caer sobre pinchos fuera mata; caída media quita
  1 de vida, larga mata.
- El turno completo (`01:efb3`): `d538` suelos que caen, `d4e4` objetos,
  `cda6`, `cc61`, el príncipe (`f033`, salvo con canción corta de tipo 3 o
  5), el rival (`f12d`, DoShad: `b5d1` cargar, `a0d5` ShadCtrl, sus
  movimientos y choques `9c7c`, `b589` guardar), `f17f` (niveles 0x0c y
  0x14), `02:ad21`, `02:c4a8`, `93b4`, `94a5`, `f907`, `f865` la vida,
  `8122` cambio de habitación, `f664`, `859b`, `e9be`, `e30c`; sin tiempo
  (`$0527`/`$0529`), `f3d2`. Los guardias de cada habitación: tablas del
  nivel en `7f:f114` (sitio; 0x1e o más: ninguno), `f12c` (tipo − 2; bit 7
  mira a la izquierda), `f15c` (x), `f174`/`f18c` (secuencia), puestos por
  `01:877a` (tipo → CharID en `01:8a23`).

- El rival (`playGuards.cpp`): `Shad` en `$0477`; mientras uno se mueve, el
  otro se copia en `$0487` (`Op`: `b5ad`/`b5bf` el príncipe, `b5d1`/`b5e3`
  el rival). Al empezar el nivel `01:e16c` pone la x de cada guardia por su
  columna (+ 0x0e). Al cambiar de habitación (`f664` → `863b` → `877a`) el
  guardia de la nueva (o de la vecina cerca del borde, `8842`/`891e`) pasa a
  ser el rival: tipo − 2 → ID (`8a23`), secuencia (`8a72`: 0x4d en guardia),
  destreza `$0519` = tipo (0x13 o más: 8), fuerza `01:80a7[destreza]`. Su
  paleta: `00:f47e`, fila `00:f5a0[tipo]` del recurso 0x44 en una paleta
  libre (`$0267`). Si el príncipe sale, el rival lo sigue (`92ea`) o se
  guarda en las tablas del nivel (`9334`), según `813f`. Delante o detrás:
  `f4d9` (el de detrás con profundidad 3, el otro 1).
- Peleas (`playFight.cpp`): `ShadCtrl` `a0d5` → `GuardProg` `8b57` (guardia
  normal `8ff8`: alerta, `904a` con la espada, `91b3` a su alcance, `920a`
  parar, `9232` golpear, `91f4` avanzar) que pulsa su «mando» (`925f`-`92c0`)
  y luego el control común `GENCTRL` (`a101`: muerto `a106`, con espada
  `a1de` FightCtrl, sin ella `a2de`). Probabilidades por destreza en
  `01:8022` (golpear), `8035` (volver a golpear), `8048` (parar), `805b`
  (parar mejor), `806e` (avanzar), `8081` (espera tras recibir). Distancia
  `b3be`. Golpes que llegan `93b4`/`93d4` (acción 0x63), heridas `94a5`/`ce0d`
  (sonido por tipo `ced1`), alerta `cc61` (`$050e`: 2 pueden luchar, 1 algo
  en medio), `firstguard` `cc10`, choques del guardia `9c7c`, trampas del
  guardia `9e89`. La espada es un sprite aparte (`c0b8`, `c26d`: la mano de
  cada dibujo en `01:b847`, la espada de cada cuadro en `01:b7b1`). Mientras
  el príncipe lucha, cada turno dura 5 cuadros (`01:be6c`).
- Personajes especiales (`playSpecials.cpp`): `GuardProg` `8b57` reparte
  por ID: 0 el guardia normal; 7 el esqueleto (`8ad0`, `8d16`); 9 el guardia
  quieto (`8b2d`, canción 0x19); 0x0a la sombra (canción 0x21 una vez,
  `$0510`). La sombra repite pulsaciones grabadas (`94e1`: órdenes 0-0x0b, ff
  termina) en los niveles 4, 6, 8 y 12 (`8bed`, con la unión al príncipe por
  `$051b`). El guardia que cae (`8fbf`), las escenas de Jaffar y del gordo
  (`8e39`: niveles 0x0c, 0x0e, 0x13), el temblor de los suelos (`e3ac`). Al
  entrar en una habitación `863b` pone el guardia de cada nivel (casos de
  los niveles 6, 8, 0x0e, 0x13, 0x14). Un tercer personaje en `$04a3-$04b2`
  (cara `$04a6`, 7f ninguno; `b595` cargar, `b5a1` guardar) se mueve en el
  nivel 13, habitación 0x10 (`01:f17f`), y se dibuja sin espada (`f5e6`)
  con su paleta (`00:f5e4`, `$026b`). La sombra es transparente: `00:f4d9`
  suma los sprites al fondo (`212d` 07, `2131` 10) en el nivel 5 habitación
  0x0f y con guardia de tipo 6; el nivel 20 habitación 6, a su manera.
- Heridas: el destello (`01:c3c5`), cuatro sprites de 16x16 (dibujos
  0x1a8-0x1ae) alrededor del centro del cuerpo, si `$0509` (príncipe) o
  `$050c` (rival) tiene el bit 7.
- Suelos que caen (`00:bddc`): cada uno (`$0707` y, `$0757` sitio: fila 0,
  0x0a o 0x14 más columna; |0x40 mientras cae) se dibuja dentro de las
  casillas fabricadas de su sitio (`00:ebcc`, imagen 1 de objetos), y las
  tocadas se rehacen dos cuadros (`$065b`).
- Tiempo (`playTimer.cpp`): `$052d` cuenta 425 por minuto (120 minutos,
  0xc738) cada dos turnos (`$052f`); `$0528` señala los avisos (`01:ea11`:
  cada 5 minutos, luego cada minuto en los últimos 4). Letreros (`f61a`):
  `$0533` tipo (1 nivel, 2 continuar, 3 tiempo), `$0518` turnos que dura;
  `$0547` pide uno (2 tiempo, 3 botón Select, 4 Jaffar muerto). El cuadro
  se escribe en una copia del mapa de la capa 3 (`7e:f800` desde `7e:e000`)
  y se manda a la memoria de vídeo `7c00` mientras `$02ba` > 0 (`c5f5`). La
  fuente (recurso 0, en `5000`) la carga el menú en el ROM.
- Letreros: la fuente que deja el menú es el recurso 0 tal cual (el
  segundo plano lleno), así que el fondo de las letras es el color 2 de la
  paleta 7 de BG3 (0x2000, azul oscuro); la historia la carga sin fondo
  (`00:9b6c`, los dos planos iguales). Comprobado con Mesen (cuadro 2130).
- Destello (`01:cbd0`/`cbea`, `00:a4c9`): mientras `$04c3` cuenta, o si el
  príncipe recibe un golpe (`$0509` bit 7, rojo), un cuadro de cada turno
  es de un solo color (`212c` = 08 y el color 0 de `02:abac[($04c4 >> 3) &
  0x0e]`); luego `212c` = 1f y color 0 negro.
- Temblor (`00:a477`, `$021e` cuadros, `$0215` bit 3): el desplazamiento
  vertical de BG1-3 alterna entre 0 y -1 cada 2 cuadros.
- El esqueleto que se levanta (`01:cda6`): el rival de ID 4 tumbado (postura
  0xb9) se levanta (secuencia 0x58); en el nivel 3 cuando el príncipe está
  en la columna 2 o 3 (en la habitación 0x0d, solo con la salida abierta).
- Nivel 19, habitación 7 (`02:ad21`): guardias en oleadas (`$09ee` 1-6, tipos
  en `02:af09`), cada uno cae por una trampilla del techo (`$09ef`, dibujada
  en el mapa de delante con bloques de `7e:b000`, `02:af17`) tras un destello;
  el siguiente 0x18 turnos después de morir el anterior. Si el príncipe cae
  por debajo, vuelve a caer desde arriba (`02:aec4`). Comprobado en Mesen que
  al meter al príncipe a la fuerza en la sala del esqueleto del nivel 17
  (cambiando `$0472`/`$04e2`) se queda en guardia y quieto, igual que aquí.
- Efectos (`playEffects.cpp`): `02:c3c3`/`c4a8`/`c5bb`, una lista (`$0dbb`)
  con dibujo, x de 16 bits, y y pasos: en el nivel 20, habitación 6, una
  estrella fugaz (dibujos 0x471-0x472, paleta `$0270` fila 0x1a); en el 21,
  16 chispas alrededor del príncipe al tocar la trampa de acción 0x60
  (dibujos 0x31c-0x323). Nivel 17: piedras que caen cuando el esqueleto
  golpea el suelo (`02:bed6`/`be27`, hasta 8, dibujos 0x429+, paleta
  `$026e` fila 0x19), con temblor de 0x10 cuadros.
- Escenas de la princesa entre niveles (`01:f79e` → `02:c821`, no hechas):
  al llegar a los niveles 2 (escena 1, o 9 si se acabó el tiempo), 4 (2),
  7 y 9 (3), 13 (8), 14 (4), 16 y 20 (5).
- **Motor de escenas** (`02:c821`, A = escena en `$0a84`): `02:d0cc`
  prepara la pantalla (dibujos 0x47 y 0x48 con `00:b52b` y `02:d131`, paleta
  `00:f69c`; la escena 0 con mezcla de colores: `212c` 04, `212d` 13, `2130`
  02, `2131` 24), `02:cce5` la música (0x11, o 0x20 en la escena 6; la 0 sin
  ella) y los personajes vacíos; luego el guion de la tabla `02:c92d`: 0
  `cc0e` (la del principio), 1 y 3 `cbf8`, 2 `cbe2`, 4 `cac6`, 5 `cbb3`, 6
  `cb4d` (fin de partida: «GAME OVER»), 7 `caf1`, 8 `ca91`, 9 `cba4`. Los
  guiones: `c961`/`c96c`/`c977` secuencia al rival/príncipe/tercero (A),
  `cd5e` esperar A turnos, `cd51`/`cd55` esperar X turnos (con `cd55` sin
  mover a nadie), `c982`-`ca47` colocar personajes (x `$0458`, y `$0459`,
  ID `$0464`, cara `$045a`, secuencia `c91b`), `ca83`/`ca88` el reloj de
  arena (`$0628` su estado, `$0629` visible; `ca83` también la arena que
  cae, `$0a76`). `cead`: el estado por los minutos que quedan (`$0527`, en
  decimal: menos de 6 → 7, de 16 → 6, de 36 → 5, de 76 → 4, si no 3).
  `cd51` deja Y como lo dejó el turno anterior: medido en Mesen, 0xe0, es
  decir, sin mover a nadie (como `cd55`). Personajes: 5 la princesa, 6
  Jaffar (en la escena 0), 0x18 el ratón (su juego de dibujos ff → el
  0x435), 0 el príncipe.
  Cada turno (`cd61`): `cf25` (cuadros por turno, `$0534`), espera, `c90b`,
  `01:e927`, mover a los tres (`cdae`/`cdc1`/`cdd4`: `01:9582` animchar; si
  sale de 0x10-0xef, secuencia 0x9c), destello, dibujar (`cd9d` → `ce06`:
  paletas `$0267` (o `$0266` con ID 0 o 0xc9), `$0265`, `$026b`; `01:ae3a`,
  `ce87`; luego `cecb` x4, `cede`, `cf12`; `cfb0` si `$0629`).
  Lo que falta saber: la ROM tarda 24 cuadros en preparar la habitación
  (pantalla negra) antes del primer turno (medido en Mesen, escena 0).
  Botones: Start pausa (no en las escenas 0, 6 y 7) hasta Start o Select;
  cualquier otro termina la escena (no la 7; la 6 solo cuando acaba su
  canción, `$2143`), y en la escena 0 termina la historia y empieza el
  juego. Al final (`c844`, no en la 0) la canción se apaga y la pantalla
  va a negro (un paso cada 3 cuadros); luego el nivel.
  Qué escena (`01:f79e`): antes del nivel 2 la 1 (la 9 si el tiempo se
  acabó), del 4 la 2, del 7 y del 9 la 3, del 13 la 8, del 14 la 4, del 16
  la 5, del 20 la 5 (si Jaffar vive). La 5 con poco tiempo (estado 7) la
  princesa llora; si no, es la 1.
  Después de la escena 0, la historia (`03:93bc`): las letras negras, la
  habitación oscurecida de 64/64 a 40/64 (`03:944c` → `03:945e`, filas de
  colores con `03:ab17`/`03:a9e1`: cada componente × nivel / 64, un paso
  cada 2 cuadros), y tres páginas (`03:94ab`, `9510`, `958d`) que aparecen
  (`03:9c83`) y se van (`03:9c95`, la última no) como las del cielo; luego
  a negro (`03:a2f4`) y la demostración (`03:8056`).
- **Nivel 0x14, el salón del trono** (Jaffar): juego de gráficos 8
  (`00:b6ee`), dibujado con casillas como los demás; su salida en
  `7f:f110` es ff. Muchas rutinas lo tratan aparte (`01:863b`, `01:a21c`,
  `01:ccbd`, `01:e199`, `01:e325`, `01:ee1a`, `01:ee3b`, `01:f3c1`,
  `01:fa0f`, `02:936a`, `02:b431`, `02:d851`, `00:f45d`).
- **Comienzos especiales** (`01:df0b`, antes de `01:e01b` startkid): con
  el punto de control (`$0627`) los niveles 3, 6, 9, 16, 18 y 19 empiezan
  en otro sitio (`7f:f110-f112` cambiados: 0x0a/0x09/0, 0x10/0x14/ff,
  0x0f/0x13/0, 0x16/0x13/0, 8/0x1c/ff, 9/0x10/ff); el nivel 20 con Jaffar
  muerto, en la habitación 4, piso 1 (y `01:ed00`), sin startkid; el 0x14,
  piso 2 (y `01:ed01`) en la habitación 0, sin startkid (el resto del
  príncipe, como venía). startkid (`01:e054`): secuencia 0x54 desde el
  punto de control en los niveles 3, 6, 9 y 16 y siempre en el 17; 7 en el
  10; si no, 5 (darse la vuelta).
- **Al salir de una habitación** (cutcheck, `01:81c4`): por la izquierda
  (`01:8286`): `82d4` sale del nivel al siguiente (`01:9efa`: canción 0x1c
  y `$0544` = nivel + 1) en el 15 hab. 0x12, el 16 hab. 0x15, el 17 hab. 3
  y el 20 hab. 4; en el 19 hab. 6 lo devuelve dentro (secuencia 0x54,
  `02:ad0b`, canción 0x1e); `8452` (nivel 5 hab. 0x13, la segunda vez,
  canción 0x19); `836d` punto de control (`01:83bd`: `$0627` = 1 y se
  guardan fuerza y tiempo) en el 3 hab. 4, 9 hab. 0x13, 16 hab. 0x11, 18
  hab. 4, 19 hab. 0x0a; `842c` (nivel 20 hab. 2, Jaffar vivo y con tiempo:
  canción 0x1e); `83ee` (nivel 15 hab. 0x17, la primera vez: se queda de
  pie y se abre una reja, `01:dcfa`). Por la derecha (`829b`): punto de
  control en el 6 hab. 0x0f. Hacia abajo (`8349`): el 9 hab. 0x0b sale al
  siguiente nivel; el 19 hab. 7 no deja caer. Sin salida pero con `$04b4`
  (`01:826b`): 3 → `01:856d` (a la hab. 0x11, columna 1, piso 1); 2 →
  `01:8519` (las puertas de paso: ver abajo).
- **Tablas de cuadros por personaje** (`01:b1cf`, después de la del
  príncipe en `01:b243`): 02:8000 el príncipe; la princesa y Jaffar (IDs 5
  y 6) `02:870e`; ID 7 `890c`; 8 `8b22`; el ratón 0x18 `8ae0`; 0x64 `8e0a`;
  0xc8 `9074`; 0xc9 `9134`; los guardias (IDs 1-4 y otros) usan
  `02:85a0` para sus cuadros 0x96-0xbd (menos 0x95), y los suyos 0x66-0x6a
  son los 0xac-0xb0; el ID 9 siempre `85a0`.
- Pausa (`01:be95`, al empezar cada turno, no en la demostración): Start
  pausa (`00:f919`, sonido) hasta Start o Select (`00:f93e`). Select solo
  abre `00:8f0a`; Start+Select, los menús de `02:e840`/`02:e51d`.
- Perder: muerto y sin pulsar mientras sale «Press button to continue»
  (`$0518` llega a 1), o el tiempo acabado: `$0579` = fe, se sale de los
  niveles y el bucle de `00:8042` lleva a la pantalla de fin y el menú
  (`03:9bf0`).

## Menús y ventanas (`00:8a03`-`00:8de4`)

Todas las ventanas se dibujan en el mapa de BG3 (`7e:e000`, copia en
`7e:f800` para cerrarlas) y se mandan a vídeo (`0x7c00`; con los ajustes 2 y
4, `0x5800`). Abrir (`00:8a4b`, o `8a76` guardando antes): x, y, ancho, alto
detrás de la llamada; marco de estilo 0 (`3e18`...) o de menú si `$0210` =
ff (`3eb0`...); con la pantalla boca abajo (`$04db`), y = 0x1a − y − alto.
Texto (`00:8cb4`): 0 fin; 1 x y lugar dentro de la ventana; 2 y 3 cambian
entre las letras a0-bf y c0-df; 0x0d línea nueva; lo demás, una letra (su
código es la casilla). Teclas (`00:92d7`): derecha 1, izquierda 2, abajo 3,
arriba 4, Start 5, Select 6, Y 7, B 8, A 9, X 0x0a, L 0x0b, R 0x0c.

- **Pantalla del menú** (`03:9bf0`): borra vídeo y sprites (`00:9b4e`),
  ajuste 1, letras de las ventanas, dibujo 8 (el balcón), fila de paleta 0x0c
  en la 4, canción 0x10, fundido, menú del título (`00:9148`: GAME START,
  CONTINUE, TRAINING = nivel 0x16, BEST TIME, OPTION), fundido y el nivel
  (`01:ed23`; fd = el de la contraseña, `02:d7e5`).
- **Select en el nivel** (`00:8f0a`): STATUS con el nivel (entrenamiento:
  su número) y el tiempo (`02:e309`), y el menú BEST TIME, PASSWORD
  (entrenamiento: «TRAINING MODE !!»), GAME END (`$0579` = fe), OPTION.
- **Contraseña**: 7 letras de `02:dc38` («BTL3GY7Q9CVM4HZ8R+DWN5J12S!FXP6K»);
  guardan el nivel (≤ 19), la fuerza (≤ 15) y el tiempo al empezar el nivel
  (`$054e`-`f`), bit a bit en 7 valores de 5 bits, con una suma y un resto
  de comprobación (`02:d894` la hace, `02:da5d` la lee). La de fábrica,
  «BRNGBB9», es el nivel 1. La palabra «SPCCMD!» (`02:d497`) activa
  `$106f` (modo de pruebas).
- **Fin de nivel** (`01:fa04`): ventana con CLEAR TIME y la contraseña del
  nivel siguiente (con la fuerza de ahora), guardada en `$10be`; antes de
  los niveles 2-20. Después, fundido con mosaico (`01:9f09`: brillo y
  bloques que crecen 1 cada 3 cuadros), el mejor tiempo (`02:d836`, en
  `$107e` + 2·nivel) y `01:f769`.
- **Opciones** (`02:ddfd`): la acción de cada botón (A, B, X, Y, L, R) y su
  uso en la pelea, sonido estéreo o mono (`$106e`, orden 0x14 al chip),
  repetir (`$0e23`), OK guarda en `$1076`, CANCEL, INITIALIZE.
- **Memoria guardada al encender** (`02:dd91`): si `$10be` tiene una
  contraseña buena, los botones vuelven de `$1076`; si no, se borra todo y
  se pone «BRNGBB9». Nosotros guardamos esa memoria (`$0e1d`-`$0e24` y
  `$106e`-`$10c8`) en `UserData\pop1snes\memory.bin`.
- **Prueba de sonido** (`02:e840`): Start+Select en la pausa sin modo de
  pruebas; lista de 25 canciones de 10 en 10.
- **Modo de pruebas**: la contraseña «SPCCMD!» pone `$106f` = 1. En la pausa
  (`01:beb5` pone `$4c` = 0), cada cuadro `02:e4c7` espera estas pulsaciones
  nuevas (`$0280`) por orden, de la tabla `02:e50b`: B, Y, arriba, abajo,
  izquierda, derecha, L, R (cualquier otra vuelve a empezar); al completarla
  suena el efecto 0x14 y `$106f` = 2. Con 2, Start+Select en la pausa abre
  `02:e51d` (ventana 4, 4, 0x12×5): LEVEL SELECT (`02:e642`: lista como la
  de sonido, « LEVEL nn» de `02:e768`, niveles 1-20; elegir pone `$0544` y
  `$0579` = 0x80, que termina el nivel como una salida: ventana de fin,
  fundido y el elegido), SOUND SELECT (`02:e840`) y BOOST METER (`02:e56c`:
  `$050a` + 1 hasta 15, `$0508` = `$050a`, `$0509` = 0). Además el botón
  con la acción 0x08 de las opciones (solo se ofrece con el modo de
  pruebas) mata al rival: `02:e4a1` (`01:e92a`) pone `$050c` = −`$050b`.

## La demostración (`03:8056`)

Tras la historia: canciones paradas, espera, `$0a75`-`$0b74` a 0, nivel
0x15 (con `$0456` = 0). En ese nivel el mando lo lleva `01:e3e3`: pares
(direcciones y botón, turnos) de `01:e49b` (bits 1/2 x, 4/8 y, 0x10/0x20
botón; ff acaba: `$0579` = fe). Un botón la corta (`01:f3fe`: `$0579` = fc,
pantalla negra, menú). Al acabar sola: espera y otra vez desde el título
(`03:802d`, sin el logo de Konami).

## Puertas (`00:c09d`, `00:e928`)

Cada puerta (objeto 7 o 0x24) llega a cuatro casillas: la suya (bandera 2),
la de la derecha (0x42) y las dos de encima (0x82, 0xc2); cada reja (6), a
la de arriba a la derecha (0xc1). Al montar una casilla, tras la pieza de
la izquierda, se dibuja la puerta (dibujo 7 + `$0580`), subida modificador/4
puntos (como mucho 0x38): sus primeras 0x10 filas en la casilla de encima.

## Cambiar de habitación hacia arriba (`01:82a5`)

Sube si la fila del príncipe menos 1 es negativa: fila 0 o −1 (al trepar
por encima del techo).

## Puertas de paso (objeto 0x23, nivel 15)

Arriba de pie (`01:a3be`) mira, una tras otra, la casilla bajo los pies
(`01:b321`), la de detrás (`b35e`) y la de delante (`b32d`); cada consulta
deja su columna en `$04cd`, y la primera que es una puerta (7) o puerta de
paso (0x23) decide. Con 0x23 (`01:a95a`): x = columna + 3, mirando a la
derecha, secuencia 0x8b; esa secuencia pide `$04b4` = 2 (efecto `f3`), y
al no tener salida (`01:826b`) va a `01:8519`: el modificador de la casilla
de delante en la ventana de casillas (`7f:e093` + fila·16 + columna + 1),
y `00:ee57` busca en el nivel la primera casilla con objeto 0x23 y ese
modificador que no sea la suya (habitaciones 0-23, casillas 0-29); allí
aparece: fila y columna (`01:b6df`), x = columna + 7, y del suelo,
mirando a la derecha, secuencia 0x8c. Las parejas del nivel 15 (habitación
desde 0, casilla, modificador): (3, 25, 1)-(6, 12, 1), (4, 13, 6)-(14, 16, 6), (6, 16,
2)-(11, 15, 2), (9, 20, 3)-(13, 12, 3), (9, 26, 5)-(21, 26, 5), (10, 22,
4)-(13, 15, 4), (14, 12, 7)-(19, 16, 7).

## Cambiar de habitación: el cuadro en negro

Al dibujar la habitación nueva (`01:f699`): pantalla apagada (`00:b60b`),
dibujo, lugares del fondo animado, `$020c` = 0 (brillo 0) y pantalla
encendida. El brillo vuelve a 0x0f al principio del turno siguiente
(`01:be62`, tras esperar a que se vacíe la cola de copias `$0800`): la
habitación aparece negra hasta entonces.

## Ventanas de la consola en los niveles (`00:cf3c`)

Al acabar de dibujar una habitación (`00:b655`) se ponen las ventanas por
líneas: qué capas usan cada ventana de la tabla `00:839e`, y la ventana 1 de
`00:838c` si `$0568` = fe (o `00:837f`): son los lados negros de 8 puntos.
El final usa además la ventana 2 para cerrar cada nivel del viaje.

## El fondo que se mueve (`02:b6b6`, `02:b773`)

`02:b6b6` hace la lista de 40 lugares (los 10 de abajo de la habitación de
encima y los 30 de la habitación) con su clase (`kKindClass` de su fila de
fondo >> 2) en `$0a13` y un contador en `$0a43` (al azar & 0x0f en las
clases al azar). `02:b773`, cada turno, cuenta (`02:b8b3`) y elige el bloque
(tabla `02:ba9f`; las clases sin entrada, c − 0x36); copia el bloque
`7e:8000` + bloque·0x30 al mapa (lugares 0-9 solo su fila de abajo) y pone
`$02ba` = 1 para mandarlo.

## El espejo del nivel 4

La pared 0x08 (`01:9a74`) deja pasar al príncipe en el nivel 4 hab. 0x0f
fila 0, lugar 5, en las posiciones 0x27-0x2b y con el bit 7 de
`CharFace` (`$045a`): pone el
modificador 0x7f y `$0521` = ff. `01:d147`: con `$0521` = ff, el reflejo
(`01:d114`) pasa a ser la sombra (ID 1, guardia 5, efecto 0x16, fuerzas
iguales). `01:d0db` dibuja el reflejo cuando el príncipe está sobre el
espejo.

## El final (`03:aba8`)

Tras el último nivel con Jaffar muerto (`01:f3d3`: escena 7, la princesa)
llega `03:aba8`: `03:abc1` (pantalla apagada, `$0456` = ff: sin botones ni
sonidos de los niveles) y tres partes; después `00:804c` con `$04b5`
vuelve a `00:8042`, el principio entero con el logo de Konami.

1. **El palacio** (`03:abcf`): ajuste de pantalla 5, dibujos 0x0a-0x0c,
   canción 0x12; el texto final (`03:bd36`) sube un punto cada 8 cuadros
   (`03:accf`), y los dibujos se funden uno en otro (`03:ad6d`, paletas 4 y 5
   por la mitad, `03:aec5`). Al acabar, a negro (`03:a2f4`).
2. **El viaje** (`03:af64`): diez niveles jugados solos (`$0456` = ff, con
   sus propios comienzos), cada uno cerrado con una forma de ventana 2 por
   líneas (círculo `03:b027` hecho por octavos `02:c6aa`, cuadrado `b0a2`,
   rombo `b166`, hexágono `b23f`; los polígonos con senos de `00:982a`) que
   se achica (tamaño − (tamaño + 31)/32 desde 0xe0), en los niveles 1, 3,
   5, 6, 9, 11, 13, 15, 18 y 20; al final, a negro despacio (`03:afdc`).
3. **Los nombres** (`03:b3d5`): pantalla apagada, BG3 en blanco, ajuste 1,
   dibujos 0x0d (la puesta de sol, detrás) y 0x0e (su luz, delante) con
   `02:d131`, las letras grandes (recurso 0x4a con `00:aa9d`), paletas
   (`a8fa`: 4 y 8 de la fila 0x11, 0 de la 0x12), mezcla de colores (BG1
   sumado), HDMA 7 al desplazamiento de BG1 (tabla de `00:0288`: dos tramos
   de 112 líneas de `00:8073`; luego `00:8175` + ((`$02`/2) & 0x1e), la onda
   del sol) y la canción 0x14. Cada pasada (`03:b461`): 6 pasos (`03:b4ab`
   y `03:b663`) y un cuadro. `b4ab`: el elefante cambia de dibujo cada 6
   pasos (0x479-0x480, saltitos de `03:b852`/`b85a`); los nombres suben un
   punto cada 3 pasos; cada 8 puntos se escribe la línea siguiente
   (`03:b4fe`, texto de `03:b862`: 1 letras pequeñas `0x2100` + letra, 2 y
   3 letras grandes de 2 y 3 filas, tablas `03:bc25`/`bcaa`, 0x0d fin de
   línea, 0 fin) en la fila que entra por abajo. Al acabar los nombres
   (`$0b8e` = ff) el elefante sigue hasta un botón: a negro, la canción se
   apaga, 32 cuadros.

En Mesen (nivel 1 empezado, `$0544` = 0x14 y `$04b5` = 1 en el cuadro
2150): `03:abcf` en el 2850; los nombres en el 11746; acaban en el 21042
(nosotros, 21041). Cada paso de los nombres le lleva a la consola 2
cuadros (una pasada, 13).

## Lo que la consola tarda (no imitado)

Un turno espera a que se vacíe la cola de copias a vídeo (`$0800`, hecha en
la interrupción de cada cuadro `00:a71d` con un tope de 0x1400 bytes por
cuadro, puesto en `00:a373`) y al dibujo de `01:f44a`. Cuando hay mucho que
copiar o dibujar, un turno dura uno o dos cuadros más (en el nivel 13 del
viaje, 6-8 cuadros en vez de 4). No se imita: la lógica es la misma turno a
turno, pero algunos momentos llegan unos cuadros antes (los nombres del
final, unos 215 cuadros antes, en las dos ROM). En el nivel 15 del viaje,
`$0508` vale 9 en vez de 8 durante los turnos 49-95 (en las dos ROM; el
príncipe hace lo mismo).

## El paso con cuidado

No hay un botón propio: es el «botón» del Apple II, que en la ROM es la
acción SPECIAL (0x10; de fábrica en A). Con SPECIAL apretado y una pulsación
hacia delante da un paso (`doStepfwd`); con REPEAT en ON (`$0e23`), mientras
se mantiene, sigue dando pasos. Las acciones que se pueden poner en cada
botón (OPTION, textos de `02:e255`): CROUCH 0x04, SPECIAL 0x10, JUMP FORWARD
0x20, HANG 0x40, TIME 0x80 y, con el modo de pruebas, KILL 0x08; en la pelea,
STRIKE 0x01 o BLOCK 0x02.

En el mando de hoy, los cuatro botones de la cara van por la letra que
llevan (`SDL_GetGamepadButtonLabel`): la A del mando es la A de la consola
(en el de Xbox está abajo; en el de Super Nintendo, a la derecha).

## Nuestro menú de opciones (no es del ROM)

OPTION, en el menú del título y en el de Select, abre nuestra ventana en
lugar de la de la ROM (`02:ddfd`: los botones, estéreo o mono, la
repetición), a petición del usuario. Es una ventana más del sistema de la
ROM (marco, letras, cursor y sonidos de `menus`), con su título arriba y
páginas: OPTION (VIDEO, SOUND), VIDEO (SCREEN ventana o
pantalla completa, CRT FILTER, FILTER OFF/SOFT/SCALE4X/XBRZ, FPS
ORIGINAL/30/60/120), SOUND (MUSIC y EFFECTS de 10 en 10 %) y CONTROLS
(KEYBOARD y PAD). Arriba y abajo eligen, izquierda y derecha (o A)
cambian; B, Start o Select vuelven atrás.

**CONTROLS**: lo que se elige es qué botón de la consola da cada tecla o
botón del mando (como en un emulador); lo que hace cada botón dentro del
juego lo decidía la ventana de la ROM que quitamos. KEYBOARD: los 12
botones de la consola con su tecla. PAD: el dibujo del mando del menú de
DOS (`platform/padPicture`) en los colores de las ventanas (contorno
blanco, dentro azul marino, alrededor transparente), con una línea de cada
botón al de la consola que da; la cruceta y el stick izquierdo, siempre las
direcciones. Al pulsar A en una línea parpadea «??? 3» y la siguiente
tecla (o botón; Esc lo deja como estaba) en 3 s se queda con esa línea: la
que la tenía se queda con la de antes, para no perder ninguna.
Izquierda/derecha eligen el botón de la consola de un botón del mando;
RESTORE vuelve a lo de entrada. Mientras espera, el juego no recibe nada.
Como en el menú de DOS, dentro de OPTION el teclado y el mando funcionan
siempre como al principio, cambie lo que cambie (si no, quien quitaba la A
de todos los botones no podía elegir nada para deshacerlo: le pasó al
usuario), y el ratón elige líneas con un clic en los menús del título y de
Select y en todas las páginas de OPTION (en la del mando, en los textos).
Se guarda en `options.ini` (`keys=` con los scancodes de SDL, `pad=`). La
ventana del mando ocupa todo el ancho y empieza una fila más abajo en los
niveles (la consola tapa allí las 2 primeras filas de puntos); con la
pantalla dada la vuelta, el dibujo también se da la vuelta. La fuente de la
ROM tiene casi todo el ASCII y flechas (`0x14`-`0x17`, usadas para las
direcciones). `--test-control` da teclas o botones en una prueba y
`--test-window` guarda lo que muestra la ventana (con el dibujo).
Cada cambio se aplica y se guarda al momento en
`UserData\pop1snes\options.ini`. Con la traducción española, sus palabras
van en español (sin tildes: las letras de la ROM no las tienen). Los efectos
se separan de la música por el número de su muestra: `02:95ff` manda el de
cada efecto + 0x40, y la música usa números menores; las voces no sirven,
porque la música también usa las 6 y 7 (se vio con `--test-dump`).

**FPS** (mejora propia): el juego mueve a sus personajes una vez por turno
(cada 4 cuadros, 15 por segundo). Con 30, 60 o 120, entre dos imágenes se
vuelve a dibujar la pantalla con los sprites de cada personaje (el
príncipe, su rival, el tercero del nivel 13, el reflejo del espejo)
desplazados desde su sitio de antes hacia el de ahora; lo demás (rejas,
suelos, llamas) queda como está. A lo ancho, cada uno se sigue por el
centro de sus puntos dibujados (la x del juego no sirve: cada postura tiene
su propio desplazamiento y el dibujo retrocedía); a lo alto, por la y del
juego (`CharY`: el punto más bajo del dibujo sube y baja con los pies y lo
hacía temblar). Cada paso nuevo empieza desde donde se veía el dibujo y
dura lo que pasó desde el anterior (un turno tras estar quieto): antes, al
empezar a moverse, el dibujo daba un salto a mitad de camino. Un salto de
más de 48 puntos a lo ancho (otra habitación) o de 40 a lo alto (el último
paso de trepar, que sube la y un piso con el dibujo en su sitio) no se
suaviza. Medido con correr, parar, girarse, agacharse, volver y saltar:
sin la opción 35 tirones de más de 3 puntos; con ella, ninguno. La memoria del juego no cambia: la demo
sale igual (554 de 554). `--test-smooth` guarda las capturas suavizadas y
otra a medio cuadro.

Los dos menús (título y Select) tienen una línea nuestra al final, al
nivel de OPTION, que cierra el juego: LAUNCHER si lo abrió el launcher (que
vuelve a aparecer, ver `platform/launcherLink.h`), QUIT (SALIR en español)
si no. Sus ventanas tienen una fila más; no caben palabras de más de 10
letras.

Un botón durante el arranque (logo, título, historia, demo) lleva a la
pantalla del menú, como en la ROM (`03:a298`). Probamos una mejora propia
que pasaba solo a la escena siguiente (adelantando sin mostrar los cuadros,
con la música al día), pero se quitó a petición: queda como el original.

## Mesen para jugar

En `settings.json` de Mesen el puerto 1 tenía `Type: None` (sin mando): se
puso `SnesController` para que `emu.setInput({a = true}, 0)` llegue al
juego (copia anterior: `settings.json.bak-before-controller`). Con eso:
Start en el título abre el menú (cuadro ~1760), A empieza la partida y el
nivel 1 se ve desde el ~2100.

## Mapa de la ROM (por medir)

Casi todos los bancos parecen comprimidos o empaquetados (entropía ~6,3
bits por byte); hay huecos vacíos en `03:c000`-`ffff`, `1c:9000`-`ffff` y
`1f:f000`-`ffff`.

## La ROM japonesa

Se juega entera con el mismo motor: el programa mira la ROM (`Rom::japan()`)
y, donde algo cambia, usa el dato japonés. Comparada con la americana:

- **Bancos 00-02 (el juego)**: el 96-97 % en el mismo sitio. Lo distinto:
  - **Canciones**: todos los números de canción, uno menos (la americana
    añadió una): `Rom::song()`. La tabla de canciones de cada nivel
    (`02:945c`), el número de canciones (`00:f8a6`: 0x21 en vez de 0x22) y
    la prueba de sonido (`02:e91e`, `02:e871`) se leen de la ROM.
  - **Contraseñas**: otras letras (`02:d497`, `02:d583`, `02:dc38`), otra
    primera contraseña (`02:ddf2`: `AWSEAA4`), y la del modo de pruebas es
    `SPECIAL` (`02:d499`) en vez de `SPCCMD!`. Todo leído de la ROM.
  - `01:f3e5`: el final empieza en `03:ad34` (la americana `03:aba8`).
- **Banco 03 (arranque, título, historia, final)**: el código es casi el
  mismo pero movido, con trozos nuevos. Cada dirección de ese banco que usa
  nuestro código va por pares americana/japonesa (`RomPlace` en `rom.h`,
  `rom().place(...)`). En el final, el código está corrido una cantidad
  fija: +0x18c hasta `03:ad3e`, +0x175 de `03:ad60` a `03:bbdc`, +0x255
  después (comprobado byte a byte).
- **Bancos 04-0e y 1c-1f**: los dibujos y datos, movidos; los recursos van
  por tablas de índices que ya apuntan a su sitio. La tabla de sonido
  (`1d:8000`) está en el mismo sitio en las dos (con su contenido).
- **Bancos 0f-1b**: iguales.

### Las letras japonesas (`03:c0b9`, `03:c277`)

Un dibujo propio (el 15) con todas las letras; cada letra son 2x2 trozos
de 8x8. Se carga con `03:c0b9` (0x380 trozos de 32 bytes a 16) y luego
`03:c1d3` (ajuste 4: mapa en 5800, trozos en 2000), `03:c182` (los demás:
7c00 y 4000, por la cola) o `03:c10a` (lo mismo, enviado en el acto, en el
final). El mapa del dibujo se guarda en `7e:f800` para copiar las letras.
El texto: 2 bytes por letra, buscada en la lista `03:c33c`; un byte menor
de 0x20 es uno solo (0x0d: dos filas abajo). Las páginas empiezan en la
columna 2 con la fila calculada como `03:869c` (las líneas cuentan doble).
En el final, cada línea ocupa dos filas, se limpian las dos con el trozo 0,
sube una línea cada 16 puntos (la americana cada 8) y las líneas terminan
en una palabra 0 (`03:ae87`, texto en `03:bf8b`).

### El logo de Masaya (`03:9cf0`)

En vez del de Konami. Preparación `03:9e57`: ajuste 3, el dibujo 0 (las
estrellas, BG2) y el ancho 1 (el logo, BG1, y otra capa de estrellas,
BG3), paletas con `00:f69c(4)`; las estrellas se mueven solas cada cuadro
(`$021f`: BG2 2 puntos, BG3 6, hacia la izquierda, en la interrupción
`00:a4ff`) y el logo empieza fuera de la pantalla principal (`$021f` bits
4-7, `00:a623`). Un caballo (dibujos 0x455 + n) entra corriendo por la
derecha hasta x = 0x27, se encabrita y el logo sube desde negro en 32 pasos
(`03:9e19`: la fila 6 de la paleta, cada parte menos `0x1f - paso`, a los
colores 16-31). Las fases (`03:9d24`): listas de dibujos en `03:a2d9`,
`03:a2e6`, `03:a2e9`, `03:a2ee` (0xff: otra vuelta; más alto: fin), 4
cuadros por dibujo (6 en la fase 3, 1 en la 4); al final, a negro. Los
dibujos del caballo encabritado de 12 trozos o más tardan un cuadro más
(medido en Mesen). En Mesen: preparación del cuadro 141 al 153, título en
el 959; el nuestro empieza 141 cuadros antes (no imita el encendido) y cada
fase empieza en el mismo cuadro.

### El título y lo que borra el vídeo

El título japonés no carga las letras inglesas (`00:9b6c`). El logo, el
título, los jardines, el salón y la escena de la princesa (`02:d0d4`)
empiezan borrando la memoria de vídeo (`00:9b4e`); faltaba en los nuestros
y en la habitación de la princesa quedaban restos del título en BG3 (en la
americana no se notaba).

### Las dos escenas del calabozo (`03:8a63` y `03:8dcd`)

Solo en la japonesa, después de los jardines. Las dos usan el dibujo ancho
2, el ajuste 4, las letras japonesas y tres paletas de muñecos
(`00:f69c(5)`: filas 0x13-0x15; 0, 0x0b y 0x17).

- `03:8a63`: un guardia (0x4de + n, `03:8d8a`) junto a un preso
  encadenado (0x490 + n, `03:8d40`), dos antorchas (y = 0x52); 256 turnos.
- `03:8dcd`: el príncipe camina a la derecha en su celda (0x485 + n
  volteado, y otro dibujo 0x481 + n detrás); avanza `03:90f9` cada 3
  turnos y la escena acaba cuando sale de la pantalla (`$0b80`, el byte
  alto de su x); con una página de texto (`03:9093`).
- Una lista de órdenes (2 bytes: orden y turnos) va al lado: 0x80 esperar,
  1 escribir la página (la de la primera está vacía), 0xff las letras
  desde negro.
- Cada turno son 2 cuadros (los dibujos son grandes), 3 el de la página;
  40 cuadros de preparación. Medido en Mesen: 4076-4663 y 4663-5115.

### Lo demás

- `$0456` (`03:807b`): la americana pone 0xff durante el arranque y la
  japonesa 0; con 0 cualquier botón en una espera del arranque salta al
  menú. Nuestro programa ya salta con cualquier botón en las dos.
- Menús, contraseña, mejores tiempos, opciones: en inglés en las dos;
  iguales a Mesen.
- Comprobado con Mesen: el arranque entero (logo, título, cielo, jardines,
  calabozo, salón, princesa) cuadro a cuadro; la demostración, igual en sus
  554 cambios; el final (palacio con el texto japonés, viaje, nombres).

## Las traducciones

Nuestras, no del original: español, portugués, francés, alemán y ruso
(`languages/pop1snes-<código>.txt`, elegidas en el launcher o con
`--language`), solo para la ROM americana; la japonesa sigue con sus textos
y el registro lo dice. Ya no se usa el parche de Traducciones Wave.

- Dónde: `core/pop1snes/translation` sustituye el texto donde la ROM
  escribe el suyo: las páginas de la historia, la princesa, el texto del
  final, los títulos de los nombres (en letras pequeñas, con el escape
  `0x10` seguido del código), los letreros (NIVEL, minutos, GAME OVER), los
  menús, la contraseña, los mejores tiempos y nuestras opciones. «THE END»
  (el dibujo del código `0x84`) se escribe con las letras grandes del final
  si el texto es solo A-Z; si no, en pequeñas.
- Las letras: la fuente de 8×8 de la ROM (recurso 0, 2 bits; mayúsculas en
  las filas 0-6, minúsculas de la 2 a la 6). `core/pop1snes/letters` hace
  las que faltan en códigos libres de cada fuente, a partir de la letra de
  la ROM leída de la memoria de vídeo: minúsculas con su tilde en la fila 0;
  **mayúsculas a tamaño entero** y la tilde en la baldosa de arriba
  (`SnesPpu::setMarkAbove`: fila 6 si está libre, si no la 7, pegada). ¿ y ¡
  son ? y ! dados la vuelta; la cedilla, en la fila 7; el cirílico, ß y « »,
  dibujos nuestros al estilo de la ROM. Nunca se copian letras de la ROM al
  programa.
- Códigos libres: en la fuente de las ventanas y de la historia, los que el
  texto inglés no usa; en la de los créditos (recurso `0x4a`, BG3 en
  `0x4000`), 46: `0x01`-`0x1f`, `0x90`, `0xf0`-`0xf5` y `0xf8`-`0xff`
  (comprobados recorriendo el mapa de BG3 durante todos los nombres). Con
  solo 15, el ruso salía mezclado.
- El contorno (opción CONTORNO en Vídeo, encendida de serie): los puntos
  transparentes de BG3 junto a una letra (8 vecinos) se pintan de negro
  (`SnesPpu::outline`, índice 256 de la paleta del dibujo). Esos puntos no
  pasan por la suma de colores: la consola suma la capa de texto a la
  escena, y sumar negro no se veía.
- Comprobado con capturas en los seis idiomas: menús, contraseña, opciones,
  letreros, cielo, jardín, princesa, final y nombres; el cuadro tarda unos
  1,3 ms.
