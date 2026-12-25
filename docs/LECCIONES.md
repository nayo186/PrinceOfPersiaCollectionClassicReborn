# Lecciones

Técnicas que funcionaron (o no) y que sirven para otros juegos.

## Ghidra con ejecutables de DOS de 16 bits

- **Funciona: importar el `.EXE` sin abrir Ghidra.** `analyzeHeadless` lo
  reconoce solo ("Old-style DOS Executable (MZ)", `x86:LE:16:Real Mode`); no
  hace falta elegir el procesador a mano.
- **Lo primero, ver si está comprimido**: si se leen sus textos (mensajes,
  nombres de archivos), no lo está. Los comprimidos (PKLITE, LZEXE) apenas
  muestran texto.
- **Hallar el segmento de datos (DGROUP)** en el arranque: en Microsoft C es
  el valor que se pone en `DI` y luego pasa a `SS` y `DS`.
- **No funciona: buscar el código por sus textos como en 32 bits.** Ghidra no
  une los textos con el código que los usa, porque el código solo lleva el
  desplazamiento dentro de DS. **Funciona**: calcular ese desplazamiento
  (posición lineal − DGROUP × 16) y buscar las instrucciones que lo llevan
  como número (`DecompileByDsString.java`).
- En las direcciones de Ghidra (`segmento:desplazamiento`), el número que da
  `Address.getOffset()` es la posición lineal (segmento × 16 + desplazamiento).
- **Cuidado con las llamadas entre segmentos**: Ghidra puede poner el destino
  en otro segmento. Antes de seguir una flecha, comprobar que la función de
  destino tiene sentido.

## SDL3

- `SDL_MAIN_USE_CALLBACKS` se activa con solo definirlo, aunque valga 0.

## Git

- **Al copiar una librería con su propio `.gitignore`** (SDL), puede esconder
  archivos que la compilación necesita: el de SDL esconde
  `cmake/sdltargets.cmake` (`*Targets.cmake`; en Windows sin distinguir
  mayúsculas). Comprobarlo con `git ls-files --others --ignored --exclude-standard`
  y añadirlos con `git add -f`.

## Ghidra con ejecutables de DOS de 16 bits (2)

- **No funciona: fiarse de las llamadas cercanas.** Ghidra 12 calcula mal el
  destino de `CALL rel16` en algunos segmentos (Microsoft C usa
  `PUSH CS` + `CALL` cercano para llamar a funciones lejanas del mismo
  segmento). Señal de alarma: la función llamada no tiene nada que ver con lo
  que se espera. **Funciona**: un script que recalcula cada destino (mismo
  segmento, desplazamiento + 3 + salto, dentro de 64 KB) y pone una
  referencia `CALL_OVERRIDE_UNCONDITIONAL`, que el descompilador respeta
  (`FixNearCalls.java`). Pasarlo justo después de importar.
- **Las coordenadas, por el tamaño de las imágenes**: si una imagen de 272 de
  ancho se dibuja con un parámetro de 24, ese es la x (queda centrada en 320).

## Pruebas del motor

- **Captura sin molestar**: con `--test-shot` el programa abre la ventana
  oculta, dibuja, guarda el cuadro en `UserData/shots` y termina. Se puede
  comprobar todo el dibujo del juego sin quitar el foco a nadie.
- **Ampliar sin filas desiguales**: ampliar 320×200 a una pantalla 4:3 no da
  un número entero de veces. Primero se amplía por un entero con bordes duros
  y después, suave, hasta el tamaño final: los píxeles quedan iguales y
  nítidos.
- **Píxeles exactos** (opción): enteros distintos a lo ancho y a lo alto
  (4×5 en 1080, 6×7 en 1440, 5×6 en 1200) con la forma a menos de un 5 %
  de 4:3 y bordes negros; si ninguno cabe, la ampliación suave de siempre.
  Para comprobarlo, capturar la ventana oculta a ese tamaño y compararla
  con el cuadro del juego repetido: 0 píxeles distintos.
- **Parpadeo que pone el monitor**: si el jugador ve temblar el fondo y los
  cuadros del motor son idénticos, hacer un vídeo sin compresión con esos
  cuadros (`libx264rgb -qp 0`) y que lo mire: si ahí también lo ve, es su
  monitor (contraste dinámico o el panel con tramas finas), no el juego.
  Un vídeo grabado con compresión no sirve: la compresión añade su propio
  temblor en las tramas.
- Fundir las tramas en un color liso no lo quitó: no era la trama.

## Leer el original sin copiarlo

- **Funciona: leer las tablas del ejecutable al arrancar.** El dibujo de
  *Prince of Persia* depende de muchas tablas pequeñas del segmento de datos
  (qué imagen lleva cada baldosa, sus posiciones…). En vez de copiarlas al
  código, el motor abre el `PRINCE.EXE` del jugador, comprueba su tamaño y
  las lee por su dirección `DS:xxxx`. El código queda limpio de datos del
  juego y las direcciones sirven a la vez de documentación.
- **Los dibujadores, en la tabla del controlador gráfico.** Los números de
  «modo de dibujo» no dicen nada solos: el juego copia una tabla de
  funciones del controlador VGA a su segmento de datos; leyendo esa tabla se
  sabe qué función hace cada modo.
- **Recursos vacíos a propósito**: un recurso de 2 bytes no es un error, es
  «sin imagen»; el original deja el puntero nulo y no dibuja nada.

## Ghidra con ejecutables de DOS de 16 bits (3)

- **No funciona: llamar a un script `ListFunctions.java`**: Ghidra ya trae
  uno con ese nombre y se queja de «Invalid choice». Nombres propios
  (`FunctionTable.java`).
- **Desensamblar donde Ghidra no ha llegado**: `Disassemble.java` lanza el
  desensamblado si en esa dirección no hay instrucciones.
- **Buscar por números**: `DecompileByScalar.java` descompila las funciones
  que usan una constante (p. ej. una dirección `DS:` como `0x28f2`). Sirve
  cuando los textos no ayudan, o cuando el `.bat` de Ghidra rompe argumentos
  con `%`.
- **Llamadas por puntero**: si el descompilador no da los argumentos de una
  llamada indirecta, el desensamblado sí (los `PUSH` antes del `CALL`, en
  orden Pascal: el primero empujado es el primer argumento).

## Comparar con el original sin abrirlo

- **Funciona: un fotograma de un vídeo del juego.** Con `ffmpeg` se saca el
  fotograma a tamaño completo (1920×1080: la imagen del juego ocupa
  1728×1080, es decir 320×200 ampliado 5,4 veces, empezando en x=96), se
  toma el centro de cada píxel ampliado y se compara con la captura del
  motor; lo distinto se pinta de rojo. Hay que descartar lo que no es del
  juego (en vídeos de YouTube: el título y los botones encima de la imagen)
  y lo que se mueve (personaje, llamas).

## Leer un `switch` que Ghidra parte en trozos

- **No funciona: el descompilado** cuando Ghidra corta una función grande en
  pedazos sin principio (cada uno sale como una función suelta que lee
  variables de la pila de otra).
- **Funciona: desensamblar todo el tramo con capstone** (`pip install
  capstone`, modo x86 de 16 bits, sobre los bytes del `.EXE` desde el
  principio del código) y buscar las comparaciones (`cmp ax, 0x68`…): cada
  una es un caso del `switch` y el salto lleva a lo que hace.

## Tiempos del original

- **Funciona: el reloj del PC en el código y el vídeo para comprobar.** Lo
  que programa el temporizador (`out 0x43` / `out 0x40`) da los ticks por
  segundo (60 en *Prince of Persia*); con eso los números de las esperas son
  tiempos exactos. Un vídeo a 60 imágenes por segundo permite ver en qué
  imagen cambia cada cosa y comprobarlo.
- **Lo que depende de la velocidad del PC** (bucles que no esperan al reloj)
  se mide en el vídeo y se apunta como medido.
- **Cuidado con la versión del vídeo**: textos de los créditos distintos
  delatan otra versión del juego.

## Dibujar los personajes como el original sin su pantalla persistente

- **El original** no repinta la pantalla: cada cuadro marca las casillas
  tocadas por el personaje y repinta solo esas (fondo, personaje, lo de
  delante), sobre lo que ya había.
- **Funciona: guardar aparte la habitación dibujada una vez** y, en cada
  cuadro, copiarla y pasar por encima las mismas marcas y listas del
  original (fondo, medio, delante, objetos en su casilla). El resultado es
  el mismo que el del original (las columnas y paredes tapan al personaje en
  los mismos sitios) sin depender de lo que quedó en pantalla.
