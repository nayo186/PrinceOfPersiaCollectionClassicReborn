# PRINCE.EXE de Prince of Persia 2 (DOS 1.1)

Lo aprendido del ejecutable de *Prince of Persia 2: The Shadow and the Flame*
en Ghidra. Direcciones tal como las carga Ghidra: el programa empieza en el
segmento `1000` (así, un segmento «relativo» del ejecutable, `220e`, es
`320e` en Ghidra). El código de los *overlays* está en bloques aparte
(`OVL0`...`OVL14`) con direcciones lineales: `OVL0::03961f` es `255a:407f`
(lineal = (segmento + 0x1000) × 16 + desplazamiento).

## Datos generales

- La copia del usuario: el juego en `PRINCE\PRINCE2` de un CD recopilatorio
  de 1998 (imagen `.iso` con sectores enteros de 2352 bytes, solo datos).
  `SETUP.CFG` dice `Ver=1.1`; el ejecutable, «PRINCE OF PERSIA 2 v1.1».
- `PRINCE.EXE`: 259.583 bytes, CRC-32 `57C3E52F`. Ejecutable de DOS (MZ),
  16 bits, modo real, hecho con **Microsoft C** («MS Run-Time Library -
  Copyright (c) 1990»).
- Cabecera MZ: `e_cblp` = 427, `e_cp` = 313 → la imagen acaba en el byte
  160.171; cabecera de 8.192 bytes; 2.036 reubicaciones; entrada en
  `220e:0678` (el arranque del gestor de *overlays*); pila en `39da`.
- Lo que hay después de la imagen (casi 100 KB) son los **overlays**.

## Los overlays (código que se carga cuando hace falta)

El juego no cabe en los 640 KB de DOS, así que parte del código vive en el
propio `.EXE` y se carga encima de otro cuando se llama. Es el gestor de
*overlays* de Microsoft C (sus mensajes empiezan por «eov0001: Cannot find
overlay file»), en el segmento `320e`.

- **Tabla** en `220e:0b17` (relativo): una palabra con el número (16), otra
  palabra, y 18 bytes por cada uno: segmento donde se carga (relativo), una
  palabra, posición en el archivo (en párrafos de 16 bytes), banderas,
  párrafos de memoria, número de reubicaciones, una palabra, su número y
  párrafos que ocupa en el archivo.
- **Banderas** (el byte alto, en +7): `0x20` comprimido; `0x01` se carga al
  empezar y se queda; `0x02` cargado ahora; `0x04`, `0x08` (sin mirar).
- En el archivo, cada uno lleva primero sus reubicaciones (pares
  desplazamiento, segmento, rellenas hasta un párrafo) y luego sus datos.
- **Del 0 al 14 son código**, comprimidos, y comparten zonas de memoria:
  `251b` (0 y 1), `2bda` (2-5 y 8), `2c59` (6 y 7), `2e49` (9 y 10), `2fcd`
  (11-14). **El 15** (banderas `0x0100`, segmento `306e`) son los datos: el
  **DGROUP es `3302` relativo, `4302` en Ghidra**.
- **El descompresor** está en `32f2:1296` (Ghidra; `22f2:1296` relativo):
  recibe el segmento de destino, los párrafos y el archivo abierto, y lee con
  `INT 21h` por una función que le pasan. Es un compresor de tipo
  Huffman/LZ con la marca `0xB59C`. **No lo reescribimos**:
  `tools/pop2exe.py` ejecuta el propio código del juego en un emulador
  (unicorn), atiende sus lecturas (`INT 21h`, función `3Fh`) y para en el
  retorno lejano falso `0F00:0000`; escribe `PRINCE2U.EXE`, el mismo
  ejecutable con los overlays sin comprimir (bandera `0x20` quitada, la
  posición y el tamaño de cada uno al día).
- **Entradas** en `22d9:000d` (relativo): 40 de 10 bytes, `E8` (llamada al
  gestor), `EA desplazamiento segmento` (el destino) y el número de overlay.
- En Ghidra, `tools/ghidra/DosOverlays.java` (después de `FixNearCalls.java`)
  pone cada overlay en su sitio: los que se quedan, en los bloques vacíos que
  ya existen; los demás, en bloques `OVL<n>`. Con la tabla de entradas crea
  funciones `ovl<n>_<seg>_<off>` en cada destino. Resultado: **1.718
  funciones** (496 en los overlays).

```
python tools\pop2exe.py <carpeta>\PRINCE.EXE <carpeta>\PRINCE2U.EXE
tools\ghidra\run.ps1 -Write -Program PRINCE2.EXE FixNearCalls.java
tools\ghidra\run.ps1 -Write -Program PRINCE2.EXE DosOverlays.java <carpeta>/PRINCE2U.EXE 220e:0b17 22d9:000d
tools\ghidra\run.ps1 -Write -Program PRINCE2.EXE FixNearCalls.java
```

(El proyecto de Ghidra es el mismo, `ghidra\Prince`; el programa,
`PRINCE2.EXE`, importado de `PRINCE2U.EXE` con `x86:LE:16:Real Mode`.)

## El arranque y el bucle principal

| Dirección | Qué hace |
|---|---|
| `1000:0000` | `main`: prepara (`ovl0_251b_019a`, `OVL0::03534a`), lee `PRINCE.OPT` (`153b:2166`), mira la palabra `LEVEL` (`1000:0192`) y entra en el bucle (`1000:00b2`). |
| `1000:01ca` | La presentación: escenas 7, 4 y 8 con `1289:0274` (el reproductor de escenas); si devuelve 2, se pulsó una tecla. |
| `1289:0274` | Reproductor de escenas por número. |
| `ovl0_255a_407f` → `OVL0::037b3c` | La escena 7: «Broderbund presents» y la historia, de `NIS.DAT`. |

Palabras de la línea de órdenes (en DS): `sbdiag`, `WATCHMEM`, `NIS`, `TREE`,
`LEVEL`, `USEHIMEM`, `NOVIDEODETECT`. Archivos: `PRINCE.SAV`, `PRINCE.HOF`,
`PRINCE.OPT`, `CONFIG.DAT`.

## Recursos y dibujos

| Dirección | Qué hace |
|---|---|
| `2129:6f4c` | Carga un recurso: `(número, tipo en dos palabras)`; p. ej. PALT → `0x4c54, 0x5041`; «\0SCR» → `0x4352, 0x53`; SHPL → `0x504c, 0x5348`; STRL → `0x524c, 0x5354`; «\0PSL» → `0x534c, 0x50`. |
| `OVL0::0355ae` | `(hueco de paleta, juego)`: carga un juego de dibujos (`SHPL`). El dibujo *i* de un juego es el recurso `SHAP` número juego + *i*. |
| `2e99:0876` | Dibuja un dibujo: `(modo, arriba, izquierda, índice, juego)`; modo 0 entero, modo 10 con transparencia (supuesto). |
| `2129:0b28` | Descomprime un dibujo clásico (bandas de filas). |
| `2129:0ed4`, `2129:0886`, `2129:122c` | El dibujo de 256 colores: bandas con su tamaño, y luego tramos por fila. |
| `2129:7620` | RLE (para en medio de un tramo al llenar la banda). |
| `2129:77ce` | LZG (ventana de 1 KB desde `0x3BE`), como en el primer juego. |
| `OVL0::0395b1` | Una transición que descubre un dibujo (la del «presents»). |
| `ovl0_2ab1_0be4`, `OVL0::03abc8` | Reproducen los guiones `SCR`/`PSL` de las animaciones (sin descifrar). |

Los rectángulos van como (arriba, izquierda, abajo, derecha), con abajo y
derecha fuera (la barra de abajo, 157..197, mide 40):

