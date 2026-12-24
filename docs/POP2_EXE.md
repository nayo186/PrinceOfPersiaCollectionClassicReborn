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
- **Cabezas** (`OVL9`, niveles 6-9, tipo del nivel 5): sus dibujos se cargan al empezar el nivel (`1a63:01f2` → `1a63:087e`; `1a63:0066` no carga nada en los niveles de tipo 5 y 6). `03e8aa` al entrar: los tipos 7 y 8 colgados en su columna mirando a la izquierda (0x82); el 11, 0xaa o 0xaf con la espada. Su mente (`03f29a`, en `playHeads.cpp`) es una máquina de estados en el registro: +0x11 el estado (0 quieta, 1 vuela hacia él, 2 se aleja, 3 muerde), +0x12/+0x13 la columna y fila adonde va (o las mordidas), +0x14 una palabra (temporizador, o si lo ve), +0x16 si ya sonó su canción.
  - `03e554`: una línea de medias casillas desde la cabeza hasta el medio del príncipe; las paredes la cortan de lado y los suelos de arriba abajo. −1 cortada; si no es la más cercana al príncipe por su lado (`OVL1 035bd6`), 4; si no, el camino: 0/1 (izquierda/derecha, misma fila), 2/3 (abajo/arriba).
  - Quieta (`03f1ec`), en el cuadro 0x96 se balancea al azar (0x83-0x8a). Lo ve en uno de los cuadros de espera (0x96, 0xa5, 0xa6, 0x9e, 0xad) → `03efc4`: 0x8c, sonido 0x57, es su rival. Vuela (`03e944`): 0x8e de lado, 0x8f/0x90 arriba/abajo (`03eb64` dice si puede), 0x93 al lado; `03eef0` muerde (0x96/0x97, estado 3) cerca (más cerca si él tiene la espada) y suena 0x5a. Sin camino, va adonde lo vio por última vez (`03f080`); allí para (`03f038`: 0x8b en el medio de su columna).
  - Muerde (`03f116`): al final de cada mordida, otra mientras +0x12 < `DS:1b84`[destreza], al azar hasta `DS:1b90`; si no, se aparta (0x98). El daño lo hace la secuencia: `OVL1 037160` pone la acción 99 al rival cuando la cabeza tiene `special` 1 (y `DS:68f0` a 0), no por el cuadro.
  - Golpeada (`036c5a`): secuencia 0x99, 2 de daño (1 con la espada fuerte, `DS:5cba` 2); si le queda más, puede huir (`3e49:0f24`): si hay otra en la habitación y ninguna se aleja ya, al azar por su destreza, a 2 columnas o más antes de la primera pared detrás. Se aleja (`03ed94`): 0x99, 0x9f hasta su columna, 0xa0 y espera `DS:1b9c`[destreza] cuadros (o vuelve si él se acerca); su canción 0x92 una vez.
  - Al príncipe mordido: sin guardia (sin espada y sin el bit 0x40 del cuadro) retrocede (0x2d); en guardia, agachado (cuadros 0xf6-0x105), lo saca de la pared que tenga detrás o delante. **Sin espada (`5ac6` −1, el nivel 6) una mordida mata** (`036c5a`, primera rama).
  - Contra una pared en vuelo (`3e49:0816` desde `OVL1 03ad7e`): se da la vuelta (0x9d); muriendo, cae junto a ella (0xa4).
  - En una pelea se vuelve con 0x9c (`OVL1 039b76`), salvo en 0x9c, 0xa6 o mordiendo (`3e49:1106`).
  - `03e492`: con `special` 1 (mordiendo) su dibujo se pega a la cara del príncipe: el recurso sin nombre 755 de HEAD.DAT da (dy, dx) por cada dibujo del príncipe; mirando al mismo lado, dx = −((charid 7 ? 10 : 16) + dx + ancho de la cabeza), con charid 8 se suman 6 y con la cabeza mirando a 0 se cambia de signo; la cabeza queda en (dy, dx) más la posición del dibujo del príncipe.
- **Serpientes** (tipo 11, `3e49:11da` = `03f66a`): +0x11 es un temporizador (negativo: atenta). Atenta, si está levantada mirándolo y lo ve (`DS:5ad9` > 1) ataca (`03f6ba`: se levanta, 0xb0, sonido 0x47, y muerde, 0xad, a 13-45 de distancia); si no (`03f904`), se arrastra y espera en los bordes y paredes (0xa8, 0xab; 36-95 cuadros al azar) y luego se vuelve (`03f7f8`: hacia él si está entre sus paredes; 0xac, o 0xaa sobre el borde). Al guardarla (`0358ea` → `3e49:166a`) se apunta si esperaba o si se volvió en un borde. Matan de una mordida (daño 100) y mueren de un golpe. **En `035214` `DS:5ac7` no se borra antes de `03e8aa`**: vale el 0xff del anterior (vivo), y por eso la serpiente empieza atenta con la espada.
- Las mentes por tipo: tabla en `OVL1 036a52` (`CS:14b8` en el archivo): 7 y 8 → `2e49:0e0a`, 11 → `2e49:11da` (el overlay de las ruinas).

## El puente de cuerda del nivel 5 (`OVL12`, 2026-12-23)

- Habitaciones 7, 10 y 12 de las cavernas (el paso de la zona `2bda:0bea` llama a `2fcd:0000`). `DS:693c` cuenta los cuadros en que el príncipe y el rival están cerca sobre el puente; `693e` el estado (1-3 se rompe, −1 roto); `693f` por columna, la tabla caída (1 cuelga, 2 cae); `2b78` las tablas que crujen (bit n: columna n + 1).
- Las tablas (casilla 0x2c, fila 1 de la habitación 10, columnas 1-8): `2fcd:0742` las pone en marcha, `0588` las mueve (estado en los bits 4-5 del modificador, dibujo en los bits 0-3: `cavernKind44` dibuja 3 + eso); bajo un personaje se hunden (tabla `DS:1c87`) y crujen (`0454`, sonido 0x43).
- Con 0x3c cuadros de pelea encima, se rompe (`001e`): las tablas 7 a 3 caen como cosas que caen de tipo 0xb (`094a`, `08f6`, dibujo `0782` con las tablas `DS:1c90`, `1c9a`, `1cae`), sonido 0x44, canción 0x42.
- El esqueleto no sale del puente (`0286`, `023c`, `035e`, `03d2`, con sus ramas en la mente de los guardias).

## La llama azul del nivel 13 (`OVL13`, 2026-12-23)