- **No funcionó: volver a dibujar solo lo de delante de la casilla del
  personaje.** Quedaba encima de todo lo demás. El original vuelve a pintar,
  recortado a su rectángulo, lo de delante de **todas** las casillas que
  toca ese rectángulo. Leer la función entera (y las que llama con un
  rectángulo) antes de simplificar.

## Mirar el original en DOSBox-X sin molestar

- **Funciona:** arrancar DOSBox-X minimizado y enseñar su ventana sin
  activarla (`ShowWindow` con `SW_SHOWNOACTIVATE`), con `nosound=true`, la
  carpeta montada de solo lectura (`mount c ... -ro`) y las teclas metidas
  por el propio DOSBox-X (`autotype -w 25 -p 1 space`). Las capturas, de su
  ventana con `PrintWindow`. Así se ve el original sin robar el foco.
- Sirve para lo que no se puede leer fácil en el código: el color exacto de
  un texto (después se busca ese color en las paletas de los `.DAT`).
- Hay que volver a dibujar la habitación guardada cuando cambia una casilla
  (al recoger un objeto, cuando cae una baldosa).

## Probar el movimiento sin jugar

- **Funciona: pasos de teclas mantenidas** (`--test-steps "300 60R 20RU"`)
  con la ventana oculta, un registro de una línea por cuadro con lo que
  cambia (habitación, x, y, cuadro de animación, acción, sonidos) y
  capturas cada n ticks pegadas en una hoja. El registro dice si la lógica
  va bien; la hoja, si el dibujo está bien.
- **Cuidado: el original ignora las teclas en algunos momentos** (mientras
  se levanta, por ejemplo, `control` borra las flechas). Una prueba que
  pulsa demasiado pronto parece un fallo y no lo es: mirar antes en el
  código cuándo se leen.

## Repintar todo en cada cuadro (2026-12-12)

El original no repinta la pantalla: marca qué casillas cambian y solo pinta
esas (rejas, antorchas, la barra de abajo cuando cambia la vida o el texto).
Copiar eso obliga a tener una pantalla que se conserva entre cuadros, y
cualquier marca olvidada deja restos. Funcionó mejor pintar en cada cuadro
la habitación entera con el estado actual (rejas, antorchas...) y usar las
marcas del original solo para el orden de dibujo con los personajes. La
barra de abajo, igual: se pinta cada cuadro con el mismo estado (vida,
texto) que el original pinta cuando cambia.

## Sonido que no depende de oírse (2026-12-12)

El juego espera a que acabe una música (el príncipe agachado al principio
del nivel 1, la introducción, la muerte). Si «¿suena aún?» se pregunta a la
tarjeta de sonido, el juego cambia cuando el sonido está apagado (en las
pruebas) o con otra salida. Funcionó contar la duración en ticks del juego
(60 por segundo) desde lo que dura el sonido: muestras ÷ frecuencia, o el
último evento del MIDI. Para MIDI el original espera algo más que la
canción: midiendo dos músicas en un vídeo sobraban 55 y 52 ticks, así que
se añade una cola fija de 53. Las pruebas van sin abrir la salida de sonido
y el juego avanza igual.

## Datos escondidos en el código (2026-12-12)

La fuente de los textos no está en ningún `.DAT`: está dentro de
`PRINCE.EXE`, fuera del segmento de datos. Se encontró siguiendo un puntero
lejano (`DS:3152` → `1aec:0000`); el segmento de un puntero guardado en el
archivo cuenta desde el principio de la imagen del programa (antes de
recolocarlo), así que la posición en el archivo es 0x940 + segmento × 16 +
desplazamiento. Así se lee del ejecutable del jugador, sin copiarla.

## La música FM: traducir el controlador, no imitar el sonido (2026-12-12)

La música por el sintetizador MIDI del sistema sonaba "rara" comparada con
un vídeo del original: el juego se oía con una Sound Blaster, cuyo chip FM
(OPL2) toca los MIDI con instrumentos propios del juego. Lo que funcionó:
leer el controlador AdLib que lleva el propio ejecutable (cada función, sus
tablas de frecuencias y operadores) y traducirlo tal cual, alimentando un
emulador exacto del chip (Nuked OPL3). Los instrumentos y las tablas se
leen de los archivos del jugador. El emulador se mezcla en nuestra salida de
sonido, así que suena igual en todos los sistemas, sin depender del MIDI de
cada uno.

Para comprobarlo sin oírlo: una orden que escribe la canción a un WAV
(`--test-music n`), y comparar con el audio del vídeo nota por nota (qué
nota domina cada segundo). Coincidieron casi siempre; las diferencias
sueltas vienen de que el vídeo y nuestro reloj no avanzan exactamente igual.

## Traducir la inteligencia de los enemigos tal cual (2026-12-12)

Los guardias deciden con números al azar y tablas por habilidad. En vez de
imitar "cómo pelean", se tradujo cada función del ejecutable con sus tablas
(leídas del ejecutable del jugador) y su mismo generador de azar. Para
comprobarlo sin jugar: el registro de juego escribe también el guardia (sitio,
cuadro, vida) en cada cuadro, y unas pulsaciones de prueba (avanzar y golpear
a ritmos distintos) dan peleas que se pueden leer. Una distancia mal elegida
en la prueba parece un fallo ("el príncipe no acierta") y es el juego
haciendo lo correcto: mirar las posiciones antes de cambiar código.

En el descompilado apareció una variable leída sin darle valor (una
distancia en el control de la sombra): mirar el desensamblado confirmó que
el original lee basura de la pila; se puso un valor fijo que da el mismo
efecto.

## Escenas como listas de pasos (2026-12-13)

- **Qué funcionó**: las escenas del original son funciones que llaman a
  «haz N cuadros», «pon esta secuencia», «suena esto». Se tradujeron a listas
  de pasos (`CutsceneOp`) que se ejecutan de uno en uno en cada tick. Así el
  bucle principal sigue mandando (ventana, sonido, teclas) y la escena se puede
  cortar con una tecla en cualquier punto.
- **Funciones que solo salen en tablas**: Ghidra no crea funciones a las que
  solo apunta una tabla de punteros (`DS:10b2`). `tools/ghidra/DecompileAt.java`
  crea la función en cada dirección dada y la descompila.

## Inicializar lo que el original borra al empezar (2026-12-13)

- **Qué pasó**: la demostración fallaba y el juego normal no, porque el
  jugador nunca corre en el primer cuadro libre de un nivel. El original borra
  los datos de colisión al empezar cada nivel; sin eso, un cuadro compara con
  basura.
- **Lección**: al traducir el arranque de un nivel, copiar también las
  funciones de limpieza (rellenar con −1, poner a 0) aunque parezcan no hacer
  nada; los casos raros (demostración, reinicio) dependen de ellas.

## Pausar todo de verdad, también la música MIDI (2026-12-13)

- Qué funcionó: el audio por SDL se pausa con `SDL_PauseAudioStreamDevice`
  (la música emulada se genera en su callback, así que su tiempo también se
  para). La MIDI la manda un hilo propio: al pausar apaga las notas
  (controladores 120 y 123), apunta cuáles sonaban y corre su reloj lo que
  duró la pausa; al seguir las vuelve a tocar. Así la canción sigue justo
  donde estaba.
- El volumen de la MIDI, escalando el controlador 7 de cada canal (el de la
  canción × el del jugador), no con `midiOutSetVolume`, que en Windows puede
  tocar el volumen de todo el sistema.
- Cambiar de aparato a media canción: cada reproductor sabe empezar desde un
  punto (manda lo que la canción fijó antes, como instrumentos y
  controladores, pero no sus notas) y el juego cuenta cuánto lleva sonando.

## Leer hasta el último byte del formato (2026-12-13)

- Qué pasó: el sonido de la puerta (altavoz, se repite) se callaba al primer
  paso. Las notas son de 3 bytes, pero la marca de final del recurso son 2:
  el lector pedía 3 y lo daba por terminado sin repetir.
- Lección: comprobar los límites con los datos reales (dónde acaba cada
  recurso), no solo con el tamaño de una entrada normal.

## Emular chips de sonido antiguos sin silbidos (2026-12-13)

- Qué funcionó: traducir el controlador de música del propio juego (que
  convierte MIDI en escrituras a puertos) y emular solo el chip, escrito a
  partir de lo que hace cada registro (sin código de otros emuladores, sin
  líos de licencias). Cada chip, con lo que el controlador usa de verdad
  (aquí ni ruido ni envolventes del chip).
- Una onda cuadrada muestreada sin más silba (se cuela el aliasing) en las
  notas agudas. Calcular la media exacta de la onda en cada muestra (su
  integral entre dos fases) lo quita sin filtros y cuesta casi nada.