- `DS:13a0` = (157, 23, 197, 296): la barra del texto.
- `DS:13a8` = (10, 23, 50, 296).
- `DS:13b0` = (32, 40, 152, 280): el hueco de la imagen.

## La escena 7, al empezar

Comprobado en el código de `OVL0::037b3c` y en lo que dibuja nuestro programa:

1. Paleta `PALT 27001`, con fundido desde negro.
2. Dibujo 1 del juego 25000 (`SHAP 25001`, el marco, 320 × 200) en (0, 0).
3. El hueco `DS:13b0` relleno con el color `0xD4`.
4. Dibujo 2 del juego 25000 (`SHAP 25002`, la barra de abajo, 320 × 40) en
   la fila 157.
5. Dibujo 4 del juego 27000 (`SHAP 27004`, «Broderbund Software presents»,
   125 × 58) en (arriba `0x3e`, izquierda `0x62`), descubierto con una
   transición.

Los textos de la historia («…n ancient Persia…») están en `STRL 27000`.

## Las escenas (NIS.DAT)

El reproductor `1289:0274(n)` elige la escena: 1-6 con `ovl0_255a_0708`, 7-11
con `ovl0_255a_407f` (`OVL0::03961f`), que llama a la de cada número: 7
`OVL0::037b3c`, 8 `OVL0::0383c7`, 9 `OVL0::0371af`, 10 `OVL0::03a035`, 11
`OVL0::039751`. La presentación (`1000:01ca`) pone la 7, la 4 y la 8; si
alguna devuelve 2 (una tecla), va al juego.

### Las piezas (comprobadas en el código)

| Dirección | Qué hace |
|---|---|
| `2129:7ee7` | El reloj: interrupción del temporizador a **60 por segundo** (`2129:7d5a` con 60, en `1000:7f7c`): suma uno a `DS:24e4` (32 bits) y resta uno a los cuatro contadores `DS:24dc`-`24e2` que no estén a cero. |
| `2f74:0158(n, k)` | Pone el contador *k* a *n* y espera a que llegue a cero (`2f74:0104`). Las escenas usan el 0 (`DS:24dc`), y a veces lo ponen a mano y esperan después. |
| `2f74:009c` | Mira si se pulsó una tecla (función en `DS:1f32`); si sí, la escena acaba. |
| `2e0e:037e(retardo, filas, paleta)` | Fundido a una paleta (0: a negro) en **64 pasos**, uno por cada retrazado vertical (`2129:7a26`, puerto `3DAh`: 70 por segundo en VGA). Paso *n*: origen + (destino − origen) × *n* / 64, redondeado hacia el origen. `filas` = un bit por cada fila de 16 colores: `ffff` todas, `fffe` todas menos la primera (el marco y la barra usan los colores 0-15 y no se apagan). Si ya son iguales, nada. |
| `2e0e:064a` | Al acabar: quita la comprobación de teclas, fundido a negro de todo y pantalla borrada. |
| `OVL0::03955d` | Fundido a negro (menos la fila 0), copia la zona de la imagen y fundido a la paleta nueva. |
| `OVL0::0395b1(rect, ticks, imagen)` → `ovl0_2b96_0000` | **Disolución**: en *ticks* el nivel va de 0 a 255 (`OVL0::03bc60`); en cada paso `2129:13e6` copia los puntos cuyo número de la serie no pasa del nivel. La serie empieza en `0x4583` en cada paso: byte bajo, byte alto, y la palabra × 5 + 1; fila a fila desde la esquina del rectángulo. |
| `OVL0::03574f(n, strl)` | La barra de abajo: su dibujo (25002 en la fila `0x9d`), la letra capital si toca (`DS:692c`: dibujo, fila, columna en `692e`-`6932`), y el texto *n* del `STRL`: en el rectángulo `DS:13a0` bajado 3 filas, centrado (`2129:64fe`, líneas cortadas en `\r` o donde no quepan, `2129:537a`), tres veces: sombra en color 0 un punto a la derecha (fuente 10), letras en color `0x0e` (fuente 10) y su brillo en `0x0f` (fuente 11). |
| `OVL0::03563c(t, snd)`, `035684(snd)` | Una voz: con sonido digital (`DS:2085` bit 0) la toca (`2129:840e`) y espera mientras suena (`2f74:0176`); sin él, espera *t* ticks (`DS:2b1c`). |
| `OVL0::0396b9(t, i, n, base)` | Voz `base + i`, texto *n*, y su espera (`03566a`). |
| `OVL0::0356d5(m)` | Mientras suene algo (`2129:33ce(0)`): acaba si se pulsa una tecla o si la marca de la música (`DS:2087`) llega a *m*. Sin sonido, sigue enseguida. |
| `2129:805c`, `2129:840e` | Cargar un `SND` (con `2129:8118`, que descomprime los digitales) y tocarlo (`2129:8092` → `2129:3339`: según su primer byte, 0 altavoz, 1 digital, 2 MIDI). |
| `2129:8426(snd)`, `2129:33ce` | Si suena ese `SND`, o cualquiera (0): la música, el digital o el altavoz (`DS:2088`, `209e`, `20b0`). |
| `2129:83d2(snd)`, `2129:3320` | Parar ese sonido, o todos (0). |
| `2f74:0176(snd)` | Esperar mientras suene (una tecla lo corta). |
| `2e0e:03e6(retardo, filas, paleta)`, `2e0e:04e0` | Un fundido que avanza solo: cada llamada a `04e0` da un paso si el contador 3 (`DS:24e2`) está a cero, y lo vuelve a poner a *retardo*; a los 64 pasos acaba. |

### La música y sus marcas

Las canciones de las escenas son archivos MIDI normales dentro de los `SND`
(primer byte 2): `NISMIDI.DAT` («.mff»), `NIS3VC.DAT` («.gmf») y
`NISIBM.DAT` (altavoz). Cuál se usa lo dice el tipo de música que eligió el
programa de instalación (`CONFIG.DAT`, palabra 4; los tipos en `SETUP.CFG`:
0 altavoz, 33 Sound Blaster Pro, 40 Roland MT-32, 41 General MIDI):
`2f74:0260` carga `NIS3VC.DAT` con los tipos 32 y 41 (`0x20`, `0x29`) y
`NISMIDI.DAT` con los demás (el Sound Blaster Pro y el MT-32). Nosotros
tocamos `NISMIDI.DAT` con el Sound Blaster Pro (ver abajo) y, si faltan sus
archivos, `NIS3VC.DAT` por el sintetizador del sistema. Cada una lleva **puntos de referencia** (evento meta 07, «cue
point») de un byte: 0x61, 0x62, 0x63... El controlador, al tocar uno, lo
escribe en `DS:2087`, y las escenas esperan a esas marcas (`0356d5`) o las
leen en cada cuadro (la escena 4). Empezar una canción MIDI la pone a 0
(`2129:3668`), también a mitad de escena (la tormenta de la escena 9 espera
las marcas 0x62, 99 y 100 de su propia canción, la 28101). Las escenas también
escriben ahí: 0 antes de cada canción, y otros valores para recordar lo que ya
hicieron. El relámpago de la escena 9 es `2129:79a3(1, blanco, 0xf0, 0x10)`:
los colores 16-255 en blanco, dos veces. Nosotros
contamos el tiempo de la canción con los ticks de la escena, así las marcas
llegan igual en las pruebas (sin sonido) que jugando. La canción 25011 de la
escena 7 sigue sonando en la 4 y en la 8 si no se pulsa nada: sus marcas
0x64-0x6a son las de la 4 (por eso la 4 solo pone la 25016 si la 25011 ya no
suena), y la 8 espera a la 0x6a y a que acabe.

### La música con el Sound Blaster Pro

