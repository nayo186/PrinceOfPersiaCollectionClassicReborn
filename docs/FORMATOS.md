# Formatos de los archivos

Lo aprendido de cada formato de los datos del juego. Cada dato dice cómo se
comprobó.

## Prince of Persia 1 (DOS 1.3)

### Archivos `.DAT` (contenedor de recursos)

Todos los `.DAT` del juego son el mismo tipo de contenedor: una lista de
"recursos" numerados (imágenes, niveles, sonidos, paletas...). Todos los
números van en orden *little-endian* (el byte bajo primero, como en el PC).

| Dónde | Tamaño | Qué es |
|---|---|---|
| byte 0 | 4 bytes | Posición de la tabla de recursos dentro del archivo. |
| byte 4 | 2 bytes | Tamaño de la tabla, en bytes. |
| en la tabla | 2 bytes | Número de recursos (N). |
| y luego, N veces | 8 bytes | Cada recurso: número (2 bytes), posición (4 bytes), tamaño (2 bytes). |

En la posición de cada recurso hay **1 byte de suma de control** y después
los datos (tantos bytes como dice su tamaño). La suma de control y todos los
bytes de los datos suman 0xFF (contando solo el último byte de la suma).

**Comprobado** (2026-12-12) con `tools/pop1dat.py` en los 27 `.DAT` de la
versión 1.3: todas las tablas ocupan justo su tamaño y ningún recurso tiene
la suma mal. El formato coincide con el que describe SDLPoP.

Qué hay en cada archivo (números de recurso):

| Archivo | Recursos | Números | Contenido (por confirmar en el ejecutable) |
|---|---|---|---|
| `LEVELS.DAT` | 16 | 2000-2015 | Los niveles (0 a 15), cada uno de 2.305 bytes. |
| `KID.DAT` | 220 | 400-619 | Imágenes del príncipe. |
| `GUARD.DAT`, `FAT.DAT`, `SKEL.DAT`, `SHADOW.DAT`, `VIZIER.DAT` | 29-35 | 750-784 | Imágenes de los enemigos. |
| `GUARD1.DAT`, `GUARD2.DAT` | 1 | 750 | Una paleta (colores de los guardias). |
| `VDUNGEON.DAT`, `VPALACE.DAT` | 218, 238 | 200-1343 | Escenario (mazmorra, palacio) en VGA. |
| `EDUNGEON.DAT`, `EPALACE.DAT`, `CDUNGEON.DAT`, `CPALACE.DAT` | 205-234 | 200-1343 | El mismo escenario para EGA y CGA. |
| `PRINCE.DAT` | 64 | 1-65535 | Imágenes comunes (letras, barra de vida...). |
| `PV.DAT` | 103 | 800-981 | Imágenes de las escenas de la princesa y el visir. |
| `TITLE.DAT` | 12 | 40-55 | Pantallas del título. |
| `DIGISND*.DAT` | 4-20 | 10000-10051 | Sonidos digitalizados (Sound Blaster). |
| `IBM_SND*.DAT` | 13-44 | 10000-10056 | Sonidos del altavoz del PC. |
| `MIDISND*.DAT`, `MT32SND*.DAT` | 6-24 | 10000-10056 | Música MIDI y Roland MT-32. |

### Grupos de imágenes y paletas (comprobado en `PRINCE.EXE`)

Las imágenes van en grupos (SDLPoP los llama "chtab"). El primer recurso del
grupo es su paleta, de 100 bytes, y las imágenes son los recursos siguientes:

| Byte | Tamaño | Qué es |
|---|---|---|
| 0 | 1 | Número de imágenes del grupo. |
| 1 | 2 | Filas de la paleta VGA (sin uso en el archivo: las elige el juego). |
| 3 | 1 | Número de colores (16). |
| 4 | 48 | 16 colores VGA: rojo, verde y azul, de 0 a 63 cada uno. |
| 52 | 16 | CGA: 64 números de 2 bits (los bits altos primero): 4 tablas de 16 colores (columna par, columna impar; filas alternas). |
| 68 | 32 | EGA y Tandy: 64 cifras de 4 bits (la alta primero), en las mismas 4 tablas. |

En VGA, el juego pone los 16 colores del grupo en una **fila** de la paleta
de 256 colores (fila × 16 en adelante). Un píxel de valor n (distinto de 0)
se ve con el color fila × 16 + n; el 0 se queda en el color 0 de la tarjeta.
Los colores VGA tienen 6 bits: para verlos en 8 bits se multiplican por 4
(más exactamente, `(v << 2) | (v >> 4)`).