- Varios controladores comparten el secuenciador: una clase base con el
  tiempo de la canción, las llamadas periódicas (60 por segundo, lo que
  devuelve la función de empezar) y el reinicio al acabar; cada controlador
  solo traduce sus funciones.
- Igualar el volumen de los aparatos midiendo el RMS de una misma canción
  generada en WAV (`--test-music`), para que cambiar de aparato no dé un
  salto de volumen.

## Movimiento suave en un juego de dibujos fijos (2026-12-13)

- No se inventan dibujos: el juego sigue a su ritmo y solo se desliza cada
  dibujo entre donde estaba y donde está, rehaciendo el cuadro en cada
  refresco del monitor (la habitación, y luego la lista de personas del
  cuadro con sus posiciones movidas). La lógica no se toca: comparar el
  registro de juego de una misma prueba en los dos modos (idéntico).
- Primero comprobar que el cuadro rehecho sin mover nada es igual, píxel a
  píxel, al del juego (y que la comprobación avisa cuando sí hay cambios).
- Deslizar la posición **donde se pinta el dibujo** (con el desplazamiento
  propio de cada imagen), no la posición lógica del personaje: con la
  lógica, al arrancar a correr o al girarse se deslizaba hacia atrás.
  Medirlo: el centro de los píxeles del personaje tick a tick en los dos
  modos.
- Lo que va pegado a otro (la espada, la sangre) se mueve lo mismo que su
  dueño; su propia posición salta con cada dibujo y se separaba de la mano.
- No deslizar cuando el dibujo se refleja (darse la vuelta), al cambiar de
  habitación ni en pasos más largos que cualquier carrera o caída (subir o
  bajar un piso): ahí el original salta de sitio.
- Resultado: se quitó. Con dibujos hechos para 12 cuadros por segundo, el
  dibujo que se desliza sin cambiar de postura se ve feo (patina). En un
  juego de dibujos fijos, no merece la pena; sí en uno 3D como *Alone 4*.

## Filtro CRT sin shaders (2026-12-13)

- Con el renderizador de SDL basta: el cuadro agrandado, el mismo cuadro
  otra vez sumado (`SDL_BLENDMODE_ADD`) a un 25 % para recuperar brillo, y
  encima una textura de 1 píxel de ancho y tantas filas como la imagen con
  la sombra de cada fila (negro con más transparencia en el centro de cada
  línea del juego), estirada a lo ancho.
- Comprobar el brillo medio de la ventana con y sin filtro (aquí 66,1 y
  65,9): las líneas oscuras solas apagan la imagen.
- Para verlo en pruebas hace falta capturar la ventana, no el cuadro del
  juego: `SDL_RenderReadPixels` justo antes de `SDL_RenderPresent`.

## Otras tarjetas gráficas con las mismas imágenes (2026-12-13)

- Antes de buscar archivos aparte, mirar la cabecera de las paletas: aquí
  cada grupo de imágenes traía ya sus tablas para CGA y EGA (cuatro por
  color: columna par/impar y filas alternas, una trama de 2×2). Solo los
  decorados tienen archivos propios por tarjeta.
- Convertir al dibujar, no al cargar: así el cambio de tarjeta desde el
  menú es inmediato (solo se vuelven a cargar los decorados), y cada cuadro
  guarda en qué modo se dibujó para no mezclar colores bajo el menú.
- Las paletas fijas de cada tarjeta, como las pone el ejecutable (los
  registros de la EGA, el modo de la BIOS en CGA), y no como "deberían"
  ser: el juego cambia el color 13 del EGA a negro para tener un negro que
  no sea transparente.
- Buscar todas las comprobaciones del modo en el ejecutable (aquí unas 25
  funciones): hay diferencias de dibujo escondidas (muros del palacio,
  sombra, textos) que no salen de las imágenes.
- Las transiciones también cambian por tarjeta: sin paleta que oscurecer,
  el juego usa una persiana (filas de 5 en 5). Las que imitan otra tarjeta
  (Tandy como EGA, Hercules con los dibujos del CGA) salen casi gratis una
  vez hechas las primeras; mirar en qué se separan (aquí, la sombra y los
  destellos).

## Launcher de una colección (2026-12-13)

- Para una colección, el orden juego → versión → carpeta deja crecer la lista sin rehacer la pantalla: cada versión con su carpeta y su comprobación.
- No ofrecer una elección que la carpeta no puede dar: si dos versiones tienen archivos distintos (aquí la 1.0 y la 1.3), el launcher **detecta** cuál hay por el ejecutable (tamaño y CRC) y lo dice, en vez de dejar elegir.
- La imagen de cada versión puede salir de la copia del jugador sin meter el motor en el launcher: el juego tiene una opción (`--title-picture`) que dibuja su pantalla de título en `UserData` y termina; el launcher la llama y la carga.
- Con Dear ImGui, botones invisibles uno encima de otro: se queda el ratón el que se dibujó **primero**. Si hay un panel encima, los de debajo no se crean (no solo se desactivan).
- Probar un launcher sin molestar: ventana oculta (`SDL_WINDOW_HIDDEN`) y `SDL_RenderReadPixels` en el tercer cuadro (ImGui coloca algunas cosas en los primeros).
- Antes de diseñar, una maqueta con varias opciones que se puedan tocar ahorra rehacer el programa: se puede quedar el orden de una y el estilo de otra.

## Traducir textos que el juego guarda como dibujos (2026-12-13)

- **Qué pasaba**: las páginas de la historia y los letreros del título no
  son texto sino imágenes; y no se pueden incluir dibujos del juego en el
  proyecto.
- **Primer intento**: recortar las letras de la copia del propio jugador
  al arrancar (solo se guardaba *dónde* estaba cada letra). Funcionaba, pero
  el texto inglés no tiene todas las letras (faltan E, T, j, q, x, z…): cada
  traducción tenía que evitarlas, y otro idioma necesitaría otras.
- **Qué funcionó**: letras propias, dibujadas a mano con las medidas del
  original (alto de mayúsculas y minúsculas, grosor del trazo, separación),
  en un archivo de texto (`#` y `.`) fácil de retocar. Para comprobar el
  estilo se escribe el texto inglés con ellas y se pone al lado de la página
  original. La letra grande decorada del principio: la del juego si el
  texto empieza por ella; si no, la mayúscula propia agrandada.
- **Si se recorta de un dibujo**: no separar las letras por columnas vacías
  (con serifas se tocan); separarlas por trozos unidos (8 vecinos) y juntar
  con su letra los trozos que caen dentro de sus columnas (el punto de la i).
- **El marco manda**: si la página se alarga, se acorta el texto; el marco no
  deja más renglones.
- **Tildes en una fuente de 7 filas**: en minúsculas hay sitio arriba; en
  mayúsculas no, así que la letra pierde una de sus filas repetidas (la O
  tiene varias iguales) y la tilde cabe dentro del renglón, como hacían las
  fuentes de 8 puntos de la época. Solo donde no hay sitio (la barra de
  abajo): en el menú, con espacio entre renglones, la tilde va encima y la
  letra queda entera.
- **Mirar los textos originales que *no* se ven**: los mensajes ingleses de
  la barra no tienen letras con cola porque el original las cortaría (el
  texto acaba en el borde de la pantalla). Una traducción las trae; hay que
  probar a propósito cada letra con cola y con tilde en cada sitio.
- **La fila libre de encima**: la barra de abajo tiene una fila vacía sobre
  el texto. Con ella la tilde de una mayúscula sube y la letra pierde una
  sola fila (con dos parecía minúscula: la «Í» de «NÍVEL»). Si el texto
  tiene colas, esa fila ya la usa la línea, que sube.
- **Otro alfabeto con las letras del juego**: para el ruso se dibujaron
  solo las cirílicas que no tienen forma latina (А, В, Е, К, М... se toman
  de la fuente original). Así el texto ruso queda en el mismo estilo y hay
  la mitad de letras que dibujar. Ojo: las minúsculas к, м, н, т, в tienen
  forma de mayúscula pequeña, no de la latina.
- **Probar cada texto en su sitio sin jugar**: un archivo de idioma de
  prueba que pone cada frase en el texto del nivel (`level = ...`) y una
  captura por frase enseña toda la barra de abajo en un minuto.

## Otra versión del mismo ejecutable (2026-12-13)

- **Emparejar funciones por su huella**: la secuencia de instrucciones sin
  direcciones ni desplazamientos (`FunctionPrints.java`) empareja de golpe
  la mitad de las funciones; las demás salen siguiendo las llamadas de las
  ya emparejadas (si A ↔ A', la n-ésima llamada de A ↔ la n-ésima de A',
  `CallLists.java`). Después basta con comparar el descompilado
  normalizado (sin direcciones) de cada pareja: casi todas las diferencias
  eran solo direcciones movidas.