Hecha en `core/pop2dos/fmMusic.cpp`. El programa de instalación copia el
controlador elegido como `MIDI.DRV` (para el Sound Blaster Pro,
`SNDDRVRS\MSB_PRO.DRV`) y sus instrumentos como `PRESETS.DEF`
(`PRESET33.DEF`). Al empezar (`2129:31e2`, `2129:3250`) el juego llama al
controlador: función 1 (preparar el chip), 6 con los instrumentos y 5 con el
volumen 15 (`2129:3380`: el máximo, nada se baja).

**El reproductor del juego** (`2129:2ffa`, en la interrupción del reloj):
cada mensaje de canal pasa por la tabla `DS:2073` (16 bytes: los 4 bits bajos
dicen a qué canal va, el bit 7 que está callado); las notas (0x90) de un
canal callado no se mandan, y con la bandera `DS:2071` nada de lo que va al
canal 15. Al empezar una canción (`2129:2df0`) se quitan los bits de callado,
la bandera a 0 y el controlador se reinicia (función 4). Sus mensajes de
sistema exclusivo propios: `F0 00 00 34 <tarjeta> <orden> <dato>`; si la
tarjeta es 0 o la elegida (0x21, el Sound Blaster Pro): orden 1 calla el
canal *dato*, 2 lo deja oír, 3 lo manda a otro canal, 4 cada canal a sí
mismo, 5 calla todos (dato 0) o los deja oír (cuenta tantos canales como
bytes tiene el mensaje), 6 y 7 ponen y quitan la bandera; la orden 0 y los
de otras tarjetas van al controlador. Las canciones de `NISMIDI.DAT` empiezan
callando, para esta tarjeta, los canales que no caben en sus 9 voces.

**`MSB_PRO.DRV`**: se carga en el desplazamiento 0 de su segmento; la entrada
está en `0x100`: el número de función en AL (0-7) o, si es mayor, un mensaje
MIDI (AL = tipo, AH = canal, DL y DH sus datos) que va a su función por la
tabla de `0x123`. Solo usa el puerto `388h` (un OPL2) y **9 voces
melódicas** (nunca enciende el modo de ritmo, aunque tiene código para los
instrumentos de percusión, que `PRESET33.DEF` no usa).

| Dirección | Qué hace |
|---|---|
| `0339` | Función 1: mide la velocidad del PC para las esperas entre escrituras; registros 01 = 0, BD = 0, 01 = 0x20 (formas de onda). |
| `040e` | Funciones 2 y 4, reiniciar: cada voz con frecuencia y tecla 0; el instrumento de cada canal, su propio número (`0501`); sin transposición ni curvatura; la curvatura de 12 semitonos se queda. |
| `0449` | Función 5, volumen 0-15: un nivel mínimo de atenuación (63 − 4 × v; con 15, ninguno). |
| `04e2` | Función 6: cuántos instrumentos y dónde están (16 bytes cada uno). |
| `054a` | Nota: el instrumento del canal; la primera voz libre desde la siguiente a la última elegida (`0879`; si no hay, la nota no suena); carga el instrumento en la voz (`06ac`) y su frecuencia (`07e6`). |
| `06db` | Un operador: registros 20, 40, 60, 80 y E0. El nivel (40) sigue a la velocidad: (nivel + 64) × 225 / (velocidad + 161), entre 64 y 127, menos 64. El modulador solo si la voz es aditiva. |
| `07e6` | Frecuencia: nota − 31 + transposición + semitonos de la curvatura; octava y semitono; el número F de la tabla de `0x14f` (14, desde un semitono por debajo), y los 1/256 de curvatura acercan al semitono vecino. |
| `05ae` | Soltar la nota: la voz que la toca, su tecla apagada. |
| `0637` | Curvatura (pitch bend): semitonos y 1/256 según el alcance (12, o lo que diga el parámetro registrado 0 con el controlador 6, `060c`); se aplica a las voces del canal. |
| `04f2` | Cambio de instrumento, si existe. Los demás controladores, la presión y el resto no hacen nada. |
| `03de` | Sistema exclusivo `00 00 34`, tarjeta 0 o 1, orden 0: transponer todo (número de 7 bits con signo). |

### Los sonidos digitales

Las voces de las escenas están en `NISDIGI.DAT` (27001-27026; 30503, el
crujido de las puertas) y los sonidos del juego en `DIGISND.DAT` (10049, el
hechizo de Jaffar). Su formato y su descompresión (`2129:8466`) están en
`docs/FORMATOS.md` («SND»): 8 bits sin signo a 11.000 por segundo. Cada voz
dura lo mismo que su espera sin tarjeta de sonido (27001: 47.233 muestras,
4,29 s; sin sonido, 0x101 ticks).

### Las animaciones (SCR): `ovl0_2ab1_0be4`

`ovl0_2ab1_0be4(teclas, ..., función, ventanaGuardada, n, base, juego)` toca
el `SCR` `base + n` con los dibujos del juego `base` (en la escena 4, 25012
con 25000; están en `TRANS.DAT`). Prepara con `ovl0_2ab1_0524`
(`OVL0::03b034`) un objeto que es a la vez una ventana de dibujo (su
rectángulo, los primeros 8 bytes del guion) con lo que había debajo guardado,
32 objetos de 0x22 bytes (desde +0x78) y los dibujos que usa el guion. Luego,
en bucle: `OVL0::03abc8` avanza el guion; si se pulsa una tecla (o la función
de la escena pide parar) fundido a negro, sonidos parados y fin; y da un paso
al fundido que avance solo (`+0x4bc`). El guion está en `docs/FORMATOS.md`
(«SCR»).

Cada cuadro (`OVL0::03b362`): anota el tick, dibuja la ventana
(`OVL0::03b4e0`: lo de debajo, los objetos en su orden, y la función de la
escena con `DS:6934`), y mueve cada objeto: su dibujo cada tantos cuadros
(adelante, atrás o de ida y vuelta) y su posición con su velocidad, que
cambia con su aceleración (16.16 bits).

### La escena 4 (el título)

`ovl0_255a_0708` con 4 (`OVL0::035ca8`), en `core/pop2dos/titleScene.cpp`:
paleta negra, la música 25016 si la 25011 ya no suena, el cielo (color 0x10)
con tres nubes quietas (25000: 0x140-0x142), y la animación 25012: 200
cuadros de 7 ticks con las nubes que pasan, en la ventana de las filas 83 a
199. Su función (`OVL0::03a90e`): con el número 0 (al principio) guarda lo
que hay bajo el nombre, empieza el fundido a la paleta 25002 (un paso por
tick) y espera la marca 0x64; después de cada cuadro, según la marca: 0x65
dibuja «Prince of Persia 2» (0x138) y pasa a 0x72 (que lo redibuja en cada
cuadro), 0x66 lo borra cuando toca el cuadro siguiente (pasa a 0x78), 0x67
«The Shadow and the Flame» (0x139, pasa a 0x73), 0x68 lo borra, 0x69 empieza
el fundido a negro (pasa a 0x62).

### La escena 8 (el salón del trono)

`OVL0::0383c7`, también en `storyScene.cpp`: textos 17 a 30 del `STRL`
27000, imágenes 0x0d-0x2d del juego 27000, paletas 27005-27007, canciones
25012-25015, voces 27015-27026, el crujido de las puertas (30503) mientras
se abren en 16 pasos y el hechizo de Jaffar (10049).

### La escena 7 (la historia)

Hecha en `core/pop2dos/storyScene.cpp` paso a paso. Su música son los `SND`
25010 y 25011, y sus voces, del 27001 al 27014. Imágenes del juego 27000:
4 «presents», 5 «a game by», 6 la ciudad, 7 la partida del Sultán, 8 y 10
los amantes, 9 Jaffar, 12 el calabozo, 11 la boda. Paletas: 27001 a 27004.
Sin sonido duraba **4.058 ticks** (67,6 s); con la música y sus marcas,
5.743. La presentación entera (7, 4, 8): 11.899 ticks (3 min 18 s).