### Imágenes (comprobado en `PRINCE.EXE`)

Cada imagen empieza con 6 bytes: **alto**, **ancho** y **banderas** (2 bytes
cada uno). En las banderas:

- **bit 15**: si está, los bits 12-14 son los bits por píxel menos uno
  (`0x3000` = 4 bits, 16 colores); si no, 1 bit por píxel (máscaras y textos).
- **bits 8-11**: cómo está comprimida:

| Método | Cómo |
|---|---|
| 0 | Sin comprimir. |
| 1 | RLE, por filas. |
| 2 | RLE, por columnas. |
| 3 | LZG, por filas. |
| 4 | LZG, por columnas. |

Una vez descomprimida, cada fila ocupa (bits por píxel × ancho + 7) / 8
bytes, y el píxel de la izquierda va en los bits altos de cada byte. "Por
columnas" quiere decir que los bytes salen columna a columna (cada columna,
un byte de ancho), de arriba abajo.

- **RLE**: un número con signo; si es negativo, el byte siguiente se repite
  tantas veces; si no, se copian los siguientes número + 1 bytes.
- **LZG**: una ventana de 1 KB a ceros, en la que se escribe desde la
  posición `0x3BE`. Un byte de marcas da 8 decisiones (primero el bit más
  bajo): 1, un byte tal cual; 0, dos bytes que copian de 3 a 66 bytes de la
  ventana (posición: los 10 bits bajos; cantidad: los 6 bits altos del
  primero + 3).

`tools/pop1img.py` las exporta a PNG. Probado con `TITLE.DAT` (2026-12-12).

### `TITLE.DAT`

| Recurso | Qué es |
|---|---|
| 40 | Paleta del grupo de la historia (5 imágenes). |
| 41 | Marco decorado, 320×200, 16 colores. |
| 42-45 | Páginas de texto de la historia, 1 bit (se dibujan con un color). |
| 50 | Paleta del grupo del palacio (5 imágenes). |
| 51 | El palacio, 320×200, 16 colores. |
| 52 | "Broderbund Software presents". |
| 53 | "a game by Jordan Mechner". |
| 54 | "PRINCE OF PERSIA". |
| 55 | "©Copyright 1990 Jordan Mechner". |

**Las letras de las páginas** (para las traducciones, 2026-12-13). Las
páginas 42-45 son texto dibujado en 1 bit, con tres letras:

| Imagen | Letra | Renglones (línea base) | Márgenes | Letra grande |
|---|---|---|---|---|
| 42 (272×139) | grande | 7, desde y 13 cada 20 | x 16; junto a la grande, x 39 | «I» en x 13-28, dos renglones |
| 43 (267×142) | grande | 7, desde y 10 cada 21 | x 15; junto a la grande, x 73 | «m» en x 13-65, dos renglones |
| 44 (264×134) | pequeña | 8, desde y 14 cada 17 | x 10; junto a la grande, x 55 | «t» en x 12-47, tres renglones |
| 45 (246×143) | pequeña | 9, en y 8, 26, 40, 54, 72, 86, 103, 121, 139 | el oficio a la izquierda, los nombres en una columna (x 136) | ninguna |

Medidas de sus letras: la grande, mayúsculas de 11 filas, minúsculas de 7,
colas de 5 por debajo, trazos de 3 puntos; la pequeña, 9, 6 y 4, trazos de
2. Entre letras queda 1 punto; entre palabras 7 (grande) o 5 (pequeña). Las
letras de los letreros 52 y 53 son del tamaño de la pequeña, color 15 con un
borde del color 0, sobre el palacio ya pintado. Las páginas inglesas solo
tienen parte de las letras (faltan, por ejemplo, E, T, j, q, x, z), así que
las traducciones se escriben con **letras nuestras** dibujadas con esas
medidas y ese estilo (`storyFontBig.inc`, `storyFontSmall.inc`: dibujos de
texto, `#` tinta y `.` nada).

### Nuestras letras: `storyFontBig.inc`, `storyFontSmall.inc`