- **Traducir direcciones por tramos, no una a una**: los datos se mueven en
  bloques corridos. Comparar los dos segmentos de datos da los tramos y su
  desplazamiento, y dentro de cada tramo cada byte distinto se explica
  (puntero movido o cambio real). Ojo: **una tabla de punteros al código
  sale distinta entera** y la comparación la deja fuera aunque esté en su
  sitio; hay que mirar los huecos entre tramos y no darlos por perdidos.
- **Código alineado byte a byte**: para trozos sin funciones claras (las
  escenas, llamadas por punteros), alinear el código de las dos versiones
  da la tabla de direcciones equivalentes.
- **Un ejecutable que no se parece a nada puede estar comprimido**: un
  tamaño distinto y el texto «Packed file is corrupt» delatan EXEPACK.
  Descomprimido, una "versión rara" resultó ser la misma con los textos
  traducidos y la protección quitada: se soporta gratis.
- **Las pruebas descubren lo que la comparación no ve**: saltar de nivel
  con el truco y mirar las capturas encontró las escenas que faltaban.


## Estudiar un juego de consola sin emularlo en el motor (2026-12-14)

- **El emulador como instrumento, no como motor**: Mesen 2 en modo de
  prueba (`--testrunner`, sin ventana útil, sin sonido) con scripts Lua que
  escriben archivos: qué instrucciones se ejecutan y con qué banderas, en
  qué cuadro empieza cada rutina, qué lee de la ROM y la memoria completa
  (RAM, vídeo, paleta, registros) en un cuadro elegido. Así se sabe dónde
  mirar en el código y se comprueba lo hecho, pero el motor no emula nada.
- **Desensamblar con las banderas reales**: en el 65816 el tamaño de cada
  instrucción depende de las banderas M y X; Ghidra las pierde entre
  rutinas. Un desensamblador propio que use las banderas grabadas en la
  traza de Mesen sale sin errores.
- **Comprobar byte a byte**: el descompresor se da por bueno cuando su
  salida es igual a la memoria de Mesen justo al acabar la rutina, y cuando
  cada recurso termina exactamente donde empieza el siguiente.
- **Un dibujante de prueba antes que el motor**: un prototipo en Python del
  chip de imagen alimentado con la memoria de Mesen dio el título idéntico
  punto por punto; después el C++ se compara igual, buscando el cuadro
  equivalente (el emulador muestra la imagen con algún cuadro de retraso).
- **El tiempo de CPU sí se mide**: lo que la consola tarda en descomprimir
  con la pantalla apagada no está escrito en el código; se mide en Mesen y
  se apunta como medido.
- **Pasar a C++ un programa lineal con esperas**: una cola de pasos (acción
  y cuadros que espera después); los bucles con condición se vuelven a
  poner al principio de la cola. Cada paso, con la dirección de la ROM que
  copia.

## Un programa por versión cuando los motores no comparten nada (2026-12-14)

- En una trilogía con el mismo motor (*Alone in the Dark*), un solo
  programa ahorra repetir casi todo. Con dos versiones del mismo juego que
  por dentro son juegos distintos (PC y consola: otros datos, otro dibujo,
  otro sonido, otros niveles), juntarlas no ahorra nada y las ata: un error
  de compilación en una deja sin la otra y unas opciones compartidas hacen
  que cambiar una rompa la otra.
- Se hizo así: una biblioteca común (`util` + `platform`: ventana, sonido,
  mando, `UserData`) y un ejecutable por versión, cada uno con su `core/` y
  su `app/`; cada versión escribe sus opciones y su registro en su propia
  carpeta de `UserData`; el launcher es el único que conoce todas y arranca
  el programa de la elegida.
- Regla: al cambiar algo de lo común se prueban todas las versiones.
- Android pide un solo programa por aplicación: ahí se juntan al
  empaquetar, sin mezclar el código.

## Una versión de consola traducida de otra: buscar sus rutinas por las constantes

- La lógica de juego de *Prince of Persia* de Super Nintendo es una
  traducción casi línea a línea de la de Apple II (mismas variables por
  personaje, mismos guiones de animación, mismas comparaciones), aunque los
  gráficos y los niveles son otros. Leer el 65816 sin guía es lento; con el
  código de Apple II al lado, cada rutina se reconoce por sus constantes.
- Lo que funcionó: buscar en la ROM los bytes de una serie de comparaciones
  característica de una rutina del original (por ejemplo `CMP #6`,
  `CMP #5`, `LDA posición`, `CMP #109` de `CHECKFLOOR`) con un patrón
  binario; aparece en un solo sitio y desde ahí se sigue a las llamadas.
  Las tablas y constantes propias de la consola (alturas de las filas,
  números de secuencia) se leen después en esa rutina, no se suponen.
- Para comprobar la lógica sin imágenes: grabar en el emulador, cuadro a
  cuadro, los 16 bytes del personaje mientras el juego se juega solo (o con
  pulsaciones de guion), y comparar con los mismos bytes del motor propio
  turno a turno. Si los bytes coinciden, el dibujo solo puede fallar en la
  parte de dibujar.
- Las capas que la consola compone a mano (losetas fabricadas juntando dos
  piezas con máscara, por falta de capas) se pueden comprobar por el mapa y
  las losetas en memoria antes de mirar la imagen: si memoria y vídeo son
  iguales al emulador, la imagen también.

## Comparar una demostración grabada en el emulador (2026-12-15)

- **Qué funcionó**: la demostración de un juego es una partida que se juega
  sola con un guion fijo, la misma cada vez. Grabar en el emulador, cuadro a
  cuadro, unos pocos bytes del personaje (habitación, posición, postura) y
  sacar los mismos con una opción de pruebas del motor (`--test-watch`), y
  comparar solo **los cambios** (no los cuadros), encuentra el primer fallo
  aunque los dos vayan unos cuadros desfasados. Así salió un error al cambiar
  de habitación hacia arriba que en partida parecía una muerte sin motivo.
- **Qué no**: alinear los dos registros buscando el desfase con más cuadros
  iguales: al principio casi todo está quieto y cualquier desfase «acierta».
  Mejor alinear por el primer cambio de un valor que se sabe que cambia
  (el comienzo del nivel).

## Probar estados difíciles de alcanzar escribiendo en la memoria (2026-12-15)

- **Qué funcionó**: una opción de pruebas que escribe un byte de la memoria
  del juego en un cuadro dado (`--test-poke`), lo mismo que se hace en el
  emulador con un script. Por ejemplo, poner «siguiente nivel» en el nivel 1
  enseña la ventana de fin de nivel y el fundido sin jugar el nivel entero, y
  se compara con el emulador haciendo lo mismo.


## Comparar por turnos y no por cuadros (2026-12-15)

- **Qué funcionó**: cuando el juego piensa en turnos (varios cuadros cada
  uno), volcar la misma zona de memoria al principio de cada turno en el
  emulador (un punto de parada en la dirección del turno) y en el motor, y
  emparejar turno con turno. El primer turno distinto dice qué falta, aunque
  la consola tarde a veces más cuadros que el motor. Con eso salieron cosas
  que no se ven en pantalla: una lista de memoria que la ROM borra al empezar
  el nivel (con la semilla del azar), un fondo animado que gasta números al
  azar, un contador que salta una comprobación dos turnos.
- **Qué no**: comparar capturas en el mismo cuadro: los retrasos de la
  consola (copias a vídeo con un tope por cuadro) las desfasan y todo parece
  distinto.

## Separar el volumen de la música y de los efectos en un chip que los mezcla (2026-12-15)

- **Qué funcionó**: si el chip de sonido mezcla todo, mirar con qué muestra
  suena cada voz. En este juego el programa de sonido numera las muestras de
  los efectos aparte (desde 0x40); el mezclador aplica a cada voz el volumen
  del grupo de su muestra, en cada momento.
- **Qué no**: separar por voces. Los efectos usan siempre las voces 6 y 7,
  pero la música también las usa cuando no hay efecto; volcar los registros
  del mezclador en varios momentos de una canción lo enseñó.
- **Cuidado**: aplicar el volumen solo al mezclar, no a la salida de la voz,
  porque la voz siguiente puede usarla para modular su tono.

## Una consulta que deja su resultado en una variable común (2026-12-15)

- **Qué pasó**: el original pregunta por tres casillas una tras otra y usa,
  después de cada pregunta, la columna que esa pregunta dejó en una variable
  global. Traducido como «pedir las tres y luego mirar», la variable era
  siempre la de la última y el personaje se colocaba mal.