## El juego: niveles y habitaciones

### El bucle

`1000:00b2`: la presentación (`1000:01ca`); si se pulsó una tecla, nivel 1
(`DS:6b6c`); si no, una demostración (`1db8:0316`: la partida grabada 25, 26
o 27 de `PRINCE.DAT`, una tras otra). Luego `1e78:0006(nivel)`: 75 minutos
(`DS:5cd2` = 0x4b), 3 vidas (`DS:6b71`), y `1e78:0070`, el bucle de los
niveles: la escena de antes del nivel (`1289:000e`), cargarlo (`1a63:01f2`)
y jugarlo (`1e78:03ae`).

### El nivel en memoria

`1a63:02ee(n)`: el nivel *n* es el recurso 1999 + *n* (tipo vacío, 12.025
bytes) de `PRINCE.DAT` (con la palabra de la línea de órdenes de `DS:075a`,
2019 + *n*: otra serie, 2020-2033); se copia entero a `DS:2bb8`. Lo que se
guarda en una partida (`153b:0fba`): `2bb8` (0x3c0), `2f78` (0xf00), `441f`
(0xe80) y `52b1` (0x440).

| Dónde (DS) | Qué |
|---|---|
| `2bb8` + (h − 1) × 30 | Las 30 casillas de la habitación *h* (1-32): tipo (byte). `1f9e:0008(h)` deja en `DS:613c` y `613a` dónde están las de la habitación. |
| `2f78` + (h − 1) × 120 | Su modificador: 4 bytes por casilla. Bits 14-15 de la primera palabra: la casilla es de una pantalla dibujada (`CUST`). |
| `4374` + h × 4 | Sus vecinas: izquierda, derecha, arriba, abajo (`1790:0026`). |
| `43f8` | Cuántas habitaciones. |
| `43f9` | «JEFF». |
| `43fd` | La zona: 1 desierto (nivel 2), 2 templo (10-13), 3 cavernas (3-5), 4 ruinas (6-9), 5 tejados (1), 6 final (14). |
| `43ff` | El número del nivel. |

### El dibujo de una habitación

- `1790:0002`: vacía las listas (`DS:60f0`...) y dibuja la habitación
  (`1790:0122`): las filas 2, 1 y 0, y luego la fila de abajo de la
  habitación de encima (fila −1); en cada casilla (`1790:01ca`) las capas 0,
  5 y 11 (`1790:03dc`: la casilla de abajo-izquierda, la de abajo, la de la
  izquierda y la misma) y la de delante (`1790:0858`).
- Cada tipo de casilla tiene su función, en una tabla de la zona:
  `DS:045e` + zona × 2 → tabla de punteros lejanos (4 bytes por tipo),
  copiada en `DS:6188` (`1a63:0592`). Se llama con (capa, columna, fila,
  tipo, modificador). Cavernas en el overlay 4, ruinas en el 6, templo en el
  7; tejados, desierto y final en el 5 (casi todo con pantallas `CUST`).
- Las funciones apuntan piezas en dos listas de 0x14 bytes en el segmento
  `DS:26c6`: la de atrás (hasta 130, cuenta en `DS:60f0`, `1170:0124` y
  `019c`) y la de delante (hasta 100, desde +0xa28, cuenta en `60f2`,
  `1170:0220` y `0330`). `1170:0008` rellena una: juego de dibujos (AL: 4
  la zona, `DS:60e6` + juego × 2), dibujo, x = columna × 32 (`DS:0d26`, la
  −1 en −32), y = fondo de la fila (`DS:0d40`: 66, 129, 192; la −1 en 3) −
  alto del dibujo, más el desplazamiento de la pieza: `PIEC 3500` de la zona
  (`DS:1090`), 19 bytes por pieza: un byte (prioridad) y dibujo, dx, dy.
- `1790:0b78(lista)` las pinta (`1790:0bfc`, la 3 con `1790:0ee0`), con su
  modo (`1790:11ae`).
- Juegos de dibujos: el 4 es `SHPL 3500` del `.DAT` de la zona
  (`1a63:00a2`, colores 0x3ff0; tejados 0x7ff0, final 0xfff0).
- Dibujos de recambio (`1a63:0122` → `2e99:0288`): por cada grupo *g* (0-7)
  con su palabra de `DS:4400` + *g* × 2 distinta de cero, los dibujos
  `DS:06ec[g]` a `DS:06fc[g]` del juego 4 se toman de `SHAP 3700` + índice.
  Cavernas (3-5) usan los grupos 0, 1, 4 y 7; ruinas (6-9), 2 y 3; templo
  (10-13), 0, 3, 5 y 6. `1170:0dc8` los recarga igual si se purgan.
- Tablas del programa que usa el dibujo (se leen del `PRINCE.EXE` del
  jugador, `ProgramData`): x de cada columna `DS:0d26`, fondo de cada fila
  `DS:0d40`, rectángulo de la habitación `DS:097e`, y las de cada zona.
- Dos pasadas (`1e78:0430`): la entera (`DS:610e` = 1, el recorte es toda
  la habitación) y la segunda (`610e` = 0, `1790:12f4`), que solo redibuja
  las casillas marcadas por lo que se mueve; para ver la habitación quieta
  basta la primera.

### Las funciones de cada zona

| Zona | Tabla (DS) | Overlay | Segmento |
|---|---|---|---|
| Desierto | `14a2` | 3 | `2bda` |
| Templo | `197e` | 7 (las puertas, 5) | `2d56` |
| Cavernas | `16b8` | 4 (y 11, 12 en el nivel 5) | `2c9e`, `2fcd` |
| Ruinas | `1880` | 6 (las puertas, 5) | `2c80` |
| Tejados | `13f8` | 2 | `2bda` |
| Final | `1ad8` | 8 | `2bda` |

Las funciones de cada tipo están en `cavernTiles.cpp`, `ruinTiles.cpp`,
`templeTiles.cpp` y `custTiles.cpp`, cada una con su dirección. Las
puertas (tipos 12 y 13) de ruinas y templo: `OVL5 03c250` / `03c3d6`.
El tipo 22 de todas: `1790:2788`; el suelo que cae (10): `1790:2394`.

### Las pantallas dibujadas (`CUST`)

- `14b3:027a`/`02be`: si alguna casilla tiene los bits 14-15 del
  modificador, la habitación usa el `CUST` (habitación + 159) × 25 de la
  zona; `14b3:0398` pone a cada dibujo su parte visible en la pantalla
  (desplazada a su esquina y dentro del dibujo; vacía: todo).
- Esos bits dicen en qué capa se dibuja la casilla misma (`1790:03dc`: si 0,
  si es la capa o si son 2 y la capa 5; `1790:0858`, delante: si no son 3).
- `1790:0624`: los dibujos de las capas 0 y 5 antes de la primera casilla
  (fila 2, columna 0), los de la 1 tras la última de delante (columna 9,
  fila 0). Los de la capa 11 los ponen las funciones de las casillas.
- `1790:0712(AL = dibujo, DL = capa)`: añade un dibujo si es de esa capa:
  los de las capas 0, 5 y 11 en la lista de atrás, los demás en la de
  delante, recortados por `DS:60de`. En los tejados (habitaciones distintas
  de 15, 16 y 19) algunos de delante pasan atrás si el príncipe está cerca.
- `14b3:007a(casilla, dibujo)`: el dibujo llevado al sitio de la casilla
  (`14b3:0108`: y + (fila + 1) × 63, x + columna × 32), en su capa.