- Sala 4 del templo (`CUST` 0x20). Al entrar, `2fcd:0510` carga los dibujos de sus entradas 0xb-0x26 en la fila de colores 14 (la que la sala llena con sus colores) y `PALS 2000` de `PRINCE.DAT` en la fila 3 (los de la sombra).
- La llama es la casilla 0x2b de la fila 1, columna 1 (modificador en `DS:310c`): `2fcd:040a` (su animación) pasa por sus 12 dibujos (0xb + n); con el bit 7, los del estallido (tabla `DS:1cc2`) hasta 0. `2fcd:0486` la dibuja.
- El paso del templo (`2c59:0fc4`) llama a `2fcd:0236` en la sala 4: en la fila 1, a x ≤ 0xec suena la canción 0x3d; a x ≤ 0xda el príncipe se quema (secuencia 0xe6, x 0xd2, daño 100, sonido 0x39, muerte 0x10, el estallido 0x85); esa secuencia acaba con la orden especial 0xc, y **así no hay sombra**. `1170:07f8` dibuja la llama sobre él en sus cuadros 0x132-0x13e (`2fcd:05fc`, por la tabla de la espada: dibujo 0x17 + su primer byte).
- **Si lo mata otro en esa sala** (el guardia pájaro): al salir «press button» (`1e78:0a30`) `DS:0996` pasa a 1, y `2fcd:0236` llama a `02e4`: un registro nuevo en la habitación en su sitio y un personaje de tipo 1 (la sombra: colores 8 = fila 3, un punto de vida, secuencia 0xe7, canción 0x3f). `0996` = −1: la cuenta de «press button» se para (`1e78:0a30`) y una tecla no vuelve a empezar el nivel (`1000:04fc` con `2fcd:03ca`).
- Su mente (`351b:1918` → `2fcd:0078`): corre a la izquierda y salta el foso (`039366`), se agarra y sube; ante la llama, la secuencia 0xe8 (la orden especial 0xd); en su cuadro 0x9a el estallido; en el 0x99, con 0xd, los colores de la sala en la fila 3 (la sombra azul); vuelve, se para junto al cuerpo (0x47) y en su cuadro de muerto (0xb9) `2fcd:0000`: el príncipe se levanta (0xe7) con toda la vida, la orden 0xd, la barra limpia; la sombra se va (`12dc:1ba2`) y suena 0x3c.
- En la sala 2 (`CUST` 0x1f, `2c59:0fb2`), entrar por la derecha (columna ≥ 9) toca la canción 0x5c.
- **Los colores de cada personaje** (`+34`, `DS:610b`): una fila de la paleta por bit (2: la del príncipe, 4 y 8: las dos de los guardias de la habitación, `OVL1 03605c`; 8 la sombra).

## La alfombra voladora del nivel 5 (`OVL11`, 2026-12-23)

- Sala 3 de las cavernas (`CUST` 0, registro `0x1ae`). Al entrar, `2fcd:0000`: `PALS 25303` del área (paleta 0) en la fila 2, la estructura `DS:2b76` (0x42 bytes: `+3c` los cuadros de vuelo, `+3e` estrellada) y sus 10 dibujos (`2fcd:002a`: `SHAP 25303-25312`, cargados con las filas del juego de dibujos del príncipe, `DS:60ea`, más la fila 2); la canción 0x21. Al salir, `0012`: los suelta, para el sonido 0x31, y `PALS 750` en la fila 2.
- La alfombra en el suelo es la casilla 0x12 (fila 2, columna 3): `2fcd:012a` (capa 0) la dibuja en y 176, x 85 (`DS:1c2e`) mientras `+3c` es 0.
- La trampilla del techo es la casilla 0x1b (fila 0, columna 6): `2fcd:06ee` dibuja el dibujo 2 + (modificador & 7) de su `CUST` en la capa 11; su botón (`1b52:12cc` → `2fcd:0786`) la abre si está en 0 y la cierra si está en 3 (nada si el botón ya estaba abajo, bit 0x800); `2fcd:0676` la mueve un paso por cuadro, con los sonidos 0x4e (abrir) y 0x4f (cerrar). `2fcd:06ce`: abierta si su estado es ≥ 3.
- Agachado sobre ella (`351b:3250`, en la sala 3 y sin las secuencias 0x11/0x14: la casilla 0x12 donde está o a su izquierda), `2fcd:05e8`: secuencia 0x80 (se sienta y sube), x 0x10c (0x120 mirando a la derecha), canción 0x22 si la trampilla está abierta, si no 0x23.
- En su cuadro 0x127 (`351b:2fd8` → `2fcd:04fa`): la primera vez la casilla desaparece (`1b52:17fc`: en la sala 3 del nivel 5, modificador 0xc000) y `+3c` = 1; arriba (y < 0x37) con la trampilla cerrada: `+3e` = 1, y 0x14, orden especial 0xa (no se le ve), secuencia 0x81, sonido 0x24, y en el cuadro siguiente daño 100 y muerte 9. Con la trampilla abierta la secuencia 0x80 acaba con la orden −16: el nivel siguiente.
- Su dibujo (`1170:07f8` → `2fcd:044a`, y `023a` al pintar la capa 0xd): el dibujo `1c32[paso]` + 25304 en el sitio del príncipe más `1c50[paso]` (dy, dx; 20 menos mirando a la derecha). Paso (`0360`): volando `(+3c / 2) % 9`; estrellada, `min(+3c + 8, 9)`. Cada cuadro `+3c` sube; estrellada, las paletas 0-7 de `PALS 25303` en la fila 2 (se apaga). El príncipe sube y baja con las olas (`1c46[paso]` en su entrada de dibujo, `DS:5d3c`).
- **Los dibujos propios del príncipe por nivel** (`1a63:06f0`): `KID.DAT` deja vacíos sus dibujos 223-300; once grupos (`DS:070c` el primero, `0722` el último, desde 0) se cargan de `SHAP 24601 + i` según `1a63:0746`: 0 y 3 por los grupos del nivel (`DS:4400`, `4406`), 1 ruinas o templo, 2 cavernas o personajes de tipo 5/6, 5 tipo 5/6, 6 el nivel 5 (el príncipe sentado en la alfombra), 8 el nivel 13, 9 el 13 o el final, 4/7/10 el final.

## El desierto del nivel 2 (`OVL3`, 2026-12-23)

El overlay 3 (`2bda`, en el archivo desde 0x35f00) es el desierto. Cada cuadro, `0170`: `011a` gira tres tramos de colores del mar (0xb0 de 13, 0xc4 de 4, 0xbf de 5) cada 3 cuadros fuera de la sala 1; `020a` mira al príncipe; `002a` lleva la cuenta de la puerta. Fuera de la sala 1 suena el mar (0x26); en ella, la canción de la playa (0xfb) cuando no se mueve nada.