Texto entre `R"FONT(` y `)FONT"` (se compila dentro del programa). Primero
`above` (filas sobre la línea base, que es la fila `above`), `below`,
`space` (entre palabras) y `gap` (entre letras); luego cada letra: `= X n`
y sus filas, la primera en la fila `n` (0 arriba). `//` empieza un
comentario. Las tildes, la diéresis, la ñ (y la ã, õ), la cedilla de la ç,
la breve de la й, ¿ y ¡ las hace el programa con estas letras; una letra
que falte en una caja se toma de la otra caja. Las cirílicas (ruso) van al
final de cada archivo; las que tienen la forma de una latina (А В Е К М Н
О Р С Т Х, а е о р с у х) no se dibujan: se toma la latina.

### Las letras que le faltan a la del exe (ß, cirílico): `exeFontExtra.inc`

La fuente de `PRINCE.EXE` solo tiene letras latinas, sin la ß. Para el
alemán y el ruso (barra de abajo y menú) hay letras nuestras en su estilo: 7 filas sobre la línea
base, 2 debajo, trazos de 2 puntos. El mismo formato que las de arriba
(lo lee `ownFont`); las de forma latina se toman de la fuente del exe.

### Traducciones: `Languages/pop1dos-<código>.txt` (nuestras)

Un archivo de texto UTF-8 por idioma junto al programa (en el proyecto,
`languages/`). Líneas `clave = texto`; `#` empieza un comentario y `|` un
renglón nuevo. `name` es el nombre del idioma (el launcher lo enseña). Las
claves: los textos de abajo (`level`, `minutesLeft`, `secondsLeft`,
`oneSecondLeft`, `timeExpired`, `pressButton`, `gamePaused`, `soundOn`,
`soundOff`, `joystickNotFound`, `keyboardMode`, `gameSaved`,
`unableToSave`; `%d` es el número), el menú (`menu.*`), los letreros
(`presents`, `gameBy`), las páginas (`story1`, `story2`, `victory`: si
empiezan por la letra grande de su página, se usa) y los créditos
(`credits`: un renglón por oficio, `oficio / nombres`). Lo que falta queda
en inglés. Las letras que nuestras fuentes no tienen se apuntan en
`play.log`. Hay `es`, `fr`, `pt` (de Brasil) y `ru`.

### `LEVELS.DAT`: los niveles (comprobado en `PRINCE.EXE`)

Un recurso por nivel: `2000 + nivel` (0 a 15), de **2.305 bytes**, que el
juego copia tal cual a `DS:5174`. Lo muestra `tools/pop1level.py`.

| Desde | Bytes | Qué es |
|---|---|---|
| 0 | 720 | Primer plano: 24 habitaciones × 30 baldosas (3 filas de 10). Los 5 bits bajos son el tipo de baldosa (0 a 30); el bit 5 es «sin suelo» para algunas. |
| 720 | 720 | Modificador de cada baldosa (variante, estado, botón al que va unido). |
| 1440 | 256 | `doorlinks1`: qué rejas abre cada botón. |
| 1696 | 256 | `doorlinks2`: idem, y si está pulsado (5 bits bajos). |
| 1952 | 96 | Enlaces de cada habitación: izquierda, derecha, arriba, abajo (0 = ninguna; las habitaciones van de 1 a 24). |
| 2048 | 1 | Habitaciones usadas. |
| 2049 | 48 | Posición de cada habitación en el mapa (x, y; sin uso en el juego). |
| 2097 | 15 | Relleno. |
| 2112 | 3 | Habitación, baldosa y dirección de salida del príncipe. |
| 2115 | 4 | Relleno. |
| 2119 | 168 | Guardias, 24 de cada campo (uno por habitación), en este orden: baldosa (30 o más = sin guardia), dirección, x, secuencia (byte bajo), habilidad (0 a 11), secuencia (byte alto), color (1 a 7; 0 = sin cambiar). |
| 2287 | 18 | Relleno. |

**Al cargar** (`alter_tile`, 1000:ba5a) el juego cambia los modificadores:

- reja: 1 → `0xBC` (abierta), lo demás 0 (cerrada);
- poción: el tipo pasa a los 3 bits altos (`<< 5`);
- baldosa suelta: 0;
- muro: el modificador pasa al bit 7 y los 2 bits bajos dicen si hay muro a la
  izquierda (2), a la derecha (1) o a ambos lados (3). En el borde mira la
  habitación vecina; sin vecina cuenta como muro. Sirve para elegir las
  piezas del muro y sus marcas.

### Guardias: `GUARD*.DAT`, `FAT.DAT`, `SKEL.DAT`, `VIZIER.DAT`, `SHADOW.DAT` (comprobado en `PRINCE.EXE`)