- Al entrar o salir de una habitación `CUST` (`14b3:0714`, tabla
  `DS:02fe` por el byte 1 de su cabecera) el juego cambia colores con
  `1790:2b1c(paleta, cuántos, desde, recurso)` (`PALS` del `.DAT`): el
  puerto de los tejados (habitaciones 15, 16 y 19, `OVL2 03bec8`), los
  grupos de habitaciones del final, la habitación 10 del nivel 5, la 27 de
  las ruinas y las del templo.

## El juego: el príncipe

Es el motor del primer juego crecido: las mismas funciones (con más casos),
los mismos números de secuencias, cuadros y sonidos. Los nombres de SDLPoP
sirven de guía; el código es el de este `PRINCE.EXE`.

### Un cuadro

- `1e78:0504`: el bucle; `1e78:0ba6` pone los ticks del cuadro (5; 6 con la
  espada, `DS:5b46`), `1e78:05e0` el paso y `1e78:0a30` el dibujo.
- `1e78:05e0`, en orden: `1b52:1a52`, `1b52:0006`, `OVL10 03f3f0`,
  `OVL1 035bfa`, `1e78:0ff0`, el príncipe (`1e78:0692`), los demás
  (`1e78:07ec`), `OVL1 0370f8`, `OVL1 036b72`, `1dee:0164`, `1e78:0db4`,
  `1e78:11e2`, la vida (`1000:1008`), salir de la habitación
  (`OVL1 03623a`) y la habitación que se ve (`1000:0e72`), `OVL1 036160`,
  el tiempo (`1000:0d5a`).
- `1e78:0692` (el príncipe): `12dc:1d60` (Kid → Char), `12dc:0294`, las
  teclas (`12dc:10e8`), la secuencia (`12dc:03aa`), caer (`08e4`, `091c`),
  el dibujo y sus lados (`1170:09b6`, `OVL1 03a8ae`), chocar con el rival
  (`1e78:0e94`), paredes (`OVL1 039efc`, `03a2dc`), rejas (`OVL1 03ac48`),
  la acción (`1b52:06f2`: caer, el suelo, agarrarse), botones
  (`1b52:0758`), trampas de cada zona y los suelos golpeados (`1e78:0e50`).

### Los personajes

64 bytes cada uno: Char en `DS:5ab6`, el rival en `5af6`, el príncipe en
`5b36`, los de la habitación en `5b76` + 64 × *i*. `+01` dirección (0
derecha, −1 izquierda), `+02` x, `+04` y, `+06` quién (0 el príncipe), `+07`
cuadro, `+09`/`+0a` columna y fila, `+0b` acción, `+0c`/`+0d` velocidad en
el aire, `+0e` habitación, `+0f` repetir, `+10` espada, `+11` vivo (< 0) o
cuadros desde la muerte, `+12`/`+13`/`+14` vida, máximo y cambio del cuadro,
`+15` posición en la secuencia, `+17` secuencia, `+19` la última empezada,
`+1b` rectángulo, `+24` estado especial.

### Secuencias y cuadros

- `SEQUENCE.DAT`: recursos `SEQS` (número = secuencia), palabras. Las
  órdenes de `12dc:03aa` (negativas): −24 efecto, −23 repetir el cuadro,
  −22 una secuencia u otra (`2f2e:008c`), −21 estado, −19 al suelo, −18,
  −17 se va, −16 siguiente nivel, −15 sonido, −14 coger, −13/−12 golpear el
  suelo, −11, −10 saltar con la pluma, −9/−8 velocidad en el aire, −7
  acción, −6 dy, −5 dx, −4/−3 fila, −2 girar, −1 saltar a otra secuencia;
  positivas: el cuadro.
- La tabla de cuadros del príncipe: 7 bytes por cuadro (dibujo, espada, dx,
  dy, banderas; las 5 de abajo, el peso) en `306e:0000`, el trozo de datos
  (`DS:−0x2940`). `12dc:02ac` la lee.
- Columnas: `12dc:1010(x)`: (x − 4) / 32 − 4 (−5 si x < 0), el resto en
  `DS:6b70`; `12dc:0ffc(x)` = `1010(x − 14)`. `DS:0d06`: el lado izquierdo
  de cada columna (130 + 32 × c); `DS:0d40`: el suelo de cada fila.

### Las teclas

`1000:1178`: `DS:5cd4` (−1 izquierda, 1 derecha), `5cd5` (−1 arriba, 1
abajo), `5cd6` (−1 Mayúsculas, −2 Control). `12dc:13b8` las pasa a
`DS:6122`-`6126` (adelante, atrás, arriba, abajo, Mayúsculas: 0 suelta, −1
pulsada, 1 ya usada); `12dc:12ca` las da como si mirara a la izquierda.
`OVL1 03804c` elige por el cuadro: de pie `038644`, girando `03899a`,
empezando a correr `038e08`, corriendo `038ae6`, saltando arriba `038e26`,
colgado `03904a`, agachado `038400`.

### Paredes, caídas y habitaciones

- `OVL1 039efc`: para la fila de Char y las de arriba y abajo, en qué
  columnas sus lados han entrado en una pared (`03a1cc`, con `03a148`: qué
  casillas paran y sus bordes en `DS:0d48`/`0d52`); `03a2dc` lo empuja
  fuera (`03a4b2`) y choca (secuencias 0x2e/0x2f) o cae.
- `12dc:09f8`: sin suelo bajo el peso → `12dc:0aaa` (empezar a caer, la
  secuencia por el cuadro). `OVL1 037c56`: caer; `037db0`: aterrizar (menos
  de 22: suave; menos de 33: herido; más: muerto). `12dc:0e28`: agarrarse
  con Mayúsculas.
- `OVL1 03668e`: por qué lado sale (0 izquierda, 1 derecha, 2 arriba, 3
  abajo) y `036604` lo pasa a la vecina (±320 en x, ±189 en y); sin vecina
  abajo, muere (`03623a`).

### El dibujo durante el juego

No se dibuja la habitación entera cada cuadro: `1790:01e4` dibuja solo las
casillas marcadas, encima de la pantalla como estaba. Por cada personaje
(`1170:0c04`): su rectángulo (`12dc:1846`), cortado por arriba en el suelo
de encima salvo si las casillas de arriba están abiertas (`12dc:15ae`, con
`1790:28d4`: tipos 0, 9, 0x21, 0x23, 0x1b, 0x25), y después
`1b52:0f5a(rect, 0f16)` marca para volver a dibujar **las piezas de delante
de todas las casillas que toca ese rectángulo**, recortadas a él; `1790:01e4`
las pinta en la lista 1, después de los objetos (lista 3). Filas tocadas:
de (arriba − 3) / 63 a (abajo − 3) / 63; columnas: x >> 5. Las piezas de la
capa 2 (delante de todo) van aparte (`1790:14d4`, `16ae`).

### Lo que se mueve: casillas animadas

- `DS:6670` cuántas (hasta 0x14) y en `6676` cada una con 4 bytes: casilla,
  habitación, estado (con signo; negativo: acabada), tipo. `1b52:0006` las
  recorre cada cuadro y `0096` llama a la de cada tipo con el modificador
  en `5cf0`: reja 4 (`0910`; la del desierto en su overlay), botones 5, 6 y
  0x22 (`16bc`), burbujas de poción 0xa (`088c`), suelo que se suelta 0xb
  (`1744`), puerta de salida 0x11 (`0c66`), antorchas 0x13 y 0x20 (`08d0`).
  `1414` añade una o cambia su estado; `2598` la busca; `2620` mira si se ve.
- Al entrar en una habitación (`1000:0b78`): pociones (`1160`, burbuja al
  azar), antorchas (`13c0`, llama al azar: 8 en las cavernas, 3 en lo demás)
  y otros tipos de cada zona; también la columna 9 de la de la izquierda y
  la fila 0 de la de abajo.
- Reja: pasos por estado en `DS:0776` y caída en `076c`; puerta de salida:
  `0764`. Al empezar el nivel la puerta de la habitación de salida se cierra
  (`1e78:034a`, estado 4).