- **Los montículos** (casilla 0x1e, sala 1, fila 1, columnas 2-7; modificador: bits 0-3 la altura 0-10, bits 4-8 la espera). Al entrar en la sala (`1000:0b78` → `0a18` con estado 3) cada uno espera 0x15-0x1e cuadros y sube (`07ce`, sonido 0x2a; la espera solo corre con el príncipe vivo y sin hundirse). Al dejar uno pisado (`020a`, en los cuadros con los pies en el suelo, `032a`) se hunde (`099e` → `0a18` con estado 1, sonido 0x2b). Con la altura por debajo de 2 es arena movediza: `12dc:09f8` lo deja caer y `12dc:0aaa`, en el desierto, pone la secuencia 0x1b (se hunde), hunde también los montículos de sus columnas (`09ee`) y su muerte de tipo 8. No encontré dónde le quita la vida: la secuencia acaba en el cuadro 0xb9 con el estado especial 7 (oculto).
- **La marca**: al entrar en la sala 1 por primera vez en el nivel (`0380`; `0324` la borra al cargarlo) se elige con `random(2)` el dibujo de la puerta y de la marca (CUST 6, entradas 15 y 16: dibujos 15+n y 18+n; 2 deja los del archivo, el sol) y con `random(4)+1` el montículo marcado (`DS:2b6a`, columna 2 más). `0872` dibuja el montículo (dibujo 4 + altura) y, pasada la altura 7, la marca encima.
- **La puerta** (casilla 4 de la columna 0, modificador `DS:2fa0`: bits 0-4 lo abierta, bits 8-12 la cuenta). `002a`: con la puerta cerrada, la cuenta sigue si **el príncipe no estuvo el último sobre el marcado** (`DS:2b6b`, la columna que pisó), todos los demás están hundidos y el marcado arriba (hundido vale pasada la cuenta 10). A 6 una canción (0x25), a 9 un sonido (0x2d), a 10 el marcado se hunde, a 0x14 se abre (`0620`: el objeto de tipo 4 y la canción 0x27); si algo falla, la cuenta vuelve a 0. La roca sube a 2 píxeles por cuadro (`0538`, sonido 7). Si se baja del marcado, suena la canción 0x29.
- Por la izquierda de la sala 1 (x < 0x82), el siguiente nivel (`020a`). En la sala 3, pasadas las rocas (x ≥ 0x1e9), se para, y a veces suena una gaviota (0x2e).
- Las olas (casillas 0x1c y 0x1d): `06e4` y `0658`, 8 pasos mientras se ven. Hundido, la arena que salpica es el dibujo 3 o 4 de la sala (`0478`, a y 0x77).
- `0770`/`0904` llevan unas copias de la pantalla (`DS:5fee`, id 0x72) sobre los montículos: son para redibujar esa parte en cada cuadro, no un dibujo aparte.

## Los pinchos (casilla 2, segmento `2047`, 2026-12-23)

En las cavernas (niveles 3-5) y el templo (10-13). Escondidos en agujeros (del suelo o de la pared), salen cuando alguien se acerca y, saliendo bajo él, lo atraviesan. Mientras se mueven son una cosa de la lista de las que caen (`DS:293e`, 13 bytes; tipo 4) y se dibujan en dos partes: tipo 4 delante y tipo 5 detrás, 4 a la izquierda y 7 más abajo (`2047:0008`, `038c`: dibujo del juego de la zona según el paso, tablas `DS:0cd4` y `0ce6`). Si salen de la vista, la cosa se borra y los pinchos se quedan como están.

- El byte bajo del modificador: 0 escondidos, 1-4 saliendo, 0x8f-0x81 fuera (cuenta atrás), 6-7 volviendo, 0xf0 fuera para siempre, con sangre (el bit 0x800 de la palabra se conserva).
- `2047:0226` (al entrar en una sala, `1000:0b78`): los ensangrentados se muestran.
- `2047:01aa` (cada cuadro, el príncipe y los guardias, `1e78:0731` y `090d`): en el suelo, con pinchos en la columna de detrás y sin pasar de su borde más 0x10 (0xe más sin espada; mirando a la derecha, más su anchura menos la de la espada, `OVL1 03aa06`), salen (`0532`: sonido 0x4e; si ya estaban fuera, vuelven a 0x8f).
- `2047:009c`: en su columna o la de detrás, pinchos saliendo (`045e` = 2) bajo él en el suelo lo matan (no saltando, cuadros 0x79-0x84, ni muerto, ni la sombra). El templo añade su propia prueba (`3c9e:05be`, pendiente).
- `2047:02aa`: quedan fuera con sangre (0xf0); él, en el centro de la columna mirando a la izquierda, secuencia 0x36 o 0xbd (si miraba a la derecha), 0x33 o 0xbc; sonido 0x4d; daño 100.
- `2047:048c`: un paso: 1→4, 0x8f→0x81, 6 (sonido 0x4f), 7, 0 (la cosa se va).
- `DS:5ce8`: 20 cuadros sin estas pruebas tras revivir con una tecla de trucos (`1000:0864`); aquí siempre 0.
- En el mismo sitio del cuadro: el templo llama también a `3c59:0e48`; las cavernas a `3bda:01f4` y `06e6`; las ruinas y el templo a la cuchilla (`3bda:00b2`, `0118`, overlay 5); el final a `3bda:1cea`. Pendientes.

## La cuchilla de las ruinas y el templo (casillas 0xc y 0xd, overlay 5, 2026-12-23)

Dos casillas juntas (0xc la mitad izquierda, 0xd la derecha). Su paso (bits 0-4 del modificador, el mismo en las dos), bit 0x40 la sangre y 0x80 la sangre ya dibujada. Los dibujos de cada paso (`DS:1784`) van con las casillas (`3bda:04b0`, `0636`).

- `3bda:00b2` (cada cuadro, el príncipe y los guardias, en las ruinas y el templo): alguien vivo en el suelo que pasa los primeros 0x12 píxeles de su casilla la pone en marcha (`0412`: el objeto de tipo 0xd en la mitad derecha, si está quieta).
- `3bda:0000` (el objeto): un paso hasta 0x13 (en 0 el sonido 0x54, en 0xf el 0x53; pasado 0x10, la sangre), luego quieta; la mitad izquierda copia el byte bajo.
- `3bda:0118` (si no `DS:5ce8`): el príncipe o un guardia (no agachado bajo ella, secuencia 0x2c) cuyo rectángulo toca lo que corta (`0264`: en el paso 2 las dos mitades, `DS:1774` y `177c`; en 0x10 la izquierda; en 0x11 la derecha; movido a la casilla) muere: secuencia 0x71 y muerte 5, o 0xbe; daño 100, sonido 0x55; las dos mitades con sangre. La primera cuchilla de su columna o las de al lado decide.
- `3bda:0380` (con `DS:4406`, el grupo de dibujos 3 del nivel): agachado bajo una cuchilla cerrada (pasos 3-0xf, `03f2`) no se levanta.

## Los suelos que ceden: ruinas (0xf) y templo (0x1a), 2026-12-23

- **Ruinas, casilla 0xf** (`3c59:0126`, overlay 6): cae enseguida, sin temblar, como un suelo que cae de tipo 3, cuando alguien la pisa (`1b52:05e0`), la golpea saltando (cuadro 0x4f), aterriza en ella (`OVL1 037c56`), se golpea su fila (`1b52:191c`) o le cae otro suelo encima (`1b52:1b7c`).
- **Templo, casilla 0x1a** (overlay 7): una trampilla. Cada cuadro (`3c9e:09f8`, entre los pinchos), quien está de pie en ella (no la sombra) y con los bits 0-4 del modificador a 0 la abre (`3c9e:0a7a`): la casilla queda vacía (modificador 0x81) y la losa es una cosa de tipo 0xa (sonido 0x5e). Golpeada o aterrizando en ella (`3c9e:0a3e`), igual; si es desde otra columna, solo los últimos pasos (bit 0x40, desde 0xb).
- La cosa 0xa (`3c9e:09c0`): un paso por cuadro hasta 0x11, con el sonido 0x5f si no suenan 0x5e ni 0x5f. Su dibujo (`3c9e:07d2`, `3c59:0f5e`): el dibujo del paso (`DS:192a`: 91-94 la losa girando, de `SHAP 3791-3794`; 21 y 22 el suelo entero) movido por `DS:18e6` y `DS:1908`. Pasado el último paso la casilla vuelve a ser 0x1a (sonido 3).
- Aterrizar en un suelo suelto (0xb) lo hace caer con él (`1b52:184e` con su velocidad de caída: tiembla ya en el paso 0xb).