Cada nivel elige el dibujo de sus guardias con la tabla `DS:0392` (una
palabra por nivel: 0 guardia, 1 gordo, 2 esqueleto, 3 visir, 4 sombra, −1
ninguno; los nombres de archivo en `DS:0378`). Es el grupo de imágenes 5
(ids desde 750; paleta en la fila 8 de colores, 128-143). El guardia normal
(`GUARD.DAT`, ids 751-784) no trae paleta: la toma de `GUARD2.DAT` en la
mazmorra y de `GUARD1.DAT` en el palacio.

- **Colores de cada guardia**: `PRINCE.DAT`, recurso 10 (336 bytes = 7
  paletas de 16 colores × 3). Al cambiar de habitación, si el guardia tiene
  color (1 a 7), la fila 8 se llena con su paleta (`redraw_screen`,
  1000:4ff3); si no, se queda como estaba.
- **Colores del escenario de cada nivel**: `PRINCE.DAT`, recurso 20 (240
  bytes = 5 paletas). La tabla `DS:03b2` da el color de cada nivel (0 = el
  de siempre); la fila 5 toma la paleta `color` y la fila 6 la `color +
  tipo de nivel` (por eso los niveles 3, 7, 8, 9, 12, 13 y 14 tienen otras
  piedras y antorchas).

### `VDUNGEON.DAT` y `VPALACE.DAT`: el escenario

- Grupo **200**: 151 piezas del escenario (hueco 6, fila de paleta 5).
- Grupo **360**: 17 piezas de los muros (hueco 7, fila 6).
- Recursos **1201+**: piezas que sustituyen a las del grupo 200 según el
  nivel (`load_more_opt_graf`). En `VDUNGEON.DAT` muchas del grupo 200
  (201-231, 275-284…) son recursos de 2 bytes vacíos: las de verdad están en
  la zona 1201+, y las que tampoco están ahí no se dibujan.

### Sonidos: `DIGISND*.DAT`, `MIDISND*.DAT` (comprobado con los datos)

El sonido n es el recurso 10000 + n. El primer byte del recurso dice el tipo,
solo por sus bits bajos (bit 0 digitalizado, bit 1 MIDI; el de la puerta de
salida, el 15, lleva `0x81` y va a 2750 Hz):

- **1, digitalizado**: frecuencia (2 bytes, 11000 casi siempre), bits (1
  byte, 8), número de muestras (2 bytes), 4 bytes más; después las
  muestras, sin signo, de 8 bits y en mono (cabecera de 10 bytes en total).
- **2, MIDI**: un archivo MIDI normal (`MThd`, formato 0, 480 pasos por
  negra) justo detrás.
- **En la 1.0** el digitalizado es más corto: tipo, frecuencia (2 bytes),
  número de muestras (2 bytes), 2 bytes, bits (1 byte, tiene que ser 8) y
  las muestras desde el byte 8. Sus MIDI son de formato 1 (5 a 10 pistas,
  480 pasos, el tempo solo en la pista 0); la canción acaba con la pista 0
  (`PRINCE_EXE.md`, «Sonido y música de la 1.0»).
- **0, altavoz del PC** (`IBM_SND*.DAT`, comprobado en `PRINCE.EXE`,
  `1cc8:6a6c` y `6add`): el byte de tipo (`0x80`: vuelve a empezar al
  acabar, como la puerta de salida, el 15), una palabra con las
  interrupciones del reloj por segundo, y notas de 3 bytes: frecuencia en Hz
  (palabra) y cuántas interrupciones dura (byte; 0 dura 256). Frecuencia 0
  es un silencio; 1 pone el vibrato de las notas siguientes (el byte); 2 es
  una marca (`DS:3189`); de 3 a 0x12, el final. **La marca del final son 2
  bytes solos, sin duración** (los recursos acaban justo ahí). Los recursos
  de 1 byte (`00`) son sonidos que el altavoz no tiene.
- `MT32SND*.DAT` es la música para Roland MT-32 (tipo 2 también).

Los MIDI llevan mensajes de sistema exclusivo propios del juego,
`F0 … 00 00 34 tipo sub valor F7` (tipo 0 para todas las tarjetas, 1 para
AdLib, 2 para Game Blaster, 7 para Tandy): sub 0 traspone las notas (valor
con signo de 7 bits), 1 calla un canal y 2 lo vuelve a oír (el Tandy solo
traspone).