- **Lección**: al traducir código de ensamblador, mantener el orden de las
  llamadas cuando dejan algo en memoria común, aunque parezcan funciones
  puras.

## Dos ediciones de una ROM con un solo motor (2026-12-15)

- **Qué funcionó**: alinear las dos ROM por trozos de código iguales (buscar
  secuencias de bytes de una en la otra) para ver qué se movió y cuánto. Lo
  que solo se movió va por pares de direcciones (una pequeña estructura con
  las dos y una función que elige según la ROM cargada); comprobar cada par
  byte a byte antes de usarlo. Lo que de verdad es distinto (otro logo, otras
  escenas, otra fuente) se escribe aparte y se elige igual.
- **Qué funcionó también**: dentro de un trozo grande movido, la distancia
  suele ser fija por tramos; medirla con dos o tres puntos ahorra buscar
  cada dirección.
- **Qué no**: dar por hecho que lo que falta en una edición no se nota en la
  otra. Un borrado de la memoria de vídeo que faltaba no se veía en la
  americana y en la japonesa dejaba basura: comparar las dos con el
  emulador destapa errores viejos.
- **Cómo se comprobó**: las mismas pruebas para las dos (demo grabada en el
  emulador comparada cambio a cambio, capturas de los mismos cuadros).

## Traducciones de aficionados como parches en memoria (2026-12-16)

- **Qué funcionó**: aplicar el parche IPS a la copia de la ROM en memoria al
  arrancar, nunca al archivo. Se comprueba dos veces por CRC: la ROM antes
  (la que el parche espera) y el resultado después (el de la traducción
  buena). Si algo no cuadra, el juego sale en su idioma y el registro dice
  por qué. Una ROM ya parcheada por el jugador se reconoce por el CRC del
  resultado.
- **Qué hubo que cambiar**: un motor reconstruido solo ve la traducción en
  lo que lee de la ROM. Los textos que el código escribía a mano (letreros)
  se pasaron a leer de la ROM, como hace su propio código. Un parche que
  cambie código, no datos, no tendría efecto en un motor así.

## Movimiento suave sin tocar el ritmo del juego (2026-12-16)

Un juego que avanza a pocos cuadros por segundo (*Prince of Persia* de DOS,
12) se puede mostrar a la velocidad de la pantalla sin cambiar su lógica:

- **Qué funcionó**: guardar, en cada cuadro de juego, lo que se dibuja antes
  de los personajes (la habitación), la lista de cosas que se mueven (con
  quién es cada una) y las marcas de qué baldosas se pintan encima. Entre dos
  cuadros, volver a pintar esa lista con cada cosa desplazada hacia su sitio
  anterior, la fracción de tiempo que falta. Así las baldosas delanteras
  (columnas, puertas) siguen tapándolas bien; se juntan las marcas de los dos
  cuadros para que también tapen el sitio de antes.
- **Emparejar** cada cosa con ella misma en el cuadro anterior por dueño
  (el cuerpo decide; la espada y la sangre de un personaje se mueven igual
  que él), y no moverla si cambió de habitación o saltó demasiado (un salto
  así es un sitio nuevo, no un movimiento).
- **Seguir el cuerpo, no el dibujo**: la primera versión seguía el borde del
  dibujo, y cada postura tiene otro ancho y otro encuadre (y mirando a la
  derecha el borde es el derecho): al cambiar de movimiento o girarse daba
  un tirón. Lo que funcionó: el centro de los puntos visibles de cada dibujo
  (en espejo si mira al otro lado) y la línea de los pies. Medido siguiendo
  los colores del personaje en una captura por tick: ningún salto de más de
  3 píxeles al arrancar, frenar, girarse, saltar o agacharse (sin la opción,
  19, uno de 24).
- **Lo que no se puede**: inventar dibujos intermedios. La animación sigue
  cambiando de dibujo al ritmo del juego; solo se desliza la posición.
- **Precio**: la imagen va un cuadro de juego por detrás (hace falta conocer
  el siguiente para ir hacia él). Por eso es una opción, apagada de entrada.
- **Pausa**: si un cuadro de juego no dibujó nada nuevo, se muestra el último
  tal cual (si no, se repetiría el último tramo una y otra vez).
- **Lo que se abre** (rejas, puertas) se dibuja con su apertura a mitad de
  camino, volviendo a pintar la habitación con una copia del nivel. Si la
  apertura cambia menos de un píxel por cuadro (la reja que sube), no hay
  nada que repartir: ya va todo lo suave que se puede.
- **En una consola (Super Nintendo)** no hace falta guardar nada aparte: la
  imagen sale de la tabla de sprites y la memoria de vídeo, así que basta
  con marcar de quién es cada sprite al dibujarlo, copiar la tabla, mover
  los de cada personaje y volver a hacer la imagen. Los sprites tapados por
  el fondo siguen tapados (el chip decide por prioridad). Seguir a cada uno
  por la esquina de su dibujo dio tirones peores que sin suavizar (cada
  postura tiene otro encuadre); por el centro de sus puntos visibles, pasos
  de menos de 2 píxeles. Pero a lo alto, el punto más bajo sube y baja con
  los pies: ahí va mejor la altura que guarda el juego. Y cada paso nuevo
  debe salir de donde se veía el dibujo, no de su sitio anterior: si el
  paso anterior aún no había terminado (por ejemplo, tras estar quieto),
  el dibujo saltaba al cambiar de movimiento. Y medir con la misma regla: las capturas
  "normales" también salen suavizadas, si no la comparación miente.
- **Como opción de FPS** (ORIGINAL, 30, 60, 120) y no un sí/no: el jugador
  elige cuántas imágenes por segundo; el techo es el refresco de la pantalla
  (con sincronía vertical; sin ella saldrían imágenes cortadas).


## Un dibujo de alta resolución en un menú de 320x200 (2026-12-16)

- **Qué no funcionó:** reducir el dibujo del mando al tamaño del juego (124 px de ancho, 4 colores): se distinguía todo, pero quedaba feo y muy pixelado al lado de un dibujo pensado fino.
- **Qué funcionó:** una capa encima del cuadro, 4 veces más fina (1280x800 para un cuadro de 320x200), con transparencia: el menú dibuja ahí el mando (16 colores con sus bordes suavizados) y las líneas a cada botón (con bordes suaves, calculando cuánto cubre la línea cada píxel), y la ventana la estira suave sobre el mismo rectángulo que el cuadro. Los textos siguen en el cuadro con la letra del juego, así que todo encaja con el resto del menú. La capa se rehace solo cuando cambia la fila elegida, y la ventana solo la vuelve a subir cuando cambia su versión.
- **Pedir el dibujo:** solo con líneas sobre fondo negro, márgenes amplios y una imagen de referencia de las proporciones. Pedir «líneas gruesas para que se vea pequeño» o forzar detalles (gatillos más altos, vista desde arriba) daba dibujos peores.
- **Guardarlo como código:** una herramienta escribe un `.inc` con la paleta, los píxeles en tramos (cuántos y de qué color) y el centro de cada botón; el programa no necesita archivos de imágenes al lado y el dibujo de origen se queda en `assets/`.
- **Cambiar botones:** los botones guardan su acción y, al elegir uno nuevo, los dos se la cambian; así nunca hay dos botones con la misma. En el menú, A, B y Start hacen siempre lo mismo (elegir, volver), sea cual sea su acción en el juego, para que nadie se quede sin poder salir.
- **Clics en pruebas:** el menú sabe dónde está cada línea al dibujarse; las pruebas que no dibujan entre pasos deben dibujar el cuadro antes de un clic simulado.

## Un chip de imagen dibujado en cada imagen, también en Debug (2026-12-16)

Con las imágenes intermedias (opción de FPS) el chip de imagen de la consola
se dibuja hasta 120 veces por segundo, y la compilación de depuración es la
que se usa al probar:

- **Qué funcionó**: medir antes de tocar (una orden de prueba que cronometra
  la imagen y cada filtro); guardar las tablas de trabajo entre imágenes;
  leer cada baldosa una vez para sus 8 puntos; calcular las ventanas una vez
  por línea; saltar los sprites que están fuera de la pantalla; y en los
  bucles de cada punto, punteros directos: en Debug cada acceso a una tabla
  de la biblioteca estándar se comprueba y era la mitad del tiempo. De 18,9
  a 5,1 ms en Debug y de 4,4 a 1,8 ms en la normal.
- **Comprobar que nada cambió**: capturas de referencia antes (demos,
  historia, final, niveles, menús; más de mil) y comparar byte a byte
  después.
- **Una librería ajena lenta en Debug** (xBRZ): su propio CMakeLists.txt
  quita `/Od /Ob0 /RTC1` y pone `/O2` solo para su carpeta, sin tocar el
  resto.