## Los dardos de las cavernas (casilla 0x24, overlay 4, 2026-12-23)

- Un botón enlazado con la casilla 0x24 (`1b52:12cc`, si su modificador no tiene el bit 0x800) dispara (`3bda:04d0`): si los 4 bits bajos del modificador son 0, el agujero se abre (objeto 0x24, `3bda:017c`: 6 pasos y se cierra) con el sonido 0x50, y sale un dardo (cosa de tipo 2) a la derecha de la casilla, 15 sobre el suelo.
- El dardo (`3bda:02ac`): cada cuadro 18 a la derecha (en `+7` de la cosa) y 11 arriba (en su velocidad). Pasa a la habitación mostrada desde la de su izquierda o la de abajo; en otro borde se va (con el sonido 0x52 si no hay habitación detrás). Una pared, una reja cerrada o un suelo encima lo paran (0x52); al cuadro siguiente se va.
- `3bda:01f4` (cada cuadro, el príncipe y los guardias, entre los pinchos; no agachado, cuadros 0x6c-0x70 de la secuencia 0x4f): si la punta (10 a 14 a su derecha, 2 de alto) lo toca, o lo atravesó en su último paso, `3bda:0422`: un punto de vida (sonido 0x1f, o 0x48 los guardias; la estrella del golpe, especial 8); el último lo mata: cae hacia atrás por un borde (secuencia 0x12) o muere donde está. Sonido 0x51; el dardo se va.
- Su dibujo: el 0x67 del juego de la zona (`1790:1d4e`).

## Las ruinas: el recorte del príncipe y la sala 27 del nivel 6 (overlay 6, 2026-12-23)

- `3c59:0000` (al final de `12dc:15ae`, en las ruinas): con su lado de delante dentro de una pared que llega a su fila de arriba (no la 7), en su sala, el dibujo se corta en esa columna (`DS:6109`); trepando (`charid` 7 u 8, secuencias pasadas de 0x90), bajo una casilla que no está abierta sobre la columna en que más está, se corta por arriba en su fila de abajo (`DS:6103`).
- `3c59:0198` (`OVL1 03668e`): salir por la izquierda de la sala 27 del nivel 6 lo devuelve a la sala 3, columna 4, mirando a la derecha.
- En `OVL1 03668e`, caer por abajo de algunas salas no es salir: la 11 de los tejados, la 3 y la 5 del final, la 16 del nivel 9 y la 27 del nivel 6 (con las secuencias 0x44, 0x19, 10); de la 10 del nivel 5 y de la 4 y la 13 del nivel 13 además mata (`12dc:095c(100)`, sala 0).

## Las paredes que se deslizan del templo (casilla 0x19, overlay 7, 2026-12-23)

- Un bloque sobre tornillos (dibujos 0x4f-0x5a del juego 4) que sale de su casilla 0x19 hacia la izquierda. Los niveles que usan el grupo de dibujos 5 (`DS:440a`) los tienen: 10 a 13.
- Un botón enlazado a la casilla (`1b52:12cc` → `3c9e:06ee` = `3c59:0b3e`): sin pared en esa fila, el botón normal la crea (objeto de tipo 6: x = `DS:0d26[col]`, y = `DS:0d40[fila]` − 5, `+b` su casa, `+7` = −1, se arrastra); con pared, el normal la vuelve a arrastrar y el botón 5 la pone a moler (`+7` = 1).
- `3c59:07d4` (cada cuadro): un píxel a la izquierda; moliendo cuenta hasta 9, suena 0x36 y para si tiene suelo encima y debajo de todo su largo (`3c59:0214`, `0252`); si no, al ir a chocar el sonido 0x35. Pasa a la habitación de la izquierda. Al entrar su frente en una columna con pared o reja (o con pinchos debajo) se para dos píxeles atrás (`+7` = 100, sonido 8; con pinchos, el príncipe muere en ellos: `2047:02aa`). El príncipe colgado del suelo de su fila se suelta.
- `3c59:027a`: el príncipe de su fila justo delante (o ya apretado, especial 5ada = 4) es empujado (`3c59:056c`): con sitio detrás tropieza (0x2f/0x30; con la espada 0x5d); contra una pared o reja, apretado (especial 4, secuencia 0x47, sonido 0x37, la canción de muerte 0xd); con la pared ya parada, aplastado (cuadro 0xb9, sin vida).
- El resto del juego la trata como pared: `3c59:0368` (sus lados, para los choques `OVL1 03a312`/`03a36a`), `3c80:01a2` (las filas de choque, `OVL1 039efc`, que no se miran con el príncipe apretado), `3c9e:0630` (subir, el suelo bajo sus pies `12dc:09f8`, el choque `03a4b2`), `3c9e:05be` (los pinchos `2047:009c`), `1b52:14fc` (saltar arriba `038e44`, sacar la espada `039594`).
- Sin hacer: el trozo de suelo de encima que se vuelve a dibujar cuando no hay techo (`3c59:00a6`, `1b52:2296(2)`), el dibujo de la gente detrás de ella (`3c59:0238`, en `1790`), la pelea contra ella (`03a5aa` con la espada).

## Los pozos de lava de las cavernas (casillas 0x17 y 0x18, overlay 4, 2026-12-23)

- Dos casillas juntas (0x17 la izquierda). Al entrar en la habitación (`1000:0b78` → `2c59:0264` = `3bda:0a54`), cada pozo sin su objeto 0x17 recibe uno, con su estado en uno de los 4 sitios de `DS:2b6c` (0x65 bytes; el número del sitio es el estado del objeto; `3bda:097c` lo empieza de una de tres maneras, por la casilla % 3).
- El estado: byte 0 su paso (bits 0-5), 0x80 alguien cayó, 0x40 el príncipe se hunde de la otra manera; luego 10 burbujas de 10 bytes (palabra: en uso, paso, tipo, y, x, detrás). Las burbujas salen en su paso de la lista `DS:152e` (8 bytes: paso, tipo, y, x, detrás; `3bda:0ab6`); los dibujos de cada tipo, `DS:15f0` (−1 se va, −2 pasa detrás), + 0x7f.
- `3bda:05ae` (el objeto): fuera de la vista se va y libera su sitio; en el paso 0x17 (o el 3 tras caer alguien) empieza de nuevo; si no, un paso y las burbujas. Tras caer alguien, al paso 4 el sonido 0x61.
- Quien está de pie en él (`3bda:06e6`, cada cuadro, tras los pinchos; en la mitad derecha solo en sus primeros 0x1a píxeles) o aterriza en él (`OVL1 037db0`) se hunde (`3bda:0754`): secuencia 0x73 (el príncipe a veces 0x74, uno de cada tres, bit 0x40), sonido 0x63 (los guardias 0x62), especial 5, daño 100.
- Su dibujo (`2c9e:080e`, `090c`, `0a04`): el suelo; delante el dibujo 0x91; en la capa 11 de la mitad derecha, el chapoteo (0x92 + paso), las burbujas detrás, el 0x90, las de delante, y si se hunde de la otra manera el 0x97 y los de `DS:15ea` (el brazo).

## El nivel 14: la torre del final (overlay 8 y `OVL1 3763`, 2026-12-23)