### Instrumentos de la AdLib: `PRINCE.DAT`, recurso 1 (comprobado con los datos)

Un byte con el número de instrumentos (75) y 16 bytes por instrumento:
2 bytes sin usar por el controlador, el registro C0 (realimentación y
conexión; el bit 0 a 1 = los dos operadores suenan), los registros 20, 40,
60, 80 y E0 del modulador, los mismos del portador, y el tipo de percusión
(0 = instrumento normal; ninguno de los 75 es de percusión). El canal n
empieza con el instrumento n.

El Game Blaster usa el mismo recurso, pero solo del primer instrumento y
solo los bytes 03, 08, 0A, 0B y 0D (ver `PRINCE_EXE.md`).

### Instrumentos del Tandy: `PRINCE.DAT`, recurso 2 (comprobado en `PRINCE.EXE`)

Un byte con el número de instrumentos (18) y 5 bytes por instrumento, la
envolvente de volumen: pasos (ticks de 1/60 s) de la subida, nivel al que
sube (4 bits bajos, 0-15), pasos de la bajada, nivel al que baja y se
queda, y pasos de la caída al soltar la nota. El canal n empieza con el
instrumento n. También lo usa el controlador del IBM PS/1 (`1cc8:bbea`).

### La fuente de los textos (dentro de `PRINCE.EXE`)

`DS:3152` apunta a ella (`1aec:0000` de la imagen del programa, que empieza
tras la cabecera de 0x940 bytes). Cabecera: primer carácter (1 byte, 32),
último (1 byte, 131), alto sobre la línea base (2 bytes, 7), alto por
debajo (2, 2), espacio entre líneas (2, 1), espacio entre letras (2, 1);
después, por cada carácter, la posición de su dibujo (2 bytes, desde el
principio de la fuente). Cada dibujo: alto (2 bytes), ancho (2 bytes), 2
bytes más y las filas, de bytes enteros (bit alto a la izquierda). El dibujo
empieza 7 filas por encima de la línea base (las letras con rabo, como «g»,
miden 9). Una letra ocupa su ancho más el espacio entre letras.

### `PV.DAT`: las escenas (comprobado en `PRINCE.EXE`)

Grupos que carga `1000:3638`: 950 la habitación (fila de paleta 13,
`0x2000`), 980 la alfombra (fila 14, `0x4000`), 800 la princesa y el visir
(`0x200`), 850 o 900 la princesa de las escenas (`0x400`; 900 después del
nivel 2). La habitación es una imagen de 320×200 y la alfombra de 240×41,
dibujada en `y = 0x8e` con OR.

### `PRINCE.SAV` y `PRINCE.HOF` (escritos en `UserData`)

- `PRINCE.SAV`: 8 bytes, 4 palabras: minutos que quedan, ticks del minuto,
  nivel, vida al empezar el nivel.
- `PRINCE.HOF`: 176 bytes: una palabra con el número de entradas y 6
  entradas de 29 bytes (nombre de hasta 24 letras acabado en 0, minutos,
  ticks). El orden: más tiempo restante primero.

### `PRINCE.EXE` comprimido con EXEPACK (la 1.0 en español)

Un `.EXE` normal (cabecera MZ) cuyo programa va comprimido; `CS:IP` de la
cabecera apunta a un trozo que lo descomprime en memoria. En `CS:0` hay una
cabecera: IP, CS, inicio de memoria, tamaño del trozo, SP, SS, tamaño
descomprimido (en párrafos de 16 bytes) y la firma `RB`. Los datos
comprimidos están entre la cabecera MZ y `CS:0` y se leen **hacia atrás**
(saltando el relleno de `0xFF` del final), escribiendo desde el final del
tamaño descomprimido: un byte de orden, una palabra con la cuenta, y
después `0xB0`/`0xB1` un byte repetido cuenta veces, o `0xB2`/`0xB3` cuenta
bytes tal cual; la orden con el bit 0 puesto es la última. Las
reubicaciones van detrás del mensaje «Packed file is corrupt» (16 grupos
por segmento de 64 KB); el motor no las necesita porque lee la imagen sin
reubicar, como la guarda un `.EXE` sin comprimir (`util/exepack.cpp`).


## Prince of Persia 2 (DOS 1.1)