- **Repartir imágenes con la sincronía vertical**: esperar a la hora exacta
  hace perder refrescos (la imagen que llega un pelo antes espera al
  siguiente); con medio intervalo de margen, la pantalla marca el ritmo.

## Un mismo dibujo para dos juegos, en otros colores (2026-12-16)

El menú de controles de Super Nintendo usa el dibujo del mando del menú de
DOS, en los colores de las ventanas de la consola (contorno blanco, dentro
azul marino, alrededor transparente para que se vea la ventana):

- **Qué funcionó**: tomar cada uno de los 16 colores del dibujo como una
  mezcla de sus dos colores de origen (el dorado del contorno y el gris
  azulado de dentro) sobre negro, calculando cuánto lleva de cada uno, y
  rehacerlo con los dos colores nuevos; lo que no lleva nada de ninguno
  (el negro de alrededor) queda transparente y lo que lleva un poco (los
  bordes suavizados), medio transparente. No hace falta otro dibujo ni
  saber qué número de color es cada parte.
- **Compartirlo sin que una versión use la otra**: el dibujo pasó de la
  carpeta del juego de DOS a la parte común (`platform/padPicture`), que
  lo dibuja en los colores que se le den; se comprobó que la página de DOS
  quedaba idéntica, byte a byte, y que al rehacer el `.inc` con su
  herramienta salían los mismos datos.
- **Encajar letras de baldosas con una capa fina**: las etiquetas van en
  las filas de 8 puntos de la consola y las líneas de la capa salen de sus
  posiciones calculadas; con 8 puntos por fila, las etiquetas de un lado
  en filas seguidas parecían una palabra («RRYXBA»): mejor una fila de por
  medio y el dibujo más grande, ocupando la pantalla entera.
- **Esperar una tecla dentro de un juego que lee el mando**: mientras se
  espera, el juego recibe el mando suelto y el programa le pasa la
  siguiente tecla o botón aparte; luego espera a que se suelte, para que
  esa pulsación no haga nada más en el menú.

## Llevar el proyecto a Linux (2026-12-16)

- **Qué funcionó**: escribir desde el principio las piezas comunes con su
  parte para cada sistema (el launcher, el actualizador, el sonido), como en
  los proyectos hermanos; al compilar con GCC solo salió un error (una
  expresión `?:` con un `std::atomic<float>` y un `float`, que MSVC acepta)
  y dos avisos de textos que podían no caber.
- **Nombres de archivo**: en Linux `PRINCE.EXE` y `prince.exe` son archivos
  distintos y las copias del juego vienen de las dos formas; la lectura de
  archivos busca, si no lo encuentra, el mismo nombre en su carpeta sin
  mirar mayúsculas. Comprobado con una copia con todo en minúsculas.
- **Comparar con Windows**: las mismas pruebas con capturas en los dos
  sistemas y comparar byte a byte (salieron idénticas); en Linux con
  `SDL_VIDEO_DRIVER=offscreen` y `SDL_AUDIODRIVER=dummy` no se abre nada en
  la pantalla. Una prueba de DOS salía distinta, pero también cambiaba entre
  dos ejecuciones en Windows (el juego toma números al azar del reloj, como
  el original): antes de culpar al sistema, repetir la prueba en el mismo.
- **Compilar en WSL**: leer el código desde `/mnt/d` es lentísimo; copiarlo
  al disco de Linux con `rsync` y compilar allí tarda unos minutos. Lanzar
  `wsl.exe` con `< /dev/null`: un programa que lea la entrada lo deja
  esperando para siempre.
- **El paquete**: un `.tar.gz` (conserva la marca de ejecutable) con
  `-static-libstdc++ -static-libgcc`, para no pedir nada al sistema; hecho en
  Ubuntu 24.04, funciona en sistemas de esa época o más nuevos.
- **Lo que no hay en Linux**: el sintetizador MIDI del sistema; esa opción
  no se ofrece allí y unas opciones traídas de Windows pasan a Sound
  Blaster.
- **La versión de jugadores no tiene órdenes de prueba**: lanzada con
  `--test-shot` se abre de verdad y se queda esperando; para probar el
  paquete, poner dentro los programas de desarrollo.

## El icono de la colección (2026-12-21)

- Se siguió lo aprendido en AITD4: dibujado por un script (`tools/makeIcon.py`,
  a 2048 y reducido con Lanczos), un `.ico` con todos los tamaños de Windows
  y un `.rc` en cada programa, sin código; SDL3 lo toma para la ventana.
- Un trazo de grosor uniforme sale liso si se dibuja como un anillo relleno
  (la figura menos la misma figura metida hacia dentro), no con una línea
  gruesa de muchos tramos, que deja dientes en cada unión.
- En los tamaños de 24 píxeles o menos se dibuja otra versión más sencilla
  (solo el arco de fuera, más grueso): el detalle fino se vuelve mancha.
- En Linux el `.rc` no existe: el programa pone el icono en su ventana
  (`SDL_SetWindowIcon` con una imagen de 64x64 incluida en el código).
- La descripción del `.exe` (`VERSIONINFO`): `FileVersionInfo` de .NET la
  devuelve vacía aunque está bien; el Explorador sí la muestra. Para
  comprobarla, leerla como el Explorador (`Shell.Application`,
  `GetDetailsOf`).

## Letras que el juego toma de la máquina (FM Towns)

- **Qué pasó**: el texto japonés de la versión de FM Towns no lleva sus letras: el programa las lee de la ROM de letras de la máquina (puertos `0xFF94-0xFF97`). Esa ROM es como una BIOS: no es del juego y no se puede repartir ni pedir a cada jugador.
- **Qué funcionó**: hacer el dibujo igual que el juego (negrita, borde, colores, todo como el código) pero con una fuente libre del mismo tamaño (Shinonome, 16 × 16, dominio público), solo con los caracteres que usan los textos del juego, sacados por una herramienta a un archivo del código. Con la ROM de la máquina en las pruebas (una opción solo de desarrollo) el resultado es igual píxel a píxel al emulador; así se separa lo que es del dibujo de lo que es de la fuente.
- **Para otros juegos**: antes de copiar unas letras, mirar de dónde las lee el programa; si son de la máquina, buscar una fuente libre de la misma rejilla y comprobar la altura de la línea base con números (aquí, la mayoría de los caracteres casan sin moverlos).

## Un descompresor de muchas órdenes, sacado ejecutándolo (FM Towns)

- **Qué pasó**: la compresión de los muñecos y niveles de FM Towns tiene 11 tipos de orden y, en varios, 14 o 16 formas según 4 bits (unas 150 variantes, cada una un trozo de código distinto que lee bytes y los coloca en un grupo de 4). Copiarlas a mano una a una era lento y fácil de equivocar.
- **Qué funcionó**: ejecutar el propio descompresor del programa en un emulador de CPU desde Python (Unicorn, modo de 16 bits): para cada orden, una entrada con bytes de valores distintos (`11 22 33 44`) y el estado anterior también con valores distintos; por el valor de cada byte de salida se sabe de dónde vino (leído en tal orden, fijo, o del grupo anterior). Eso da una tabla pequeña. Después, el mismo emulador da la salida exacta de cada archivo para comparar la versión propia (primero en Python, luego en C++), sin tocar el proyecto.
- **Qué no**: las formas que el programa no usa saltan a código cualquiera; con el método salen como basura, y hay que dejarlas fuera (nuestro código las trata como error).
- **Para otros juegos**: cuando una rutina es una gran tabla de casos parecidos, sacar su comportamiento ejecutándola con entradas marcadas y comprobar luego archivo por archivo contra el original.

## Traducir la lógica de un juego comparando su memoria en cada paso (FM Towns)

- **Qué pasó**: la lógica del juego (príncipe, guardias, trampas, espadas) son cientos de rutinas que tocan cientos de variables; un error pequeño (un salto al revés, un orden de llamadas) no se nota en una captura hasta mucho después.
- **Qué funcionó**: guardar cada variable en la misma dirección que el original (una copia de su segmento de 64 KB) y grabar en el emulador la memoria entera en cada vuelta del bucle (un punto de parada al principio del paso). Una herramienta de prueba fuera del proyecto carga la memoria grabada del paso n, ejecuta nuestro paso y compara con la del paso n+1 byte a byte: el primer byte distinto dice qué variable y en qué paso, y casi siempre en qué rutina. Al final, encadenar nuestros pasos desde nuestro propio arranque (sin recargar la memoria grabada) comprueba que no se arrastra nada.
- **Qué hay que dejar fuera**: lo que escribe el hardware o la interrupción a su ritmo (contadores de cuadros, la página que se ve, el búfer de estado del CD, la pila) y las listas que ya se comprueban por la imagen.
- **Sorpresas**: el emulador a veces graba dos veces el mismo paso (dos volcados idénticos seguidos): se saltan. El original dibuja dos veces la sala al entrar en otra (la primera con la pantalla apagada), y el dibujo pone a 0 los relojes: sin eso, los relojes se desvían en cada cambio de sala. Una rutina que «lee las teclas» de la demo en realidad vuelve a leer y borrar la tecla de la interrupción.
- **Para otros juegos**: si el juego guarda su estado en un segmento fijo, imitar la memoria y comparar paso a paso es mucho más rápido que comparar capturas; las tablas se leen de la copia del jugador en sus mismas direcciones, sin copiarlas al código.