Está en `src/core/pop2dos/playFinal.cpp`. El overlay 8 (`3bda`, en el ejecutable sin comprimir `03c...`-`03d...`) es la zona 6; `OVL1 3763` es la llama en que se convierte el príncipe.

- **Cada cuadro** (`03c166`): el príncipe (`finalKid`); en la habitación 3, los guardias que aparecen; las canciones de cada habitación (0x10d; 0x10c-0x10e; 0x107 la primera vez que se ve la 8, `DS:2bb4`). `DS:2ba4` cuenta cuadros solo en una máquina lenta (0 en una rápida); `DS:610e` es «se dibuja la habitación entera».
- **La escena 5, el vuelo** (`03c1fc`, `03c0fa`): en la habitación 2 con su derecha antes de 0x132, sin estar colgado (acción 4) ni en la demostración, el juego pone la escena 5 (el palacio de FINAL.DAT: SCR 25000-25002, PALT 25000-25006, PSL 25000-25002) y deja al príncipe en la habitación 4, columna 5, fila 1, secuencia 0x37 con la espada (sonido 0x13), con los colores 1000 en 0xf0 y los 25001 (número 5) en 0x10.
- **Habitación 3, los guardias que aparecen** (`03bec6`, `03bf5a`): salen del suelo (secuencia 0xee, sonido 197) en la otra fila que el príncipe; al morir (`3bda:0054`) dejan una poción (con el azar de las burbujas de `1b52:1160`) y desaparecen (0xef).
- **Habitación 6, las imágenes de Jaffar** (tipo 6, `03cdba`): quietas; la que tiene al príncipe a su alcance lo ataca (0x4b) y lo mata de un golpe; al morir el príncipe la otra (`03c44e`, desde `036f24`) y las demás suben volando (0xf0). Con el príncipe vivo, Jaffar en 0xf0 huye (`03d1b6`, `12dc:1ba2`).
- **Habitaciones 7 y 8, Jaffar y las columnas** (`03cf26` y `03c534`-`03cc2e`): el príncipe que saca la espada cerca de él la pierde (0xf1, canción 0x109); Jaffar se aleja del príncipe que gira en su fila o de la llama fuerte, y se acerca a ella si está débil; lanza fuego (0xf2, su sonido en el cuadro 0x119). Con su caída (0xf3, cuadro 0x15f) acaba el nivel, y después va la escena 11, el final. Al salir siguiendo a otro con 0xf3 (`03668e`), el lado lo da `02e4`.
- **El fuego** (objeto de tipo 0xc): `03dd2a`/`03dd40` lo crean con vx = delante × 8; `03dc70` lo acelera hasta 16, cambia sus dibujos 0-3 y suena (0x10a); contra una pared (`03db60`) estalla (dibujos 0-5). `03da8a` (desde `1e78:0954`): uno en la fila de Jaffar que lo toque estalla sobre él; Jaffar recibe 100 de daño, 0xf3 y el sonido 0x3e. Dibujos 0x130-0x133 (vuela) y 0x134-0x139 (estalla) del juego del príncipe (`DS:60ea`), por su centro (`03d986`).
- **El juego de dibujos del príncipe en este nivel** (`1a63:066a`): en la zona 6 vuelve a abrir FINAL.DAT (`2f74:01d4` con `DS:05a8`) antes de cargar SHPL 25001, así que vale el de FINAL.DAT (0x13a dibujos, el de KID.DAT tiene 0x12c) y sus dibujos se buscan primero allí. Los de la caída de Jaffar (0x118-0x11d, grupo 8) solo se cargan en el nivel 13 (`1a63:0746`): en el 14 están vacíos y Jaffar desaparece bajo el estallido.
- **La llama** (`OVL1 3763`): cada giro seguido del príncipe cuenta (`0376a8`, `DS:5cbe`; el sonido 0x5d): desde el cuarto cambian sus colores (PALS 2000 en 0x30) y cada giro le quita un punto de vida; al octavo, con 5 puntos o más, deja su cuerpo (`037894`: un registro de tipo 0 tumbado) y queda como llama (personaje 1, colores 8, secuencia 2, sonido 0x105, canción 0x110); con menos, muere. Cuadro a cuadro (`03782c`, `037a86`, `037ade`): fuerte con 3 o más puntos de vida. Agachada sobre su cuerpo (`03763a`, `037afe`) vuelve a él; si el cuerpo muere o la llama se queda sin vida, muere (`037974`). Con Ctrl lanza fuego (`03dbea`: la secuencia 0xf2 y dos puntos de vida). Su dibujo (`037b5e`): el 0x122 + cuadro % 9 del juego del príncipe, adelantado (`12dc:0390`) 0xd − ancho / 2.
- **Las casillas** (`1000:0b78`, con la banda 0x1000): el cristal de la habitación 6 (`03d702`, tipo 0x29) y de las 7 y 8 (`03d934`, 0x2a) brillan (`03d54c`, `03d754`); 0x1f, un destello (`03d342`). El ojo de la araña de la habitación 3 (0x28, solo en la `CUST` 0x19): su dibujo es el 6 + bits 0-2 del modificador (`2bda:16d8`, en la capa 11, 6 columnas más a la izquierda); `2bda:162a` lo mueve: bits 3-10 cuentan cuadros, bit 11 parpadea (cada cuadro un dibujo al azar, 1-3 cuadros, y vuelve a dibujar el rectángulo del dibujo 6 con `1b52:0f5a`), luego mira ahí 30-90 cuadros.

## El juego: el sonido (`1dee`)

- `1dee:01c6(n)` pide un sonido: se queda el más importante del cuadro (rango en `DS:0d5c + n * 3 + 1`, menor es más importante), salvo si suena la música de la pluma (`DS:5d36`) o lo pide la sombra. `1dee:01a8(n)`: la canción, la primera del cuadro.
- `1dee:04d0`, al final del cuadro: si `1dee:0582` deja (un sonido de tipo 0 no se corta; de tipo 1 lo corta otro más importante; de tipo 2, uno igual), para el que suena y toca el nuevo (recurso 10000 + n de `DIGISND.DAT`; las canciones, de `MIDISND.DAT`).
- Las secuencias piden sonidos con la orden −15 (`12dc:0716`): 1 son los pasos (alternan 0x17 y 0x18, no en los tejados), 0x10f una canción.
- Sonidos: 1 grito al caer, 0xb agarrarse, 0x11 aterrizar (0x10 herido, 0 muerto), 0x13 sacar la espada, 0xd golpe al aire (0xc1 el tipo 10), 0xe herido el príncipe, 0x15 los guardias (0x48 el tipo 4, 0x56 los que vuelan, 0x46 el 11), 0xc choque de espadas (`1dee:0164`), 10 suelo encima, 3 botón, 0x14 suelo que tiembla, 2 suelo que se rompe, 4-9 y 0xf rejas, 0x1f reja que cae sobre él. Canciones: 0x65 vida (pociones 1 y 2), 0x69 la pluma, 0x99/0x9a la pantalla del revés, 0x97 la espada, 0x1b la puerta de salida, las de la muerte por su clase (`DS:0886`). Cada canción del juego se pide en un momento concreto (`CallersOf.java 1dee:01a8` las lista todas); la música de fondo de los niveles es otra cosa, abajo («La música de los niveles»); las de las zonas van en sus overlays (`OVL14` la espada del nivel 8, `OVL11`/`12` el nivel 5, `OVL13`, `OVL8`...).