Comprobado con `tools/pop2dat.py` (todas las sumas correctas en todos los
archivos; los 1.904 dibujos se descomprimen y se ven bien) y con el código
de `PRINCE.EXE` (ver `docs/POP2_EXE.md`).

### Archivos `.DAT`

Parecidos a los del primer juego, pero los recursos van agrupados por
**tipo** (cuatro letras) además de por número:

- Cabecera: posición de la tabla (4 bytes) y su tamaño (2 bytes). La tabla
  está al final del archivo.
- Tabla: número de tipos (2 bytes) y, por cada uno, 6 bytes: las 4 letras
  **al revés** (`TLAP` es `PALT`) y dónde empieza su lista (2 bytes, desde el
  principio de la tabla).
- Lista de un tipo: número de recursos (2 bytes) y 11 bytes por cada uno:
  número (2), posición (4), tamaño (2) y 3 bytes de banderas.
- En su posición, cada recurso lleva un byte de suma y luego los datos: todos
  los bytes juntos suman `0xFF`.
- `CONFIG.DAT` y `SETUP.DAT` (32 bytes, lo que elige el programa de
  instalación) no son contenedores.
- Tipos vistos: `SHAP` (dibujos), `SHPL` (juegos de dibujos), `PALT`, `PALS`,
  `PALC` (paletas), `FRAM`, `CUST`, `PIEC`, `FONT`, `TXT4`, `STRL` (textos),
  `SCR` y `PSL` (guiones de animación, con un cero delante), `SND`, `SEQS`.

### `TXT4` (textos comprimidos de `PRINCE.DAT`, `2f2e:0050` → `2129:8652`)

Una palabra, cuántas letras; después, bits desde el tercero (bit 5) del
byte siguiente, el más alto primero. De 4 en 4: un número del 1 al 15 es una
letra de la tabla `DS:2500` de `PRINCE.EXE` (las más usadas: espacio, a, e,
t, o, n...); un 0 dice que la siguiente se lee con más bits: tantos como
los 2 bits altos de ese primer byte + 5; con 8 es la letra misma, con menos
otra vez un número de la tabla. Varios textos seguidos van separados por un
0. Los 8000-8016 son los de las ventanas de partidas y del salón de la fama
(«Saved Games», «Hall Of Fame», «Name», «Time»...); los 1000-1012, los
créditos; los 1020-1026, los textos tras el final («THE END», «NOT!»...).

### `PRINCE.HOF` (el salón de la fama)

Una palabra, cuántos (hasta 5), y 29 bytes cada uno: el nombre (27 bytes,
acabado en 0; se escriben 24 letras como mucho) y una palabra, los minutos
que quedaban; el mejor primero. Nuestro motor lo guarda en
`UserData\pop2dos\PRINCE.HOF` (y, mientras no exista, lee el de la copia).

### `PALT` (paleta)

768 bytes: 256 colores RGB con valores de 0 a 63 (como la VGA). Algunas
tienen 672 o 48 bytes (menos colores).

### `SHPL` (juego de dibujos)

El número del primer dibujo (2 bytes; es el del juego + 1), cuántos (2),
y en el byte 6 cuántos colores trae (`0x10`, `0xa0`, `0xff` = 256); tras una
cabecera de 10 bytes, los colores en RGB desde el 1. El dibujo *i* del juego
*n* es el `SHAP` número *n* + *i*.

### `SHAP` (dibujo)

Alto (2 bytes), ancho (2) y banderas (2):

- Bit 15: la profundidad (bits por punto) está en los bits 12-14 (+1); si
  no, es 1.
- Bits 8-11, el método: 0 sin comprimir, 1 RLE a lo ancho, 2 RLE a lo alto,
  3 LZG a lo ancho, 4 LZG a lo alto (los mismos algoritmos del primer
  juego). RLE para en medio de un tramo cuando se llena la banda.
- **Clásico** (`flags & 0x7F == 0`, `2129:0b28`): el dibujo va en bandas de
  filas, cada una comprimida aparte (ventana nueva): filas por banda =
  mín(alto, límite / ancho), con límite `0xFA64` si ancho × alto < `0xFA65`,
  si no `0xE380`.
- **256 colores** (los demás; p. ej. banderas `0xF301`, `2129:0ed4`): filas
  por banda = mín(alto, `0xE37E` / ((ancho + 1) × 2)); cada banda lleva su
  tamaño (2 bytes) y luego lo comprimido, que da ese tamaño. Lo
  descomprimido (`2129:122c`) va fila a fila: 2 bytes y luego tramos: con el
  bit 7, (código & `0x7F`) + 1 veces el byte siguiente; sin él, ese número de
  bytes tal cual. El 0 es transparente. (El juego cambia la mitad alta de
  cada byte a las filas de paleta que le tocan; para nosotros, igual.)