- Botones: los enlaces en `DS:3e78` (5 bytes: habitación, casilla, tiempo,
  ?, siguiente; 0xfd acaba). `15d4` al pisarlo (tiempo 5, `10e0` dispara
  sus enlaces), `16a0` sujeto (tiempo 0x1f), `16bc` cuenta. `12cc`: el
  enlace de una reja (`11a6`) o de la puerta de salida (se abre). En las
  cavernas los botones 0x22 son de su overlay (`OVL4 03bda0`): abren una
  losa cerrada y bajan una abierta; un suelo caído encima la sujeta
  (`1b52:1f42`).
- Suelos que caen: `184e` tiembla, `18b0` golpe (bits 4-5 cuentan, 6
  tiembla), `191c` golpea una fila, `1744` cuenta y lo convierte en un
  objeto que cae (`17fc` quita la casilla). Los que caen: `DS:293e`, 13
  bytes cada uno, hasta 30 (x, y, habitación, velocidad, tipo, fila,
  dibujo); `1a52` los mueve, `1b7c` cae, `2342` golpea al príncipe
  (`OVL1 039dc0`: un punto de vida, secuencia 0x34), `1c7e` al llegar abajo
  (pulsa botones, deja cascotes 0xe). Se dibujan con `1790:1dba` según la
  zona (dibujos del juego 4).
- Entrar por la puerta de salida: `OVL1 038802` (arriba, si la puerta está
  abierta y no es la de entrada): secuencia 0x46, las escaleras.

### La barra de abajo

- Frascos del príncipe: `1790:24ea(máx, vida)`, dibujos 0xd8 (lleno) y 0xd9
  (vacío) del juego de dibujos 2 (`KID.DAT`), en la fila 0xc1 cada 8 puntos
  desde x = 2. Con un punto de vida el primero parpadea (`1000:0f38`). Los
  del rival: `1790:25d4`, desde x = 0x134 hacia la izquierda, dibujos 0x83 y
  0x84.
- Mensajes: `1790:204c` los pasa a mayúsculas y los escribe centrados en el
  rectángulo `DS:098e` (193, 98, 202, 235) con la fuente `FONT 100` en el
  color 15 (fila 0: `PALS 10` de `PRINCE.DAT`, amarillo). Se ven 0x18
  cuadros (`DS:5cda`, `5cdc` su tipo) y `1e78:0ab8` los borra.
- Tiempo: `1000:0d5a`: un minuto cada 0x2cf cuadros mientras vive; se
  enseña cada 5 minutos, en los 5 últimos y, en el último, cada 12 cuadros
  (textos en `DS:099c`-`09ca`). La barra espaciadora lo enseña (`1000:0528`,
  `DS:5cd0`).
- Muerto (`12dc:1144`): 7 cuadros después, «PRESS BUTTON TO CONTINUE»
  (`DS:09dc`) en todo el ancho (`1790:20a4`), tipo 600: los últimos 120
  cuadros parpadea (4 de cada 12) y al acabar vuelve a empezar el nivel. Sin
  tiempo, el fin de la partida (`1e78:123e`).

### Coger cosas

- `OVL1 038c0c`: con Mayúsculas, de pie o agachado, una poción (0xa) o la
  espada (0x16) en su casilla o delante. `038c7e`: primero se agacha donde
  la alcanza; agachado, la coge: espada secuencia 0x5b, poción 0x4e
  (beber). `12dc:1548` guarda qué cogió (`DS:27c0`: el tipo de la poción, −1
  la espada) y deja suelo.
- La orden −14 de las secuencias (`12dc:04ec`) hace el efecto
  (`12dc:1954`): 1 un punto de vida; 2 un frasco más y todos llenos
  (`1000:0f16`, hasta 12); 3 caer como pluma (`1000:13c4`, 0xe4 cuadros);
  4 pantalla del revés (`1000:139c`, 0x438 cuadros, `2e76:01a6` antes y
  después de enseñarla); 5 veneno (un punto menos; si está del revés, la
  endereza); 6 la que abre (secuencia 0x6f).


## El juego: guardias y espadas

- Cada habitación guarda hasta 5 personajes en los bytes del nivel (`DS:43ab + habitación * 0x74`: cuántos, y 0x17 bytes cada uno: casilla, x, dirección, **habilidad** (+4), secuencia y paso, **color** (+9, paleta `PALS 750` número color − 1), espada, vida, tipo, vida máxima). El tipo del nivel (`DS:441e`) da el personaje (tabla `DS:0096`) y su archivo (`DS:0672`: GUARD, FLAME, SKELETON, HEAD, BIRD, JINNEE).
- Al entrar en una habitación, `OVL1 035214` los saca a las casillas `DS:5b76 + n * 0x40`; al salir, `OVL1 036302`/`03567c` los guarda (los vivos empiezan de nuevo).
- Cada cuadro (`1e78:05e0`): `1e78:0ff0` (quién ve al príncipe: `+0x23`), el príncipe, los guardias (`1e78:07ec`: su mente `355a:1474` y `control()`), los golpes (`OVL1 0370f8`) y las heridas (`OVL1 036b72`), y `1000:1008` aplica la vida perdida (`+0x14`) de todos; `1e78:0ba6` la borra en el cuadro siguiente.
- La mente de los de espada (`OVL1 036adc`, `OVL10`): con la espada, `03ec04` mira la distancia (`12dc:1c78`) contra las de `OVL1 037376` (cerca, lejos). **Ghidra cambia las dos en `03e7f0`**: el guardia golpea cuando está más cerca que la distancia *lejana* (el ensamblador lo deja claro: `[BP-2]` es la que llega en AX). Avanzar, parar y golpear dependen de tablas por habilidad (`DS:1c16`, `1be6`/`1bfe`, `1bb6`/`1bce`) y de los temporizadores `DS:68ec`, `68ee` (tras herir, `DS:13d0` por habilidad) y `68f0`.
- La espada: Ctrl da `controlShift = -2` (desenvainar o golpear; Mayúsculas, −1, manda). `OVL1 0397ba` y `039a76`: golpear (0x4b el príncipe, 0x3a los guardias), parar (0x3e), avanzar (0x38 / 0x56), retroceder (0x39), envainar con abajo. El golpe llega en el cuadro 0x9a; parado si el otro está en 0xa1/0x96 de frente.
- La espada se dibuja con `FRAM 1000` de `PRINCE.DAT` (`1200` en los niveles 7 y 8, `1a63:0544`): 4 bytes por cuadro de espada (dibujo del juego 0, x, y).
- La estrella del golpe (`1170:0a8e`): tras dibujar a quien tiene la acción 99 (golpeado), o `+0x24` = 8 (le cayó un suelo encima), se dibuja el dibujo 0xda del juego del príncipe (`KID.DAT`), movido según su cuadro y su tipo (el príncipe 15 hacia arriba y 10 hacia delante; los demás 11 y 7). Dura lo que dura la acción 99: 3 cuadros.
- Los dibujos de más de cada tipo de personaje (`1a63:09e4`): tablas `DS:06bc` (el primero de cada grupo) y `DS:06d2` (el último), acabadas en −1. Los guardias (tipo 0): 31-46, 47-57, 58-73, 74-85. Un grupo se carga de `SHAP 850 + n` si el nivel lo usa (sus palabras `DS:4410-4414`; el cuarto, solo el tipo 7 y el nivel final); si no, esos dibujos no existen.
- Seguir al príncipe (`OVL1 036302`): al salir él por un lado, cada guardia o se guarda en su habitación (`03567c`) o va con él a la vecina (`035850`: su sitio movido una habitación con `036604`, al final de los registros de la nueva). Van con él: algunos moribundos, los que ya están en su nueva habitación (`0364ea`, la habitación de su sitio), los tipos del príncipe y, vivos con la espada (o los que vuelan), si caben (menos de 5) y están cerca del lado por el que salió (izquierda: x < 0xd0; derecha: x ≥ 0x173; arriba: fila < 0; abajo: fila ≥ 3). Uno que se guarda fuera de su habitación pasa a la de su sitio.