## La demostración y lo que va entre niveles (2026-12-22)

- `1000:01ca`: escenas 7, 4 y 8; si ninguna se corta con una tecla, `1db8:0316` elige la grabación (`DS:2ad8`: 25, 26, 27 y otra vez), `DS:2ba8` = 1, y `1e78:018e` juega su nivel. Una tecla en la demostración (`DS:2baa`) lleva al nivel 1 sin escenas ni parar la música.
- La grabación (PRINCE.DAT, tipo 0): byte nivel, palabra cuadros, palabra bytes de teclas; luego por cada cuadro en que cambian: palabra cuadro, byte cuántos y de cada uno byte hueco (5 el príncipe) y palabra teclas (2 bits cada una para adelante, atrás, arriba y abajo, la tecla + 1; 5 bits Mayúsculas + 2). `1db8:0064` las pone tras la mente (`12dc:1258`) o el teclado (`12dc:12ca`); `1db8:000c` la acaba cuando `DS:5d04` (los cuadros, contados al empezar a dibujar, `1e78:0a30`) llega a su total.
- `1289:0120`: la escena del nivel que acaba (1 → escena 9, el barco; 2 → 100; 3 → 10; 5 → 1; 9 → 2; 13 → 3), si el siguiente no es el mismo ni −1. Sin escena y con un nivel acabado ≥ 4, la de la princesa: si `DS:016a` vale −1 (al arrancar), la 20 y `016a` = 0; si no, k = (1 − minutos que quedan) / 9 + 7 (división de C, hacia el cero) y, si k > `016a`, la escena 20 + k y `016a` = k. Así, con 75 minutos, la 21 se ve con 57 o menos, … la 27 con el último minuto. Si el nivel pasa de 14 (`1000:00b2`), la escena 11 y después `153b:1684` con los minutos (el salón de la fama). La 100 (tras el nivel 2, si el nivel `DS:6b6c` > 2 y `DS:0366` = 0) es la **protección contra copia** (`153b:1288`: una palabra del manual, con los textos del recurso 8000): no la ponemos, como en el primer juego.
- `OVL2 2bda:058a` (casilla 0x27 de los tejados): la ventana rota, su modificador de 1 a 11 (los cristales, dibujo 31 + cuenta) y el sonido 0x31 al primero.
- `1a63:07ce(área)`: los colores del príncipe, KID.DAT PALS 25001 número área − 1, en la fila 1 (desde `153b:02d4`).
- `OVL10 03eaf8`: el guardia de ronda (cuadros 0xc0 y 0xc4, `+38` ≥ 1) cuenta los huecos de delante: hasta 3 los salta (`039366` con la secuencia 100), 4 a veces (`2f2e:008c(+38 − 1)`), 4 o 5 si su registro va a otra fila; si no, vuelve a vigilar (0x65).

## Las escenas entre niveles (2026-12-22)

Están en `src/core/pop2dos/levelScenes.cpp`.

- **Juegos de dibujos con otras filas** (`ovl0 0355ae(filas, juego)`): escribe las filas en la palabra +4 de su `SHPL`, y al leer cada dibujo (`2129:0afe`) los 4 bits altos de cada punto pasan a esas filas por orden (0 se queda 0). Las escenas lo usan: 25000 con `0xfffe` (desde la fila 1), 3500 con `0xfff0` o `0xfff8`. Sin esto los colores salen cambiados.
- **Archivos abiertos**: `2f74:01d4(nombre)` abre un archivo y `2f74:01b6` lo cierra: `DS:136a` NIS.DAT, `1372` TRANS.DAT, `137c` CAVERNS.DAT, `1388` RUINS.DAT. Las animaciones de TRANS.DAT usan también dibujos de KID.DAT (el príncipe, 25016...), de PRINCE.DAT (25456-25458), de CAVERNS.DAT (25304...) y de RUINS.DAT (el juego 3500 de las escenas 1 y 2).
- **Escenas 1, 2 y 3** (`ovl0 255a:0708`, `035ca8`; tras los niveles 5, 9 y 13): dibujos de TRANS.DAT y animaciones SCR 25001-25011 con sus funciones (`036e48`, `036e84`, `036ecf`, `036fbd`, `036fe0`, `036ff2`, `037032`, `037087`, `0370b0`). Algunas dan la vuelta a los dibujos 400-435 que usa la animación (`035942`, con `1000:1447`) o al dibujo 15 (`0359e0`, `1000:1414`); otras empiezan un fundido que sigue solo (`2e0e:03e6`: 1 tick por paso) hacia la paleta `DS:6928`, `692a` o el negro; `036e10` pone la de `6928` de golpe. `036ecf` dibuja otro fondo bajo la animación: el suelo de 10 baldosas (`035910`: dibujo 7 del juego 3500 cada 0x20), un rectángulo (filas 0x50-0xc0) del color 0xa2 y el dibujo 0x14c. Las escenas 2 y 3 ponen una habitación del juego de fondo con `1289:0376(habitación, nivel)`: la 0x16 del nivel 10 y la 1 del nivel 14.
- **Escena 10** (`03a035`, tras el nivel 3): la historia de la princesa en el marco, con el juego 29000, voces 29001-29011 y su música 29100-29102; termina con las animaciones 29001 y 29002 (su función, `03a8d2`, vuelve a dibujar el dibujo 0xb debajo).
- **Escenas 20-28** (`ovl0 255a:04f9` con 1-9): la princesa en su cuarto; animación 26000 + n, su canción 26010 + n y su paleta 26001 + mín(2, (n − 1) / 3), puestas por `035a12`. La primera habla (26001, 26002, 26004 y el grito 10500); la novena espera las marcas 0x61-0x63 y pone el dibujo 0xf.
- **Escena 11, el final** (`039751`, tras el nivel 14: `1000:00b2` la pone cuando el siguiente pasa de 14, y luego vuelve a la presentación): primero `039c0b`, el palacio de FINAL.DAT (su juego 25000, el dibujo 0xf del juego 25001 en la fila 0 con `2e99:08b2`, la animación 25002 de FINAL.DAT con `036e84`); después abre NIS.DAT y pone el juego 30000: la princesa dormida, «With the sorcerer's death...» (voces 30001-30002), el caballo volador (animaciones 30002 y 30001 con `039cec`: fundidos a las paletas 30002-30005, el dibujo 10 debajo, las frases 4-8 con su voz, `039f56`). Las de la última imagen se escriben sobre ella (`DS:13cc` = 1: el sitio de la barra se toma de la copia `DS:2b20` y las letras van en los colores 0x31 y 0x22).
- **Escena 28** (la princesa muere, `1e78:123e`): cuando el príncipe muere sin minutos (`12dc:10e8`, acabados sus cuadros y su música); `DS:5cd2` = 0, `016a` = 8 y vuelta a la presentación (`DS:6b6c` = 0).
- **Escena 6, la visión** (`03687d`): en el nivel 8, habitación 9, al coger la espada sin haberla visto (`DS:2bb2` = 0), `OVL1 038c7e` no la coge: el príncipe da un paso atrás (`12dc:0376(−14)`, +2 mirando a la izquierda), la secuencia 0xed y la canción 0xfe. En su cuadro 0xb9 (`12dc:12ca`) `OVL14 2fcd:007c` guarda el nivel, pone la escena y lo recupera: el príncipe mirando a la derecha con la secuencia 0xe7 en su suelo, `2bb2` = 1, la habitación otra vez y la canción 0xff; la espada se coge después (secuencia 0x5b, sin canción en esa habitación). La escena: la sala vuelve a ser el palacio (dibujos 0x2c4-0x2c5 del juego 3500, que están en TRANS.DAT 4208-4209, colores PALT 4208, disolución de 0xf0 ticks, `ovl0 03b960`), el príncipe arrodillado (`1289:0442`: KID.DAT 25081 en la fila 1, del revés mirando a la derecha, en (y − 10, x − 0x89 o − 0x9c), y la espada de PRINCE.DAT 1011 en la fila 15), el fantasma de su madre (animación TRANS 4210 con su juego empezando en 4210, `036d7f`: aparece disolviéndose en `DS:13b8`), sus palabras arriba (`DS:13ce` = 1: el sitio `DS:13a8`, sobre la copia `2b22`; voces 31001-31006, STRL 31000) y su canción 31020; luego todo vuelve como estaba (`036cce`, PALT 4209 y 4211, los colores de la espada PALS 1000 en 0xf0). **La escena 5** no la llama nadie (solo el camino de pruebas `DS:10c2`).
- Para probarlas: `--scene-after <nivel>` (con `--minutes <n>`, ya vista la primera de la princesa); `--level <n> --minutes 0` para morir sin tiempo.