- Lo más común: `0xF000` con método 3 y bit bajo 1 (1.038 dibujos), y
  `0xB000` con métodos 4, 2, 3, 0 y 1 (526, 173, 109, 23 y 21).

### `STRL` (textos)

Un byte con cuántos hay y luego cada texto terminado en un byte 0; `\r`
parte la línea (`2129:8580`). En las escenas se dejan espacios al principio
para la letra capital, que es un dibujo (p. ej. «    n ancient Persia...» con
la «I» de `SHAP 25004`).

### `FONT` (fuentes, en `PRINCE.DAT`)

Como las del primer juego: primer y último carácter (un byte cada uno),
altura sobre la línea base, debajo, espacio entre líneas y espacio tras cada
letra (palabras; −2 en las de las escenas), y la posición de cada letra
desde el principio. Cada letra: alto, ancho y una palabra de banderas, y sus
filas de un bit por punto (el de la izquierda en el bit 7). La 10 es el
cuerpo de las letras de las escenas y la 11 su brillo; la 12 y la 13, otras.
La 100 (caracteres 0-222, 6 puntos sobre la línea y 1 debajo) es la de los
mensajes de la barra de abajo durante el juego.

### `SCR` (guion de animación)

Lo toca `OVL0::03abc8` (ver `docs/POP2_EXE.md`, «Las animaciones»). Los
primeros 8 bytes son el rectángulo de su ventana en la pantalla (arriba,
izquierda, abajo, derecha; en la 25012, filas 83-199); las posiciones de los
objetos se cuentan desde su esquina. Luego las órdenes, un byte y sus datos
(palabras con signo):

| Byte | Datos | Qué hace |
|---|---|---|
| `00` | | Fin, cuando el último cuadro ha tenido su tiempo. |
| `01` | n, t | *n* cuadros, uno cada *t* ticks (dibujar y mover). |
| `02` | t | Esperar *t* ticks (el cuadro siguiente también se retrasa). |
| `03` | snd | Tocar un sonido con el cuadro siguiente. |
| `04` | snd | Pararlo (0: todos). |
| `05` | snd | Esperar mientras suene. |
| `06` | m (byte) | Esperar a la marca *m* de la música (si aún no hubo ninguna, sigue). |
| `07` | | Dibujar el cuadro ya. |
| `10`-`13` | x | Llamar a la función de la escena con *x* (solo la primera existe). |
| `14`-`17` | n, d | Bucle *k*: volver *n* veces a (aquí + 3 + *d*). |
| `2k` | and, or | Banderas del objeto *k*: bits 0-3 cómo se dibuja (0 todos los puntos, otros sin los de color 0), 4-7 cada cuántos cuadros se mueve; 8-11 cada cuántos cambia de dibujo, bit 12 hacia atrás, bit 13 de ida y vuelta. |
| `4k` | x, y | Mover el objeto. |
| `6k` | x, y | Ponerlo en un sitio. |
| `8k` | primero, último | Sus dibujos (del juego de la escena); 0: ninguno. |
| `Ak` | vx, vy (4 bytes cada una) | Su velocidad, 16.16 bits. |
| `Ck` | ax, ay (4 bytes) | Lo que cambia su velocidad en cada movimiento. |
| `Ek` | b (byte) | Estamparlo: > 0 en la pantalla y bajo la ventana, < 0 solo bajo la ventana, 0 en este cuadro. |

(*k* = los 5 bits bajos: hasta 32 objetos.) `PSL` con el mismo número: la
lista de sonidos que se cargan antes (un número y los `SND`).

### `SND` (sonido)

El primer byte dice qué es (`2129:3339`): 0 para el altavoz, 1 digital,
2 música MIDI.

- **MIDI** (2): detrás, un archivo MIDI normal (formato 0, 480 por negra).
  Sus **puntos de referencia** (evento meta `FF 07`, un byte: 0x61, 0x62...)
  son las marcas que esperan las escenas (`DS:2087`). Sus mensajes de
  sistema exclusivo `F0 00 00 34 <tarjeta> <orden> <dato> F7` son órdenes
  para el reproductor del juego (callar canales, moverlos; ver
  `docs/POP2_EXE.md`, «La música con el Sound Blaster Pro»).