- Los que llegan (`OVL1 035bfa`, cada cuadro tras `1b52:0006`): tabla de la habitación en `DS:528f + habitación * 0x22`: [0] cuántas entradas, [1] habilidad; entradas de 10 bytes desde +4: [1] máximo a la vez, [2] fila, [3] columna, [4] temporizador, [5] su recarga, [6] byte +38, [7] otra fila, [8] los que quedan, [9] vida (`& 0xf`) | 0x80. `035e16` el sitio pendiente, `035ea8` si se permite (`1b52:14c2`, la primera pared), `035c50` lo crea (x de `DS:0d02`/`0d0a` según la columna, secuencia 0x54, o 0x5a con la espada si está cerca del príncipe). Al entrar en una habitación sin nadie pero con entradas, `035214` carga los dibujos del tipo del nivel.
- La canción de la victoria (`1dee:0068`, desde `12dc:1258` con `+0x11` ≥ 6): 0xd1 el tipo 2, 0x93 el 7/8, 0xc0 el 10, 0x4a los demás (si el príncipe vive y nadie más le pelea, `039994`, ni vienen más, `035e16`; no en los tejados).

## El juego: los personajes especiales

- La mente por tipo (`OVL1 036a14`, tabla en `CS:18a8`): 1 `036ac8`; 2, 3, 5, 9 los hombres (`036adc`); 4 y 10 `3e49:10cc`; 6 `3bda:0694`; 7 y 8 `3e49:0e0a`; 11 `3e49:11da`. El segmento `3e49` es un overlay distinto según el nivel: `OVL10` (cavernas, templo, tejados, final) o `OVL9` (ruinas: las cabezas). Mismo desplazamiento, funciones distintas.
- **Esqueletos** (`OVL10`): el registro usa +0x11 (estado: −1 decoración, 0 tumbado, 1 de pie con la espada), +0x13 (temporizador, palabra) y +0x16 (cuántas veces debe ver al príncipe, `03f6b0`: 3 si +4 es 0, si no (+4 + 1) % 2). `03f7b8` al entrar: secuencia 0x70 (el primero con estado 0) o 0x77, apartado del borde. `1e78:05e0` llama cada cuadro a `03f3f0` en las cavernas (o si el primero de la habitación es una llama): si ve al príncipe (`03f2da`: en su fila, a 4 casillas, 8 en `03f688`, sin paredes, rejas cerradas ni suelos sueltos entre medias), `03f89e` decide: levantarse (0x58, tipo 4, la espada, vida máxima de +0x10) o esperar un poco (temporizador 15-45) y temblar (0x70). `03f55c`, su mente: tumbado, baja el temporizador; de pie, si el príncipe lleva muerto más de 4 cuadros se deshace (`03f5f6`: 0x78, sonido 0x4c, 120 cuadros); al acabar de levantarse (cuadro 0xb1) se vuelve hacia él (`03f968`); si no, la de los hombres.
- Llamas (tipo 10): `035214` las pone en 0x69 (en el suelo) o 0x6a (de pie, con la espada); `03f3f0` fuera de las cavernas convierte a los tumbados que ven al príncipe en llamas (0x6a). Su golpe, `03fa10`; al morir, `03fa5c` (canción 0xc0).
- Los guardias muertos (`03e4e2`, cuadro 0xb9): una pose según su número (`03e512`: 0xbf-0xc2 en el templo, 0xc3 fuera del final).
- **Cabezas** (`OVL9`, niveles 6-9, tipo del nivel 5): sus dibujos se cargan al empezar el nivel (`1a63:01f2` → `1a63:087e`; `1a63:0066` no carga nada en los niveles de tipo 5 y 6). `03e8aa` al entrar: los tipos 7 y 8 colgados en su columna mirando a la izquierda (0x82); el 11, 0xaa o 0xaf con la espada. Su mente (`03f29a`) es una máquina de estados en +0x11 (0 quieta, 1 vuela hacia él, 2 vuelve, 3 muerde) con el camino libre de `03e554`; sin traducir aún.

## El juego: el sonido (`1dee`)

- `1dee:01c6(n)` pide un sonido: se queda el más importante del cuadro (rango en `DS:0d5c + n * 3 + 1`, menor es más importante), salvo si suena la música de la pluma (`DS:5d36`) o lo pide la sombra. `1dee:01a8(n)`: la canción, la primera del cuadro.
- `1dee:04d0`, al final del cuadro: si `1dee:0582` deja (un sonido de tipo 0 no se corta; de tipo 1 lo corta otro más importante; de tipo 2, uno igual), para el que suena y toca el nuevo (recurso 10000 + n de `DIGISND.DAT`; las canciones, de `MIDISND.DAT`).
- Las secuencias piden sonidos con la orden −15 (`12dc:0716`): 1 son los pasos (alternan 0x17 y 0x18, no en los tejados), 0x10f una canción.
- Sonidos: 1 grito al caer, 0xb agarrarse, 0x11 aterrizar (0x10 herido, 0 muerto), 0x13 sacar la espada, 0xd golpe al aire (0xc1 el tipo 10), 0xe herido el príncipe, 0x15 los guardias (0x48 el tipo 4, 0x56 los que vuelan, 0x46 el 11), 0xc choque de espadas (`1dee:0164`), 10 suelo encima, 3 botón, 0x14 suelo que tiembla, 2 suelo que se rompe, 4-9 y 0xf rejas, 0x1f reja que cae sobre él. Canciones: 0x65 vida (pociones 1 y 2), 0x69 la pluma, 0x99/0x9a la pantalla del revés, 0x97 la espada, 0x1b la puerta de salida, las de la muerte por su clase (`DS:0886`). Cada canción del juego se pide en un momento concreto (`CallersOf.java 1dee:01a8` las lista todas); la música de fondo de los niveles es otra cosa, abajo («La música de los niveles»); las de las zonas van en sus overlays (`OVL14` la espada del nivel 8, `OVL11`/`12` el nivel 5, `OVL13`, `OVL8`...).

## La demostración y lo que va entre niveles (2026-12-22)

- `1000:01ca`: escenas 7, 4 y 8; si ninguna se corta con una tecla, `1db8:0316` elige la grabación (`DS:2ad8`: 25, 26, 27 y otra vez), `DS:2ba8` = 1, y `1e78:018e` juega su nivel. Una tecla en la demostración (`DS:2baa`) lleva al nivel 1 sin escenas ni parar la música.
- La grabación (PRINCE.DAT, tipo 0): byte nivel, palabra cuadros, palabra bytes de teclas; luego por cada cuadro en que cambian: palabra cuadro, byte cuántos y de cada uno byte hueco (5 el príncipe) y palabra teclas (2 bits cada una para adelante, atrás, arriba y abajo, la tecla + 1; 5 bits Mayúsculas + 2). `1db8:0064` las pone tras la mente (`12dc:1258`) o el teclado (`12dc:12ca`); `1db8:000c` la acaba cuando `DS:5d04` (los cuadros, contados al empezar a dibujar, `1e78:0a30`) llega a su total.
- `1289:0120`: la escena del nivel que acaba (1 → escena 9, el barco; 2 → 100; 3 → 10; 5 → 1; 9 → 2; 13 → 3).
- `OVL2 2bda:058a` (casilla 0x27 de los tejados): la ventana rota, su modificador de 1 a 11 (los cristales, dibujo 31 + cuenta) y el sonido 0x31 al primero.
- `1a63:07ce(área)`: los colores del príncipe, KID.DAT PALS 25001 número área − 1, en la fila 1 (desde `153b:02d4`).
- `OVL10 03eaf8`: el guardia de ronda (cuadros 0xc0 y 0xc4, `+38` ≥ 1) cuenta los huecos de delante: hasta 3 los salta (`039366` con la secuencia 100), 4 a veces (`2f2e:008c(+38 − 1)`), 4 o 5 si su registro va a otra fila; si no, vuelve a vigilar (0x65).