## Las teclas del juego y las partidas guardadas (2026-12-22, por hacer)

`1000:02be` lee la tecla (`1000:12fa`: código de exploración en el byte alto, 0 en el bajo con Ctrl o Alt) y la reparte:

| Tecla | Qué hace |
|---|---|
| Esc | `DS:2b96` = 1: «GAME PAUSED» (`1000:10a0`) hasta otra tecla. |
| Espacio | Si `DS:016a` ≥ 0, `DS:5cd0` = 1: el tiempo que queda. |
| R (0x13) | `DS:6b6c` = 0, `016a` = −1: la partida otra vez desde el título. |
| A (0x1e) | `1dee:02ce`; si da 0, el nivel otra vez (`DS:5cd8` = 1). |
| O (0x18) | Si se puede (`153b:0516`) y no es la demostración: `153b:0696`, el menú (lista `153b:1d7a`: 3 guardar, 4 cargar; los créditos `153b:1e88`). |
| S (0x1f) | Sonido sí o no (`1000:0af0`; «Sound On»/«Sound Off»). |
| G (0x22) | Guardar (`153b:0516`, `153b:0cd4`, `153b:060a`). |
| H (0x23) | `153b:1bea(1)`. |
| J / K (0x24 / 0x25) | Mando («Joystick Mode», `1000:0b1a`) o teclado («Keyboard Mode», `DS:2ba2` = 0). |
| L (0x26) | Cargar (`153b:0544`); en la demostración, `DS:1392` = 1. |
| V (0x2f) | El nombre y la versión (`DS:007e`). |
| N (0x31) | El nivel siguiente, solo hasta el 3 (sin el modo de pruebas `DS:10c2`), con 15 minutos como mucho. |
| M (0x32) | La música de fondo sí o no (`1dee:07d4`, «Ambient Music On/Off»). |

**`PRINCE.SAV`** (`153b:0c0c` lee la cabecera, `153b:0e5a` guarda, `153b:0cf2` carga): una cabecera de 0xfc bytes (los nombres de las partidas) y hasta 10 partidas de 0x2597 bytes. Cada una es la copia del nivel tal como empezó (`DS:5ab2`) con: +4 minutos (`5cd2`), +6 cuadros del minuto (`5cea`), +8 el nivel (`0998`), +9 vida máxima (`6b71`), +0xa `441a`, +0xb `5cb9`, +0xc la espada (`5cba`), +0xf `5d38`, +0x11 la escena de la princesa vista (`016a`). Al cargar se juega ese nivel (`DS:6b6c`, `5cec`) y el original pregunta la palabra del manual (`153b:1288`, que no ponemos). La ventana de las 10 partidas con su nombre: `153b:0850`, `153b:079a`, `153b:09ae` (Tab, Intro, Esc). Al final del juego, `153b:1684` con los minutos: el salón de la fama (`PRINCE.HOF`).

## El salón de la fama (2026-12-23)

- `1000:00b2`: pasado el nivel 14, la escena 11 y después `153b:1684(DS:5cd2)`, con los minutos que quedan.
- `153b:1b1c` lee `PRINCE.HOF` (`DS:0384`; no vale si su cuenta pasa de 5 o no cuadra con su tamaño) y, con un minuto o más, `153b:19f4` mete la partida: delante de la primera con tantos minutos o menos; con cinco ya, sale la última (también si la nueva es peor que todas: siempre entra). Su nombre vacío.
- La pantalla (`153b:04b2`, `03dc`, `17f2`): el marco de las ventanas de partidas (SHPL 8000 de `PRINCE.DAT`, en la fila 0 de la paleta: dibujo 1 arriba, 2 en la fila 0xc0, 3 a la izquierda en (8, 0) y dado la vuelta en (8, 0x138)), dentro el color 0xc. El título (TXT4 8009) con las fuentes 12/13 en `{0xe,0x10,0x25,0x130}`; la franja `{0x26,0x14,0x39,0x12c}` en 0xb con un marco de 6 (`2129:4d8e`), «Name» (8010) en (0x35, 0x19) y «Time» (8012) en (0x35, 0x104) con las fuentes 10/11; cada nombre en `{0x3b + 24·i, 0x19, 0x4f + 24·i, 0x9b}` a la izquierda, y sus minutos centrados en 0x104-0x127.
- `153b:00b4` escribe un texto en un rectángulo (`2129:64fe`: −1 arriba o a la izquierda, 0 centrado, 1 abajo o a la derecha): la sombra un punto a la derecha en 0, las letras en 0xe y el brillo con la otra fuente en 0xf; la línea elegida, en 2, 0xd y 4.
- El nombre (`153b:18fc`): una caja dos puntos más ancha que el sitio del nombre, en 0xe con marco 3; el editor de línea `2d9c:0588` (24 letras como mucho, y que quepan en el ancho; `<` y `>` no, son las comillas de la fuente) con su cursor, una raya en el color 4 que parpadea cada medio segundo (`2d9c:01d8`, `00a0`); Intro con algo escrito lo acaba, sin nada pita. Las flechas, Inicio, Fin, Retroceso y Supr mueven y borran (`2d9c:0236`). Después se borra la caja, se escribe el nombre, se guarda (`153b:1cc2`), 900 ticks (15 s, una tecla los acaba) y los colores a negro (`153b:02b4`).
- En la presentación (`1000:01ca`): antes de la escena 7, salvo la primera vez (`DS:00ec`) y tras una tecla en la demostración (`DS:2baa`, `1000:02be`), los créditos (`153b:225c`: 5 páginas de los TXT4 1000-1012, con la canción 0x10c; aún sin hacer) y el salón (`153b:1bea(0)`: solo si tiene nombres; la canción 0xfd de `MIDISND.DAT`, `1dee:053c` → SND 10253; fundido de entrada, 900 ticks, fundido de salida); una tecla en ellos empieza el juego. La H durante el juego lo enseña también (`153b:1bea(1)`), hasta una tecla.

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
- **El chapoteo del puerto** (nivel 1, `OVL2 2bda:0068`): quien cae al agua en las habitaciones 0x13 o 0x10 (las del barco) salpica: `2bda:0370` lo empieza (`DS:6936` quién, `6937` la cuenta, `6938` x, `693a` si cae), `2bda:0482` dibuja los dibujos 29-33 de la pantalla `CUST` (tabla `DS:13e8`) con la parte de delante encima, y `2bda:0190` corta al que cae en la línea del agua (0xac; 0xba con la acción 9). Salir por la izquierda de una habitación de los tejados a la 0 lo pone en el agua (`OVL1 0362a1`). Diferencia que dejamos: en el original salir por abajo en los tejados nunca mata (solo el grito); en nuestro motor el príncipe sigue muriendo por abajo.
- En una pelea, **contra una pared** (`OVL1 03ad7e` = `3ab1:026e`, cada cuadro para los guardias después de su mente): con la espada, dentro de una pared o una reja cerrada, se le saca por el lado más cerca (`03afbe`/`03af4a`) con 0x41 (un paso atrás) o 0x40 (de una reja, adelante). **Rejas que se cierran** sobre un guardia (`03ab78` = `3ab1:0068`): se le saca por el lado más corto (`03acf0`), salvo la reja de la habitación 9 del nivel 8.
- `DS:5cc4`: con la espada, el príncipe **se da la vuelta solo** hacia el rival que tiene detrás (`OVL1 0397ba`). Vale 1 al empezar cada nivel (`1e78:01a4`); Mayúsculas y atrás lo cambian.