- **Digital** (1): velocidad (2 bytes, 11.000), un byte con cómo van las
  muestras (`0xFF` comprimidas; 8 sin comprimir, con su número en el byte
  4) y desde el byte 10 las muestras, de 8 bits sin signo (0x80 silencio).
  Comprimidas (`2129:8466`): cuántas (2 bytes), la primera tal cual y luego
  bits (del alto al bajo de cada byte). En modo orden se leen 3 bits: 7 suma
  0x80 a la muestra y la escribe; los demás (*c*) pasan a leer diferencias
  de *c* + 2 bits. Una diferencia igual a 2^(ancho−1) vuelve al modo orden;
  las mayores son negativas (se completan con unos); las demás se suman a la
  muestra anterior y se escriben.

### Los niveles (`PRINCE.DAT`, recursos 2000-2013, 12.025 bytes)

Se copian enteros a `DS:2bb8` (ver `docs/POP2_EXE.md`):

- 0: las casillas, 30 por habitación (1-32): el tipo, un byte.
- 0x3c0: los modificadores, 4 bytes por casilla (dos palabras). Bits 14-15
  de la primera: en qué capa se dibuja la casilla cuando la habitación es
  una pantalla dibujada (`CUST`); los demás, según el tipo. La segunda:
  el fondo de la casilla (0: ninguno).
- 0x17bc + h × 4: las vecinas de la habitación *h* (izquierda, derecha,
  arriba, abajo).
- 0x1840: cuántas habitaciones; 0x1845: la zona (1 desierto, 2 templo, 3
  cavernas, 4 ruinas, 5 tejados, 6 final); 0x1847: el número del nivel.
- 0x1848: 8 palabras, los grupos de dibujos de recambio que usa
  (`SHAP 3700`...); 0x1860: la habitación de salida.

### `PIEC` (piezas)

`PIEC 3500` de cada zona: 19 bytes por pieza. Un byte (prioridad) y tres
partes de 6 bytes (en 1, 7 y 13): dibujo, dx y dy (palabras). Las funciones
de las casillas apuntan piezas por su número.

### `CUST` (pantallas dibujadas)

Número (habitación + 159) × 25 en el `.DAT` de la zona:

- 0: cuántos dibujos (con signo); 1: cuál (el juego lo usa para cambiar
  colores y para empezar la fila 2 en otro paso si no es 0x1f); 2: el
  primer `SHAP`; 4: el índice más alto; 8 y 10: unos sonidos; 0xe: una
  bandera.
- Desde 0x1c, 25 bytes por dibujo: número (`SHAP` primero + número; −1
  ninguno), y, x, capa (0, 5 u 11 atrás; 1 o 2 delante), modo (0 todos sus
  puntos, 10 sin los del color 0), en 7-10 el recurso y su memoria
  (rellenados al cargar), en 0xb-0x12 la parte visible (arriba, izquierda,
  abajo, derecha, desde su esquina; toda si está vacía), en 0x14 si se
  mueve (1-3).

### `PALS` y `PALC` (paletas por partes)

`PALC`: cuántas paletas (palabra); `PALS`: una tras otra, 3 bytes por color
(0-63). `1790:2b1c(n, cuántos, desde, recurso)` copia la paleta *n* a los
colores desde `desde`. `PALS 3500` de la zona: la paleta *n* de 160 colores
(176 en los tejados, 192 en el final) desde el 64. `PALS 10` de
`PRINCE.DAT`: los 16 colores propios del programa (fila 0; el 15, amarillo,
es el de los mensajes de la barra).

### `PRESETS.DEF` (instrumentos del chip FM)

Los instrumentos del controlador del Sound Blaster Pro (`PRESET33.DEF`,
copiado como `PRESETS.DEF`): un byte con cuántos (128) y 16 bytes por cada
uno, el número de instrumento MIDI:

- 0-1: la frecuencia fija de un instrumento de percusión (registros A y B).
- 2: realimentación y conexión (registro C0; bit 0, aditivo).
- 3-7: el modulador (registros 20, 40, 60, 80 y E0).
- 8-12: el portador (los mismos).
- 13: 0 melódico; 1-5 percusión (bombo, caja, tom, platillo, charles). En
  `PRESET33.DEF` todos son melódicos.
- 14-15: sin usar.