## Un controlador de sonido traducido y comprobado por su memoria (FM Towns)

- **Qué pasó**: los efectos y canciones del chip FM los toca un controlador aparte (un `.COM` cargado en su propio segmento y llamado por una interrupción), que avanza con dos temporizadores del chip. Comparar el sonido de oído con el original no sirve para encontrar errores.
- **Qué funcionó**: traducir el controlador sobre una copia de su memoria (cada tabla en su dirección) y grabar en el emulador esa memoria en cada parada: un punto de parada en la entrada de cada función que llama el juego (efecto, canción, apagar) y otro en cada toque de cada temporizador. Una herramienta de prueba repite la misma lista de sucesos (función con su registro, o toque A o B) sobre nuestra traducción y compara byte a byte. Los tiempos que da el emulador entre paradas sirven para comprobar el ritmo de los temporizadores (y así el reloj del chip).
- **Qué no**: el chip se emula aparte (Nuked OPN2): las escrituras de registros de los operadores necesitan que el dato siga puesto una muestra entera (24 pasos del chip), así que se manda una por muestra.
- **Para otros juegos**: para jugar en el emulador con teclas propias sin teclado, cambiar el registro (`LET AL n`) justo donde la demo pone su tecla grabada: el juego entero sigue igual que con la demo y se puede comparar con nuestro motor con las mismas teclas. Cambiarlo más tarde (donde se leen las teclas) deja mal otras copias de la tecla y el juego corta la demo.

## Menús que esperan en bucles: una función que va a pasos (FM Towns)

**Qué pasó.** Los menús de `SUBPROG.COM` están escritos como casi todo
código de la época: un bucle que espera dos cuadros, mira las teclas y
sigue; ventanas dentro de ventanas, cada una con su bucle. Nuestro juego,
en cambio, avanza un cuadro cada vez (`tick()`), así que habría que partir
cada bucle en estados.

**Qué funcionó.** `util/blockingTask`: el código del menú corre en su propio
hilo, pero solo mientras el bucle principal lo espera (se pasan el turno con
una variable de condición), así que nunca corren a la vez y no hace falta
proteger nada. Donde el original espera un cuadro, el menú llama a `wait()`
y el juego dibuja ese cuadro. Así la traducción queda casi línea a línea con
el original (los mismos bucles, las mismas llamadas). Al cerrar el programa
con el menú abierto, `wait()` lanza una excepción que deshace la pila del
hilo y se espera a que acabe.

**Cuidado.** El hilo del menú toca la memoria del juego y la pantalla: el
bucle principal no debe tocarlas mientras el menú tiene el turno (solo lo
tiene dentro de `resume()`). Lo que el jugador teclea se guarda en una cola
y el menú la lee cuando le toca.

**Sirve para** cualquier juego cuyo código espere en bucles (menús,
diálogos, escenas con su propio bucle).

## Movimiento suave sin retraso, con dos páginas (2026-12-22)

Un juego que dibuja cada paso en la página que no se ve y la muestra al
acabar su espera (*Prince of Persia* de FM Towns: 4 cuadros o más por paso):

- **Qué funcionó**: mientras se ve un paso, el siguiente ya está dibujado en
  la otra página. Guardar lo que dibuja cada página (la sala sin
  personajes, la lista de lo que se mueve con su dueño, y lo que se pinta
  después como "bits cambiados") y, entre dos pasos, rehacer la página que
  se ve con los personajes desplazados hacia los de la otra la parte de la
  espera que ha pasado. A diferencia de DOS, la imagen no va un paso por
  detrás.
- **Rehacer con el código del juego**: escribir cada entrada guardada en la
  memoria del juego y llamar a sus funciones de dibujo (máscara de lo que
  tapa, dibujo), sobre una copia de su memoria que se devuelve después:
  nada de la lógica cambia. Comprobar primero que rehecha sin mover nada es
  igual punto a punto.
- **Un error que costó**: marcar "solo la espada" con el bit alto de la
  dirección del dueño, cuando esa dirección ya lo tenía (0xe6c6): todo
  parecía funcionar (la comprobación sin mover salía igual) pero nada se
  movía. Medir el movimiento, no solo la igualdad.
- **Dibujo de 4 en 4 puntos**: para deslizar hace falta dibujar punto a
  punto; con planos de un bit por punto basta desplazar cada byte entre
  ese y el siguiente.
- **Escenas con su propio dibujo**: el mismo truco sirve para cualquier
  parte que dibuje en la página oculta y luego la muestre (las escenas de
  entre niveles): guardar la lista de dibujos de cada página y el fondo
  que taparon, y rehacer la que se ve con los personajes desplazados.

## Traducir una consola con su propia fuente, sin parches (2026-12-22)

Traducir los textos de una ROM de Super Nintendo a varios idiomas sin tocar
la ROM ni copiar sus letras (*Prince of Persia* de Super Nintendo):

- **Qué funcionó**: escribir nuestro texto donde el programa de la ROM
  escribe el suyo, con su fuente de 8×8 ya cargada en la memoria de vídeo.
  Las letras que faltan se hacen en códigos que el texto original no usa,
  partiendo de la letra de la fuente (así salen con su estilo y colores).
- **Mayúsculas con tilde a tamaño entero**: en vez de achicar la letra para
  que quepa la tilde (lo que hacían los parches de aficionados, y lo que no
  se quiere), dibujar la tilde en la baldosa de arriba, sobre su última
  fila, en el chip de imagen.
- **Buscar los códigos libres midiendo**: recorrer el mapa de la capa de
  texto durante toda la escena y apuntar los códigos que nunca salen; los
  de la tabla no bastan (el ruso necesita muchas letras distintas a la vez).
- **Contorno negro con suma de colores**: la consola suma la capa de texto
  a la escena; un borde negro sumado no se ve. Los puntos del contorno se
  sacan de la suma.
- **Qué no funcionó**: unas "letras finas" dibujadas a la resolución de la
  pantalla encima de la imagen: con el filtro CRT se veían mal y, rehechas
  cada cuadro, cortaban la música (18 ms por cuadro). Se quitaron.

## Un actualizador con un fallo no se arregla con la versión siguiente (2026-12-22)

- **Qué pasó**: el actualizador de un launcher solo cambiaba los archivos
  de arriba del paquete, no sus carpetas de traducciones y licencias. Se
  arregló, pero la actualización la hace siempre el launcher **ya
  instalado**: quien actualizaba desde una versión vieja seguía recibiendo
  los programas nuevos con las traducciones viejas.
- **Qué funcionó**: el launcher nuevo sí llega (es un archivo de arriba).
  Al abrirse compara su carpeta de traducciones con la lista que se le
  pone al compilar; si falta algo, descarga el paquete de su propia versión
  y repone esas carpetas, una sola vez por versión. Así cualquiera queda
  completo en una actualización, venga de la versión que venga.
- **Probarlo sin publicar**: compilar el launcher marcado con una versión
  ya publicada y ponerlo sobre su paquete al que se le quitaron archivos.
- **Para otros proyectos**: el actualizador debe saber reponer todo lo que
  trae el paquete desde la primera versión; lo que no sepa, lo arrastrará
  hasta que haya otra forma de llegar (como el propio launcher nuevo).

## Overlays de Microsoft C comprimidos: el propio código del juego en un emulador (2026-12-22)

- **Qué pasó**: el `.EXE` de *Prince of Persia 2* tiene casi 100 KB detrás
  de la imagen: código que el gestor de *overlays* de Microsoft C carga
  cuando hace falta, y **comprimido** con un formato propio. Ghidra no lo
  ve, y cargarlo tal cual daba reubicaciones sin sentido.