## Los detalles de cada zona (2026-12-23)

- **Las flechas del puerto** (`2bda:0240`, y `2f74:0176` para la espera): pasado x 0x201 en la habitación 15 de los tejados, un grito (sonido 0x20) la primera vez; mientras suena el juego se para; luego, tras 0x1e ticks, las flechas (0x2f, que se repite) le quitan un punto de vida cada 0x30 ticks hasta acabar con él, y cae muerto (secuencia 0x47); el juego sigue cuando acaba la última.
- **El orden de la lista de atrás** (`1790:1ece`, en las ruinas, el templo y los tejados): antes de pintar, las piezas cuyo byte +1 es 0 (el primer byte de la pieza, `1170:0220`, o el tipo del dibujo de la `CUST`) van primero. Con eso se ven las grietas del suelo de las ruinas, que otras piezas tapaban.
- **Los tejados, `2bda:0000`** (`1790:0712`): fuera de las habitaciones 0x13, 0x10 y 0xf, los dibujos de delante de la `CUST` número 0x16, 0x17, 0x23 y 0x48 pasan a la lista de atrás si tocan el rectángulo del príncipe mientras está en el aire (acciones 3 y 4, no con la secuencia 0x44).
- **Las paredes falsas de las ruinas** (casilla 7; `3d56:02f8` = `OVL6 03d858`, desde `OVL1 038400`, agachado): sin la secuencia 0x11, con la casilla 7 delante dibujada como pared (bits 0-1 distintos de 3), `03d7b6` busca en la fila la primera casilla 7 y `03d88a` pone el bit 7 a toda la tira, que desde entonces se dibuja como lo que es. En los niveles del juego todas traen ya el bit 7.
- **La reja sostenida de las cavernas** (`1790:0984` con `3c9e:0774` = `OVL4 03d154`): con el príncipe en los cuadros 0x108-0x10a, sobre él solo se vuelven a dibujar los barrotes de la reja de su casilla o la de su izquierda (pieza 0x37, 0x32 más arriba), dentro de su rectángulo y por debajo del techo de la fila menos 16.
- **Chocar con la espada** (`OVL1 03a5aa`): de espaldas a la pared da un paso adelante (0x41, tras volver 2, o 10 más en la secuencia 0x37 cuadro 0xcf); de cara queda parado (0x40, con el sonido 0xc si no venía de la 0x38) o, golpeando, retrocede 0x10 (no ante una reja abierta más de 0x40); ante una pared que se desliza (`1b52:14fc`) suelta la espada (0x5d). Si no es 0x40, los guardias lo oyen (`03a71e`, `DS:6140`), salvo el príncipe llama.
- **Las llamas** (tipo 10): su dibujo es el de la tabla de la espada (`1a63:0568`, `3e49:150a`), con un parpadeo (+3a); suben y bajan al azar (`3e49:15f6`); un golpe parado les quita un punto (`03fa10`) y al quedarse sin vida se apagan (`03fa5c`: secuencia 0x6b, temporizador 0x1e0, canción 0xc0).
- **Las cabezas**: un golpe parado las hace huir (`3e49:06ac`), o mueren (0x9a).
- **Los esqueletos que tiemblan** (`3e49:1294`): en las cavernas, al temblar una fila (`knockRow`), los que están en pedazos en ella tiemblan (secuencia 0x70).
- **La escalera de la puerta de salida** (`clipCharTop`): en el templo, las cavernas y las ruinas, subiéndola (cuadros 0xd9-0xe2) se recorta al príncipe con el rectángulo de `DS:0806` + zona × 2.
- **Los guardias que salen del suelo** (`3c9e:08d2` = `OVL8 03d2b2`): en el final, del cuadro 0xe5 al 0xfe, su humo es el dibujo de la tabla de la espada en el juego 3.
- Sin hacer, a propósito: las teclas de prueba de `1000:0528` (matar a los de la habitación, etc.: del programador), el dibujo parcial de las paredes del templo (`3c59:00a6`, `1790:15e2`: nosotros dibujamos la habitación entera cada cuadro) y `3e49:1668` (el genio, tipo 12, que no sale en ningún nivel).
- **Los pájaros**: son los guardias con cabeza de pájaro de los niveles 10-13 (tipo de nivel 7: el tipo 2 con `BIRD.DAT`), que ya salían.

## El altavoz del PC (`2129:370a` y `2129:377b`, 2026-12-23)

Los SND de tipo 0 (las canciones de las escenas en `NISIBM.DAT` y los sonidos del juego en `IBMSND.DAT`) los toca `2129:370a`: pone el reloj del PC a la velocidad que dice la palabra tras el tipo (las llamadas por segundo), y su manejador `2129:377b` lee entradas de 3 bytes (una palabra y una cuenta de llamadas):

- `0`: silencio durante la cuenta.
- más de `0x12`: un tono de tantos Hz (`0x1234dc / Hz` al canal 2 del reloj, el altavoz encendido por el puerto `0x61`), con el vibrato puesto: el divisor sube y baja su 1/128 en medio periodo de tantas llamadas.
- `1`: el vibrato (su medio periodo en llamadas; 0, ninguno); la siguiente entrada enseguida.
- `2`: la marca que esperan las escenas (`DS:2087`); la siguiente enseguida.
- de `3` a `0x12`: el final, o vuelve al principio si el tipo tiene el bit 7.

Una sola voz: cada sonido quita el que suena. Con el altavoz no hay sonidos digitales (las voces de las escenas duran su tiempo, en silencio). Hecho en `core/pop2dos/speakerSound`.

