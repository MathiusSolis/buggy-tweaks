# buggy-tweaks

> **Hecho con IA.** Todo el trabajo técnico de este repositorio lo hizo Claude, el asistente de IA de Anthropic: la
> ingeniería inversa, el código y la documentación. Trabajamos juntos sobre el juego en vivo: yo probé cada paso y
> decidí cómo tenía que quedar, y el resultado es lo que buscaba. No revisé el código en detalle; soy programador, pero
> no especialista en bajo nivel/x86 ni en mods de juegos. Por eso dejé aquí todo lo necesario para revisar, recompilar
> o mejorar el trabajo, por si alguien con esa experiencia quiere revisarlo o llevarlo más lejos.

[English](README.md) · **Español**

**buggy-tweaks** mejora **Buggy** (PC, 1998, Gremlin Interactive): a la velocidad correcta, sin el temblor ni las
texturas que «nadan» al estilo PlayStation, fluido a tasas de cuadros altas y en pantallas anchas.

> [!IMPORTANT]
> buggy-tweaks no hace que el juego funcione en sistemas actuales: eso lo hace
> [dgVoodoo 2](https://github.com/dege-diosg/dgVoodoo2), que se encarga del renderizador 3dfx (Glide) del juego.
> buggy-tweaks se suma encima. Sin dgVoodoo, el juego arranca en Windows XP pero con errores gráficos, y desde
> Windows 7 ni siquiera inicia. Con dgVoodoo y buggy-tweaks solo se ha probado en Linux (Wine/Proton); en Windows
> todavía no.

## Qué hace

Casi todo lo que sigue necesita el **renderizador 3dfx** del juego, que en un equipo actual funciona a través de
dgVoodoo2 (ver [Instalación](#instalación)).

### Velocidad del juego

El limitador original descartaba el tiempo que sobraba en cada cuadro, así que la velocidad real cambiaba según los
cuadros y el monitor. El mod hace correr la lógica a exactamente 60 pasos por segundo, que se siente como la versión
de PlayStation a plena velocidad.

Los cuadros propios del juego pueden ser 30, 35 o 60 por segundo, **siempre a la misma velocidad de juego**.

### 3D sin los defectos de PlayStation

El juego dibuja el 3D como la PlayStation: con coordenadas enteras, texturas sin perspectiva y sin búfer de
profundidad. El mod corrige esto, de forma parecida a lo que hace PGXP en los emuladores:

| Problema | Con buggy-tweaks |
|---|---|
| Polígonos que tiemblan y saltan | Vértices ubicados con 8 veces más precisión (precisión subpíxel) |
| Texturas que se deforman o «nadan» | Texturas con corrección de perspectiva |
| Muros y suelo que se doblan junto y detrás del auto | Recorte cercano: los polígonos cercanos se cortan y proyectan exactos |
| Costuras, grietas y parches que saltan en el suelo cercano | Subdivisión exacta, sobre los mismos triángulos del polígono completo |
| Cosas que se ven a través de los muros | Búfer de profundidad |
| La cámara y los autos vibran, incluso quietos | Cámara y autos estables (solo en el dibujo; la física no cambia) |
| Ruedas que parecen deformarse al girar | Autos dibujados en sus posiciones exactas |

### Movimiento fluido (interpolación)

Con 60 cuadros propios, el mod puede dibujar cuadros extra entre paso y paso, con la cámara y los autos en la posición
intermedia (interpolación). El juego se juega igual, pero se ve más fluido.

- Sin interpolación, o a 75, 90, 100, 120, 144, 165, 180, 240 o 360 cuadros por segundo. Los arreglos no dependen de
  la tasa de cuadros.
- Funciona al manejar. Los menús, la pausa, la pantalla dividida, las partidas en red y los cortes de cámara se quedan
  con los cuadros del propio juego. La pantalla de selección de vehículos todavía no se interpola.
- El resto de la escena y el HUD se ven como en cada paso de la lógica.

### Pantallas anchas

El juego no trae soporte para pantallas anchas: la imagen 4:3 se estira.

- La vista 3D conserva la altura original y muestra más a los lados (Hor+).
- El HUD y los menús conservan su forma 4:3.
- El **campo de visión** se puede ajustar. Por defecto es el que corresponde a tu pantalla (90° en 4:3, 106° en 16:9,
  139° en 32:9).

Probado en un monitor 32:9 (3840x1080). La forma de la imagen se lee de `dgVoodoo.conf` (ver
[Forma de la imagen](#forma-de-la-imagen)).

### Rendimiento y otros arreglos

- **Hilo de dibujo:** las llamadas a Glide pasan a un segundo hilo, así el hilo del juego no carga con el trabajo de
  dgVoodoo2.
- Menos trabajo para dgVoodoo2: se agrupan los polígonos por textura y se omiten las llamadas repetidas.
- El juego ajustaba el volumen del CD una y otra vez y eso lo frenaba; las repeticiones se omiten.
- El renderizador 3dfx se puede usar con el escritorio a 32 bits (el juego exigía 16).
- La música puede salir de archivos, para [jugar sin el CD](#jugar-sin-el-cd), y se puede pausar en el menú de pausa.
- Ya no se queda colgado al arrancar bajo Wine (pasaba más o menos 1 de cada 6 veces) ni al cerrarse.

### Menú de pausa

El menú de pausa suma **BUGGYTWEAKS**, con las opciones del mod en el idioma del juego (inglés, francés, alemán,
español, italiano y portugués).

| Opción (en el menú) | Clave del `.ini` | Qué hace |
|---|---|---|
| FPS | `NativeFPS` | Cuadros propios del juego: 30, 35 o 60. |
| INTERPOLACION | `FrameRate` | No, o de 75 a 360. Solo con FPS en 60. |
| CAMARA ESTABLE | `SteadyCamera` | Quita la vibración de la cámara. |
| COCHES ESTABLES | `SteadyCars` | Quita la vibración de los autos. |
| BUFFER DE PROF. | `DepthBuffer` | Lo que está más cerca tapa lo que está detrás. |
| ORDENAR TEXTURAS | `SortByTexture` | Optimización: misma imagen, menos trabajo. |
| CAMPO DE VISION | `FieldOfView` | De 60° a 170°, de 5 en 5. |
| PAUSAR MUSICA | `PauseMusic` | Pausa la música en el menú de pausa, como en PlayStation. Desactivada por defecto, como en PC. |

Izquierda y derecha cambian el valor, y «(POR DEFECTO)» marca el valor por defecto. **Cada cambio se aplica al instante
y se guarda en el `.ini`**, y si cambias estas opciones en el `.ini` con el juego abierto, se aplican en menos de un
segundo.

Además, en una carrera o nivel el menú de pausa suma, debajo de la opción de salir, **SALIR DEL JUEGO** (las mismas
palabras que usa el juego en el hub world), que cierra el juego directo al escritorio. En el hub world, la opción del
propio juego ya hace eso.

## Versión compatible

buggy-tweaks está hecho para la versión de PC en CD, edición europea («Buggy (Europe) (En,Fr,De,Es,It,Pt)»):

| | |
|---|---|
| Archivo | `bug.exe`, 841.728 bytes |
| SHA-256 | `6cbd9d3857e47ade3045e0bf1835536bda0c4662c622eedbfe15e7fcbb2a5300` |
| Fecha de compilación | 1998-09-22 |

No se ha probado con otras ediciones. Los arreglos revisan el código del juego antes de tocarlo, y si no coincide no
lo aplican; el log indica lo que no se pudo aplicar.

## Instalación

Descarga `BuggyTweaks-1.0.zip` desde [Releases](https://github.com/MathiusSolis/buggy-tweaks/releases/latest) y descomprímelo. Trae `BuggyTweaks.asi`,
`BuggyTweaks.ini`, `README.md`, `README.es.md`, `LICENSE` y `tools/extract-music.sh`. Si prefieres, puedes
[compilarlo desde el código](#compilar-desde-el-código).

Requisitos:
- El juego instalado, y su CD puesto al jugar (sirve una imagen montada; la música es audio de CD, así que la imagen
  tiene que incluir las pistas de audio). También se puede [jugar sin el CD](#jugar-sin-el-cd).
- Un cargador de ASI: [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/latest), la
  versión de 32 bits ([descarga directa](https://github.com/ThirteenAG/Ultimate-ASI-Loader/releases/latest/download/Ultimate-ASI-Loader.zip)).
  Cambia el nombre de su `dinput8.dll` a **`winmm.dll`**.
- [dgVoodoo 2](https://github.com/dege-diosg/dgVoodoo2/releases) **versión 2.79.3**, para el renderizador 3dfx. Las
  versiones posteriores se caen con Proton.

Pasos:
1. Copia `winmm.dll`, `BuggyTweaks.asi` y `BuggyTweaks.ini` en la carpeta del juego, junto a `bug.exe`.
2. Del zip de dgVoodoo 2.79.3, copia en la misma carpeta `3Dfx/x86/Glide2x.dll` y `dgVoodooCpl.exe`. No copies sus
   DLL de DirectDraw/Direct3D: con ellas el juego se colgaba bajo Wine.
3. Abre `dgVoodooCpl.exe`, elige la carpeta del juego (así se crea `dgVoodoo.conf` ahí) y ajusta:
   - **General → Scaling mode:** `Stretched` (la imagen llena la pantalla).
   - **Glide → Resolution:** `Desktop` (el 3D se dibuja a la resolución de tu pantalla).
   - **Glide → Force vertical sync:** desactivado, que es como se probó.
4. **Linux (Wine, Proton, Lutris):** agrega estas variables de entorno (en Lutris: Opciones del sistema, Variables de
   entorno):
   - `WINEDLLOVERRIDES` = `winmm=n,b`, para que Wine use el `winmm.dll` de la carpeta.
   - `PROTON_USE_XALIA` = `0`, porque Xalia colgaba la creación de la ventana.
5. Abre el juego y, en el menú principal, ve a las opciones de pantalla y elige **3DFX** como dispositivo de video.
   Cierra el juego y vuelve a abrirlo.
6. Revisa `BuggyTweaks.log`, que aparece junto al `.asi`, por ejemplo:
   ```
   BuggyTweaks 1.0
   Game speed: 60 logic steps per second, one frame per step
   3dfx renderer: 32-bit desktop accepted
   Picture shape 3.556 (desktop 3840x1080): dgVoodoo.conf, ScalingMode stretched: the desktop's shape
   Subpixel precision: 3D screen coordinates x8 (H 480 for x, 1280 for y), near points drawn from z 80, 2617 patches
   Perspective correction: depth recorded at 164 projections
   Pause menu: BUGGYTWEAKS item added; INI changes are picked up while running
   Music: the CD's own audio
   ```

Para desinstalar el mod, borra `BuggyTweaks.asi`.

Probado solo en **Linux** (CachyOS, Lutris con GE-Proton), en un monitor 32:9 (3840x1080). En Windows no se ha probado
todavía.

Todavía no se ha jugado el juego de principio a fin con el mod; lo seguiré probando. Si encuentras un problema, ver
[Errores y colaboración](#errores-y-colaboración).

### Forma de la imagen

Con `Aspect = auto`, el mod lee en `dgVoodoo.conf` lo que dgVoodoo va a mostrar. Para jugar **más angosto que la
pantalla** (por ejemplo, 21:9 en un monitor 32:9), pon en dgVoodoo el Scaling mode en `centered_ar` o `stretched_ar` y
una resolución fija en Glide (por ejemplo, 2560x1080). También puedes forzar una forma con `Aspect` en el `.ini`; eso
cambia la vista 3D y el HUD, no lo que dgVoodoo muestra.

### Instalar el juego en Linux

El instalador del CD es antiguo. Así funcionó con GE-Proton:

1. Monta el CD o su imagen (una imagen BIN/CUE con pistas de audio se puede montar con `cdemu`).
2. Crea un prefijo de 64 bits y pon la versión de Windows en Windows 98 (clave `HKEY_CURRENT_USER\Software\Wine`,
   valor `Version` = `win98`).
3. Ejecuta `setup.exe` del CD y elige la instalación **Maximum**.

## Jugar sin el CD

El juego no tiene protección anticopia: del disco solo necesita dos videos y la música. Con tu propio disco (o su
imagen) puedes pasar todo al disco duro:

1. **Videos:** copia `Avi\e_avi\Buggy.avi` y `Avi\e_avi\Outro.avi` del CD a `Avi\e_avi`, dentro de la carpeta del
   juego.
2. **`Config.ini`** (en la carpeta del juego): cambia `SourcePath` para que apunte a la carpeta del juego, por ejemplo
   `SourcePath=C:\Program Files\Gremlin Interactive\Buggy`.
3. **Registro:** en la clave `HKEY_LOCAL_MACHINE\SOFTWARE\Gremlin Interactive\Buggy\1.0` (en Windows de 64 bits y en
   Wine está en `SOFTWARE\Wow6432Node\Gremlin Interactive\Buggy\1.0`), pon esa misma carpeta en el valor `Src`. Se
   edita con `regedit` (en Wine, el del prefijo del juego).
4. **Música:** con una imagen cue/bin del disco y ffmpeg instalado, ejecuta desde la carpeta donde descomprimiste el
   zip:
   ```sh
   sh tools/extract-music.sh <imagen.cue> "<carpeta del juego>/Music"
   ```
   Crea los archivos `Track02.ogg` a `Track11.ogg` en la carpeta `Music` del juego.

Después puedes sacar el CD. Con los diez archivos, la música y su volumen salen de ellos (con `MusicFiles = auto`) y el
log dice `Music: from the files in Music`; si no están, el juego usa el audio del CD como siempre. Probado en Linux: el
juego funciona sin el disco, con sus efectos y su música.

## Problemas conocidos y pendientes

- Los cuadros bajan por un momento al cargar un nivel o al pasar a otra sección del hub world.
- Al salir con la opción del propio juego puede aparecer un mensaje de error. La salida que agrega el mod no lo muestra.
- La pantalla de selección de vehículos todavía no se interpola.
- No se ha probado cambiar de ventana o de escritorio con el juego abierto.
- A veces, al arrancar, el juego entra solo a Opciones desde el menú principal. Todavía no se sabe si pasa solo en Linux
  (Wine/Proton) o también en Windows.
- En la segunda sección del hub world, un auto que parece detenido avanza muy lento y sus ruedas giran. Es del juego
  original (también pasa en PlayStation) y se dejó así a propósito.

## Ajustes (`BuggyTweaks.ini`)

Cada opción está explicada en el propio archivo. Las principales:

```ini
[BuggyTweaks]
NativeFPS = 60
FrameRate = 120
Aspect = auto
FieldOfView = auto
```

| Clave | Significado |
|---|---|
| `NativeFPS` | Cuadros propios del juego: 30, 35 o 60. |
| `FrameRate` | Interpolación: `off` o de 61 a 360. Solo con `NativeFPS = 60`. |
| `Aspect` | `auto` (según `dgVoodoo.conf`), `ancho:alto` (como `21:9`) o un número (como `2.37`). |
| `FieldOfView` | `auto` o grados horizontales, de 60 a 170. |
| `SteadyCamera`, `SteadyCars`, `DepthBuffer`, `SortByTexture` | `on` u `off`. |
| `PauseMusic` | `off` (por defecto) u `on`: pausa la música en el menú de pausa. |

Opciones avanzadas, que no están en el menú:

| Clave | Significado |
|---|---|
| `LogicRate` | Velocidad del juego en pasos de lógica por segundo (30 a 120). Déjala en 60. |
| `Subpixel`, `PerspectiveCorrect` | Precisión subpíxel y corrección de perspectiva. |
| `NearPlane`, `NearClip` | Desde qué profundidad se dibujan y recortan los polígonos cercanos. |
| `UVShrink` | Margen de las texturas, para que no se asomen líneas de la imagen vecina. |
| `FineCamera`, `FineSubdivision`, `PlanarSubdivision`, `BothHalves`, `ExactCars` | Cada arreglo del 3D por separado. |
| `DepthSkip` | Optimización del búfer de profundidad. |
| `RenderThread` | `2` = hilo de dibujo; `0` = como el original. |
| `MusicFiles` | `auto` = música desde los archivos de `Music`, si están; `off` = siempre el audio del CD. |

`LogicRate`, `NativeFPS`, `FrameRate`, `FieldOfView`, `SteadyCamera`, `SteadyCars`, `DepthBuffer`, `DepthSkip`,
`SortByTexture` y `PauseMusic` se aplican con el juego abierto; las demás, al volver a abrirlo.

## Compilar desde el código

En Arch / CachyOS:

```sh
sudo pacman -S mingw-w64-gcc
make          # compila BuggyTweaks.asi
```

Al compilar, `make` revisa además que GCC no haya dejado código fuera (`__builtin_unreachable` o `__builtin_trap`); si
lo hace, la compilación falla. En otros sistemas sirve cualquier compilador i686 de MinGW-w64. Todo buggy-tweaks está
en `src/buggytweaks.c`.

## Cómo funciona (versión corta)

- **Velocidad:** se reemplaza la espera del limitador de cuadros (0x404760) por pasos exactos de 1/60 s.
- **Precisión y texturas:** las proyecciones del juego trabajan con 8 veces más resolución, y se guarda la profundidad
  de cada vértice para corregir la perspectiva y llenar un búfer Z en el renderizador 3dfx (`r_3dfx2.dll`).
- **Interpolación:** para cada cuadro intermedio se vuelve a armar la escena con la cámara y los autos entre los dos
  últimos pasos, y después se devuelven los datos del juego a como estaban.
- **Pantallas anchas:** se cambia la distancia de proyección horizontal, se amplía el descarte de la cámara y se
  angosta el 2D hacia el centro.

El detalle de cada arreglo está en el comentario al inicio de `src/buggytweaks.c`.

## Errores y colaboración

Si encuentras un error, algo que no funciona bien o un problema nuevo, abre un
[issue](https://github.com/MathiusSolis/buggy-tweaks/issues) en este repositorio. Ayuda mucho indicar:
- en qué parte del juego pasa, y cuándo;
- tu resolución y tasa de cuadros, y si juegas en Windows o en Linux;
- si también pasa sin el mod;
- el archivo de log del mod (`BuggyTweaks.log`).

Si quieres arreglarlo tú, los pull requests son bienvenidos. La idea es reunir las mejoras aquí, para que le sirvan a
todos.

## Relacionados

Parches para otros juegos: [pc-game-tweaks](https://github.com/MathiusSolis/pc-game-tweaks).

## Créditos

- [Ultimate ASI Loader](https://github.com/ThirteenAG/Ultimate-ASI-Loader), de ThirteenAG.
- [dgVoodoo 2](https://github.com/dege-diosg/dgVoodoo2), de Dege.
- [stb_vorbis](https://github.com/nothings/stb), de Sean Barrett (dominio público o MIT), para reproducir la música.
- Herramientas: Ghidra, GNU binutils / MinGW-w64.

## Licencia

GPL-3.0-only, ver [LICENSE](LICENSE). Buggy y el juego pertenecen a sus respectivos dueños. Este repositorio no
contiene archivos del juego.