- **Qué funcionó**: no reescribir el descompresor. Se ejecuta la función
  del juego que descomprime (con unicorn, un emulador de x86 para Python):
  se copia la imagen del `.EXE` a su memoria, se le dan los parámetros en
  la pila con una dirección de vuelta falsa, se atienden sus lecturas de
  archivo (`INT 21h`, `3Fh`) y se para al volver. Unas 100 líneas
  (`tools/pop2exe.py`) y el resultado es exacto, porque es el mismo código.
  Después se escribe un `.EXE` con todo sin comprimir, que es el que se
  estudia.
- **En Ghidra**: los overlays que comparten zona de memoria no caben en el
  mismo sitio: van en **bloques overlay** (uno por cada uno, con sus
  propias direcciones). Las reubicaciones se aplican a mano (+ el segmento
  de carga). Los que se quedan siempre en memoria se escriben en los
  bloques vacíos que Ghidra ya creó. Las entradas del gestor (llamada,
  salto lejano, número) dicen dónde empieza cada función.
- **Cuidado**: los scripts que suponen direcciones segmentadas fallan en
  los bloques overlay (sus direcciones son planas); hay que saltarlos.
- **Cuidado con la salida de Ghidra sin ventana**: cortarla con un `head`
  mata el proceso a mitad de guardar y deja el proyecto bloqueado un rato.

## Qué tapa a un personaje: el dibujo entero no es el del juego

- Los juegos de esa época no redibujan la pantalla entera cada cuadro:
  dibujan la habitación una vez y luego solo las casillas marcadas, encima
  de lo que ya había. Qué piezas acaban **delante** del personaje sale de
  eso, no de las listas del dibujo entero.
- Imitarlo dibujando «fondo, personajes, todas las piezas de delante» lo
  deja tapado por paredes y rocas vecinas (*Prince of Persia 2*: el príncipe
  desaparecía al colgarse junto a una pared). Lo que hace el original: cada
  personaje se apunta a **una** casilla (la suya; colgado o en el aire, la
  de detrás) y solo las piezas de delante de esa casilla se vuelven a
  dibujar sobre él, dentro de su rectángulo.
- Para comprobarlo hay que leer la función del redibujo por casillas (sus
  marcas por casilla), no solo la del dibujo entero.

## La música de fondo que no aparece: buscar un sistema, no una canción (2026-12-22)

- **Qué pasó**: en *Prince of Persia 2* la música de los niveles no salía entre las canciones que el código pide en momentos concretos, ni comparando el sonido de un vídeo con cada canción entera (por notas, «chroma»: todas daban parecido, ninguna clara). Se llegó a decir que no había música.
- **Qué era**: piezas cortas encadenadas al azar según la casilla del jugador (un mapa en los datos del nivel) y según haya pelea o no. Una comparación con canciones enteras nunca la habría encontrado.
- **Qué funcionó**: 1) mirar el **tipo** de cada recurso de sonido (en este formato, el bit 7 marca las que se repiten) y buscar quién las pide; 2) seguir las tablas de punteros de datos (una lista de funciones por tipo de habitación llevaba a una canción) y luego la función de sonido que se llama **cada cuadro** después de los efectos; 3) el espectrograma del vídeo: bloques de notas que se repiten cada pocos segundos delatan piezas encadenadas.
- **Ojo con el emulador**: grabando el original con DOSBox-X, `mididevice=none` deja muda la música General MIDI aunque el resto suene; antes de concluir que algo no suena, comprobar qué tarjeta usa la copia y adónde va cada salida.
- **Un fallo de orientación que parecía de inteligencia artificial**: el guardia «golpeando el aire» se debía a una bandera que el original pone a 1 al empezar cada nivel (darse la vuelta solo con la espada). Comparar cuadro a cuadro con el original (4 capturas por segundo) mostró que el príncipe se daba la vuelta; leer quién escribe esa variable lo explicó.

## Android con varios programas: uno solo, con cada `main` renombrado (2026-12-24)

En PC la colección son cinco programas (el launcher y uno por versión) que se arrancan unos a otros. En Android una app es un solo programa (`libmain.so`, que arranca la parte Java de SDL), y no puede lanzar otros. Lo que funcionó:

- Cada `main.cpp` hace `#define main <nombre>Main` solo en Android (y no incluye `SDL_main.h`; sí `SDL.h`, que antes llegaba a través de él). Una entrada nueva (`src/android/androidMain.cpp`) es el único `main`: ejecuta el launcher; JUGAR no arranca otro programa sino que termina el launcher dejando apuntado qué juego y con qué argumentos; la entrada llama a ese juego y, si devuelve el código de «volver al launcher», vuelve a empezar. Cada uno abre SDL y lo cierra entero (`SDL_Quit`), y funciona: SDL se vuelve a iniciar sin problema en el mismo proceso.
- Lo que el launcher pide al juego sin ventana (dibujar la portada, `--title-picture`) se llama directamente dentro del launcher, sin cerrar nada: sirve porque ese modo no abre ventana ni sonido.
- Al juntar todo en una biblioteca aparecen choques de nombres que en PC no existían: dos funciones globales con el mismo nombre en dos juegos (`loadOptions`, `loadTranslation`). El enlazador los dice uno a uno; se arreglan con `static` o un nombre propio.
- SDL decide la orientación por el tamaño de la ventana: una ventana de pantalla completa de 0×0 sale vertical aunque el manifiesto pida horizontal. Hay que darle `SDL_HINT_ORIENTATIONS` ("LandscapeLeft LandscapeRight") antes de crearla, y calcular el tamaño con el lado largo como ancho.
- El juego aplica su opción «pantalla completa / ventana»; en Android la ventana deja ver la barra de estado: allí se fuerza siempre la pantalla completa.
- El mando táctil como mando virtual de SDL (`SDL_AttachVirtualJoystick`): los juegos lo leen como uno de verdad. Un toque más corto que un cuadro (los de `adb shell input tap`, o un dedo rápido) se pierde: cada botón queda pulsado al menos 80 ms.
- Para probar sin teléfono: el emulador de Android del SDK con aceleración de Windows (WHPX), sin ventana (`-no-window -no-audio`), una imagen x86_64 y la app compilada para x86_64; capturas con `adb exec-out screencap -p` y pulsaciones con `adb shell input swipe x y x y <ms>`. En Git Bash, `MSYS_NO_PATHCONV=1` o las rutas `/sdcard/...` se convierten en rutas de Windows y `adb` se queda esperando.

## Movimiento suave grabando los dibujos (2026-12-24)

Un motor propio que dibuja cada cuadro entero desde el estado del juego
(*Prince of Persia 2* de DOS, 12 cuadros por segundo):

- **Qué funcionó**: grabar en el propio lienzo, mientras se dibujan los
  personajes, cada dibujo (y cada rectángulo relleno) con su dueño y su
  papel: el cuerpo (decide cuánto se mueve), lo que va con él (espada,
  estrella del golpe) y lo que lo tapa (las piezas de delante de las
  casillas, que se quedan en su sitio). Entre dos
  cuadros, partir de la habitación sin personajes y volver a pintar la
  lista con cada dueño desplazado. No hay que volver a ejecutar el código
  de dibujo, que cambia cosas del juego (colisiones, parpadeos).
- **Lo que se dibuja después** (la barra de abajo, con letras que se pintan
  punto a punto y no se graban): copiar del cuadro terminado los puntos que
  cambió. Un error: la barra empieza rellenando de negro; donde ya había
  negro no "cambiaba" nada y un personaje movido asomaba por ella. Copiar
  siempre la barra entera.
- **Lo que tapa, entero**: el juego solo repinta las piezas de delante de
  las casillas que pisa el personaje, recortadas a su rectángulo. Grabadas
  así, el personaje dibujado un poco más atrás asomaba por la parte de la
  columna que no se repintó (un pie delante de una columna). Lo que
  funcionó: mientras se graba, pintar lo del juego sin grabarlo y grabar
  sin pintarlo las piezas de todas las casillas por donde puede pasar entre
  dos cuadros, enteras; al volver a pintar, recortarlas al rectángulo del
  personaje movido. Así la imagen intermedia es la que el juego haría con
  el personaje de verdad en ese sitio. Pasa igual con toda llamada que
  repinta piezas de delante (también la de encima de la espada).
- **Comparar con y sin la opción**: el juego siembra su azar con la hora;
  dos pruebas en segundos distintos juegan distinto. Lanzarlas a la vez.
- **Medir**: la habitación vacía (modo de mirar niveles) menos cada captura
  da al personaje; el centro de esos puntos, tick a tick, muestra los
  saltos.
- **Comparar un arreglo con lo de antes**: un interruptor temporal (una
  variable de entorno) en el mismo programa, y las dos pruebas a la vez.
  No lanzar un programa viejo: si no conoce las opciones de prueba, arranca
  como el juego normal, con ventana y sonido.