## La música de los niveles (2026-12-22)

No es una canción larga: son **piezas cortas de `MIDISND.DAT`** (de 5 a 25 segundos) que el juego encadena, una detrás de otra, elegidas al azar según el sitio donde está el príncipe. Por eso no sale comparando el sonido de un vídeo con cada canción entera.

- Estado en `DS:2b98` (`1dee:02ac`, solo al arrancar el programa): byte encendida (`DS:2085 & 2`, la música de la configuración), byte sección (−1: una canción propia) y palabra la pieza o canción que suena.
- `1dee:03cc(DS:2b98)`, cada cuadro, en `1e78:0a30` justo después de los sonidos (`1dee:04d0`), si el príncipe está en una habitación:
  - `1dee:0700`: ¿toca otra pieza? No si está muerto (`+11` ≥ 0) o si `1dee:0696` lo impide. Sí si no suena nada. Si suena: una canción propia (sección −1) sigue hasta acabar; si empieza una pelea y la sección no es la de pelea, se corta ya; si la pelea acaba y no llegan más guardias por esa fila (`OVL1 035e16`), también; si no, sigue.
  - `1dee:0696` lo impide: el príncipe muerto, la canción propia de la zona sonando (`1dee:0284`: 0x1e el templo, 0x1d las ruinas, 0x1c las demás, ninguna el desierto), en el tipo de nivel 2 el primero de la habitación en las secuencias 0x58, 0x66 o 0xd8 en las habitaciones de `03f688`, la habitación 0x10 del nivel 9 y la 9 del nivel 8 pasada la columna 7.
  - Pelea (`OVL1 039994`): el príncipe no en el aire (acciones 3, 4), ni con la secuencia especial 0xd, ni muerto; uno de su habitación vivo que lo ve (`+23` > 0), no del tipo 11 (los voladores 7 y 8, solo con su registro `+11` en 1 o 3).
  - Piezas propias (`1dee:0606`): pelea en el nivel 5 en las habitaciones 7, 10 o 12 → 0x40; pelea con el tipo 12 → 0xc6, con el 10 → 0xc7; el príncipe del tipo 1 con más de 2 de vida → 0x3c; nivel 13, habitaciones 4 y 0x1d → 0x3d.
  - Si no: la sección es la de la casilla en el **mapa del nivel** (`DS:56d3` + habitación × 30 + fila × 10 + columna: un byte por casilla) o, en pelea, la de la zona (`DS:093a`). La pieza: la primera de la sección (`DS:091e` + zona × 2 → tabla de palabras) más `2f2e:008c(cuántas)` (`DS:092c`), de 0 a «cuántas» incluido; si es la misma que sonaba, la siguiente (si era la última más uno, la primera). Empieza con `1dee:053c`.
- Las zonas: tejados (5) una sección, piezas 0xf6-0xf9, sin pelea; templo (2) 0xd2-0xe1, 0xe2-0xf1, pelea 0xf2-0xf5; cavernas (3) 0x6b-0x7a, 0x7b-0x8a, pelea 0x8b-0x8e; ruinas (4) 0x9b-0xaa, 0xab-0xba, pelea 0xbb-0xbe; desierto y final, ninguna.
- `1dee:0826`: una canción de la otra línea (`1dee:01a8`: la muerte, una poción...) que sea MIDI pasa a ser la de la música (sección −1) hasta que acaba.
- Los recursos `SND` llevan su tipo en el primer byte: 0 altavoz, 1 digital, 2 MIDI; con el bit 7, **se repite** al acabar (en `MIDISND.DAT`: 0x21, 0x3c, 0x3f, 0x6a, 0xfb, 0xfd, 0xff, 0x107, 0x10c-0x10e).

## El barco del nivel 1 (2026-12-22)

El nivel 1 acaba en el puerto (habitaciones 15, 16 y 19, de derecha a izquierda; el barco en la 19). Todo está en el overlay de los tejados (`OVL2`, cargado en `2bda`):

- Casilla 0x26 de la habitación 19 (casilla 0): el barco. Al mostrarse la habitación entra en la lista de lo que se mueve (`1000:0c0e`, como las demás de las zonas) y cada cuadro `2bda:08a2` suma 1 a su modificador (`DS:37e8`, el de la habitación 19, casilla 0) hasta pasar de 0xb0; su dibujo (`2bda:0976`) va x = −modificador hacia la izquierda: el barco zarpa al entrar.
- Agarrarse (`12dc:0ecc`): en los tejados, si no hay saliente, también `2bda:0aba`: habitación 19, a la izquierda de x 0xd0, mientras el barco ha avanzado menos de 0x20.
- Colgado del barco (`2bda:0ae2`: habitación 19, x < 0xd0, acción 2 o 6 o cuadro 0x50): con Mayúsculas no se suelta (`OVL1 03904a`); con arriba sube con la secuencia **0x3b** (`OVL1 0390f0`), que trepa a la cubierta y lleva la orden −16 (el nivel siguiente); mientras sube no se cae (`12dc:09f8` con `2bda:0aa0`).
- El paso propio de la zona (`1e78:11e2`, tabla `DS:0654` + zona × 4; los tejados `2bda:0232`): cada 3 cuadros, con el puerto a la vista, giran los colores del agua (`2e76:0048`: 0xe6-0xe8, 0xe9-0xeb, 0xec-0xed); el príncipe colgado del barco o subiendo va con él un píxel por cuadro, y en el cuadro 0x95 de la subida suena la canción de la zona (`1dee:001c` → 0x1c). Además, los que caen al agua del puerto salpican (`2bda:0068`, `03c110`: sonido 0x30), aún sin hacer.
- Salir por la derecha de la habitación 15 no cambia de habitación (`2bda:0240`): pasado x 0x201 el príncipe pierde la vida poco a poco.

## Otros detalles del juego (2026-12-22)

- `12dc:15ae` / `12dc:1a64`: no se dibuja el cuerpo (su rectángulo `DS:1f12` a cero; la espada sí) de los especiales 4-7, 0xa y 0xc, y en los tejados de los muertos fuera de las habitaciones 0x13, 0x10 y 0xf: el guardia muerto desaparece.
- `3e49:00fc` (`OVL10 03e58c`): un guardia que muere de una estocada cae hacia atrás (secuencia 0xb9, 8 hacia atrás) en los tejados o en las habitaciones 0x13/0x10, o si detrás hay hueco; si no, cuando su habitación tiene registros de guardias por venir con el bit 7 de `+9` (`OVL1 036004`), al azar (`2f2e:008c(3)` ≤ los muertos) o si hay otro muerto en su casilla; nunca de espaldas al rival ni sobre las casillas 3, 4 u 8.
- Los gritos (`1dee:0030`, con `AL` = una habitación): el príncipe grita al caer salvo en los tejados con el puerto (15, 16, 19); en los tejados un guardia que cae fuera de las habitaciones grita todo el camino (`12dc:0d1e`: el sonido 0x19 otra vez cuando acaba) y abajo suena el golpe (0) y muere, salvo en el puerto.
- `DS:5cc4`: con la espada, el príncipe **se da la vuelta solo** hacia el rival que tiene detrás (`OVL1 0397ba`). Vale 1 al empezar cada nivel (`1e78:01a4`); Mayúsculas y atrás lo cambian.
