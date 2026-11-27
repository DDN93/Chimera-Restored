# G5 — Chimera Restored en el juego

Halo Custom Edition Restored · Edición portátil r220 · Compilación del 25 de noviembre de 2026

Abre el panel en el juego, ajusta las fuentes, la vista y el HUD, y usa las herramientas de campaña. G1 es la referencia general de Chimera. G2 explica con más detalle la consola y DevMode.

## 01 · Abrir el panel y comprobar la versión

### Abrir los controles

**Antes de empezar**

- Elige un perfil y carga la escena donde quieras ver los cambios.
- Cierra la consola.

1. Pulsa **Ctrl+F10** en la ventana de Halo.
2. Entra en **Fonts**, **Visual**, **Cheats** o **Maps**.
3. Coloca el puntero sobre un control para leer su ayuda.
4. Pulsa **Esc** o **Ctrl+F10** para cerrar el panel.

> **Resultado:** El juego recupera los controles del personaje al cerrar el panel.

**Restaurar:** Usa el botón de deshacer de Fonts o Visual antes de guardar. Los valores Spartan Custom se guardan automáticamente.

### Identificar la DLL

Si `console=1` está en la sección `[halo]`, abre la consola con la tecla que corresponda a tu teclado y escribe este comando.

```text
chimera
```

Chimera muestra su identificador de versión. Varias compilaciones pueden compartirlo. Compara el SHA-256 de `strings.dll` con la suma publicada en el paquete Chimera para identificar el archivo exacto.

## 02 · Fuentes y ajustes de idioma

Si el INI todavía no se ha inicializado, Chimera aplica el ajuste al iniciar por primera vez con un idioma y un formato compatibles y lo guarda como base manual. En los siguientes inicios conserva tus cambios guardados.

La inicialización automática solo se aplica a mapas y UI originales reconocidos. Con un mapa o UI personalizado desconocido, las fuentes nativas quedan protegidas y el INI no se inicializa automáticamente. Consulta el capítulo 09 antes de activar la sustitución.

### Ajustar una categoría

1. Abre **Ctrl+F10 → Fonts** y selecciona la categoría con **<** o **>**.
2. Cambia de **Language preset** a **Edit saved INI** para editar los valores guardados.
3. Activa **Show text** para resaltar los textos visibles de la categoría.
4. Cambia un valor cada vez. **Loaded** indica la fuente que realmente se está usando.
5. Cuando la vista previa quede como quieres, pulsa **Save to INI**.

| Control | Función |
| --- | --- |
| **All text** | Alterna entre fuentes originales y de reemplazo en todos los textos. Conserva los valores de cada categoría. |
| **Category** | Alterna entre fuentes originales y de reemplazo en la categoría seleccionada. |
| **Family / Match native** | Permite buscar una fuente con vista previa o asignar automáticamente un reemplazo a la fuente original. |
| **Size, Width, Weight** | Tamaño, anchura y grosor de la fuente de reemplazo. **Width 0** usa la anchura automática. |
| **Offset X/Y, Shadow X/Y** | Desplazan el texto y su sombra, respectivamente. |
| **Reset category** | Restaura los valores guardados de la categoría seleccionada. |
| **Apply language preset** | Aplica el ajuste del idioma cargado a las seis categorías y lo guarda en el INI. |

> **Resultado:** La vista previa se actualiza al instante. Al guardar, los valores quedan en `chimera.ini`.

**Restaurar:** Usa **Undo edits** antes de guardar. **Load from INI** vuelve a leer los valores guardados en modo manual. Haz una copia del INI antes de usar **Apply language preset**, que sustituye las seis categorías.

## 03 · Campo de visión, FPS y HUD

### Ajustar la imagen

1. Abre **Ctrl+F10 → Visual → Cámara y FPS**.
2. Elige el campo de visión automático, el del juego o un valor manual de **30 a 150 grados**.
3. Elige un formato de HUD panorámico. La opción **Desactivado** no está disponible cuando el sistema de fuentes del HUD está activo. **Fijar FOV del arma** mantiene estable el campo de visión del modelo del arma al cambiar el de la cámara.
4. Activa el contador de FPS y, si lo necesitas, fija un límite de **30 a 1000 FPS**. También pueden aplicarse el límite del controlador y VSync.
5. Guarda en el INI.

### Colocar el HUD

Abre **Visual → HUD**. Los márgenes horizontal y vertical son **32/24** en **Restored**, **48/36** en **OG Xbox** y **8/8** en **PC**. En **Manual** puedes ajustarlos en unidades del HUD. Las guías y la visibilidad del HUD se aplican durante la sesión.

> **Resultado:** En el próximo inicio, Chimera carga las secciones `[visual]` y `[hud_layout]` guardadas. La resolución y la frecuencia de actualización se ajustan en `[video_mode]`.

**Restaurar:** Deshaz los cambios de la vista previa o vuelve a cargar el INI.

## 04 · Campaña, Spartan y escudos

### Elegir los efectos Spartan

1. En una campaña cargada, abre **Ctrl+F10 → Cheats → Spartan**.
2. Selecciona **Original**, **Books** o **Custom**. Books carga valores predefinidos. Modificar cualquiera de ellos cambia el modo a Custom.
3. Ajusta por separado el daño cuerpo a cuerpo y el empuje. En **Overshield settings** puedes definir efectos temporales mientras dure el sobreescudo.
4. Cierra el panel para recuperar el control.

| Control | Función |
| --- | --- |
| **Gentle push** | Añade un empuje leve a los golpes cuerpo a cuerpo. |
| **Launch on kill / Launch every hit** | Lanza al objetivo con el golpe letal o con cada golpe, respectivamente. |
| **Melee instant kill** | Eleva mucho el daño cuerpo a cuerpo en los objetivos compatibles. Se respetan las reglas e inmunidades del juego. |
| **Melee energy shields** | Permite al jugador a pie desactivar temporalmente barreras de energía del Covenant instaladas en el suelo mediante golpes cuerpo a cuerpo. |

### Desactivar una barrera de energía

**Books** activa la opción. En **Custom** puedes activarla o desactivarla. Un golpe contra una barrera compatible aplica el **70 %** del daño cuerpo a cuerpo del arma equipada y, después, el multiplicador Spartan. En la prueba de `b30`, con un rifle de plasma equipado y la barrera a plena carga, hicieron falta **3 golpes a 1×**, **2 en Books** y **1 a 3×**. La barrera vuelve a cargarse. El arma y las condiciones pueden cambiar el resultado.

> **Resultado:** Estos ajustes actúan en campaña. Custom conserva sus valores en `[spartan_custom]`. El juego siempre empieza en **Original**.

**Restaurar:** Usa **Original** para restablecer Spartan. **Cheats OFF** desmarca las opciones de trucos. Restablece la cámara, la malla alámbrica y la velocidad con sus propios controles. Los objetos ya generados permanecen en el mapa.

### Explorar un mapa

En **Maps** puedes cargar mapas de campaña instalados. Selecciona un perfil y guarda el progreso antes. **Camera** incluye controles de cámara libre y de malla alámbrica. Ambos sirven también en una partida local que hospedes en solitario. El teletransporte a la cámara está disponible en campaña.

**Game − / +** cambia la velocidad global de la campaña, incluido el personaje. Pulsa el valor central para volver a **1×**.

## 05 · Cámara lenta en campaña

La cámara lenta reduce temporalmente la velocidad de todo el juego, incluido el personaje. Solo está disponible en la campaña.

### Activar la cámara lenta y asignar una tecla

1. Abre **Ctrl+F10 → Cheats**. Busca la cámara lenta debajo de los controles **Game**. Haz clic en **Cámara lenta: NO** para activarla.
2. Pulsa **Asignar tecla** y pulsa una tecla libre. Para asignar **Ctrl** o **Mayús**, pulsa y suelta esa tecla por separado. **Esc** cancela la asignación. **Borrar tecla** elimina la asignación actual.
3. Ajusta los valores con **−** y **+**. Los cambios se guardan al instante en la sección `[focus]` de `chimera.ini`.

| Control | Intervalo y valor inicial |
| --- | --- |
| **Duración** | De **2,5 a 10 s** reales con la carga completa, en pasos de **0,5 s**. Valor inicial **2,5 s**. |
| **Velocidad** | De **0,10× a 0,95×**, en pasos de **0,05×**. Valor inicial **0,75×**. |

El factor se aplica a la velocidad global del momento. Si juegas a **1×**, **0,50×** reduce la velocidad a la mitad. El mínimo efectivo es **0,10×** y la velocidad inicial debe superarlo para activar la cámara lenta.

### Iniciar, detener y recargar

Cierra el panel y pulsa la tecla asignada mientras juegas. Con el HUD visible, el reloj azul y la barra de carga aparecen bajo el indicador del escudo en las misiones originales. Con otros HUD, aparecen abajo en el centro. Pulsa la misma tecla para detener la cámara lenta y conservar la carga restante. Se restaura la velocidad anterior al detenerla, al agotar la carga, al abrir el panel o al pausar. Con la cámara lenta inactiva, la barra vacía se llena en **20 s** de juego efectivo. Cambiar la duración conserva el porcentaje de carga.

Con **Señales: SÍ**, suena un aviso al iniciar y al terminar la cámara lenta durante la partida.

**Restaurar:** Haz clic en **Cámara lenta: SÍ** para desactivarla y conservar la tecla y los ajustes.

## 06 · Consola y descarga de mapas

### Comprobar DevMode

Fonts y Visual funcionan con DevMode desactivado. Comprueba el estado antes de modificarlo. El paquete portátil incluye una preferencia inicial para DevMode.

```text
chimera_devmode
chimera_devmode 0
```

> **Resultado:** La primera línea muestra el estado y la segunda desactiva DevMode. El cambio se guarda en `preferences.txt`.

**Restaurar:** Si vuelves a necesitar los comandos de desarrollo, usa `chimera_devmode 1`.

### Descargar un mapa que falta

Entra en el servidor como de costumbre. Chimera muestra el progreso. Si la fuente habitual no puede entregar el mapa, prueba las fuentes alternativas y valida el archivo antes de instalarlo. Si no encuentra una copia válida, muestra un error.

El paquete portátil guarda los mapas en `My Games\Halo CE\chimera\maps` de forma predeterminada. La opción `download_map_path` de `[halo]` puede cambiar el destino. `map_fallback.log` está en la carpeta de datos de Chimera. Para desactivar las fuentes alternativas, cierra Halo y pon `enabled=0` en el archivo opcional `map_fallback.ini`, junto al registro.

Los valores alternativos y el índice HaloNet están integrados en la DLL. Los archivos externos de configuración e índice son ajustes opcionales, no requisitos de instalación. MAP, ZIP, RAR/RAR5 y 7z se verifican antes de instalarlos; se rechazan los mapas ausentes o no válidos.

## 07 · Ajustes guardados y actualizaciones

| Archivo o carpeta | Contenido |
| --- | --- |
| `strings.dll` junto a `haloce.exe` | Compilación de Chimera para el cliente. |
| `chimera.ini` | Ajustes de fuentes, imagen y Spartan Custom. |
| `fonts` | Fuentes del paquete portátil. |
| `My Games\Halo CE` | Ubicación habitual de perfiles y partidas guardadas. |
| `My Games\Halo CE\chimera\preferences.txt` | Preferencias de comandos del cliente. |

### Actualizar o volver a la versión anterior

1. Cierra Halo. Haz una copia de la DLL, el INI, las fuentes y los perfiles.
2. Compara el SHA-256 de la DLL nueva con la suma del paquete Chimera.
3. Copia la DLL junto al ejecutable del cliente. Conserva el INI y la carpeta de perfiles.
4. Abre el juego y prueba primero un ajuste en el panel.

**Restaurar:** Cierra el juego y recupera de la copia los archivos afectados, incluido el INI o las fuentes si los cambiaste. Mantén separados los archivos del servidor dedicado.

## 08 · Notas técnicas

Guía de la compilación probada de Chimera Restored del **25 de noviembre de 2026** para la edición portátil r220. Se citan en inglés los botones que aparecen así en el panel. El README y la documentación de la DLL contienen los datos de compilación y verificación. Consulta G1–G4 para los comandos generales, la consola original y el servidor dedicado.

Los textos gráficos reconocidos de menús y títulos originales se restauran en tiempo real, incluido el halo, sin cambiar mapas ni zonas pulsables. Es independiente de tus ajustes Fonts. Las imágenes de una UI personalizada no se sustituyen indiscriminadamente. Las cabeceras del cliente F1/F2 siguen el idioma cargado y F2 ajusta las columnas; los mensajes suministrados por el servidor no se traducen.

## 09 · Mapas personalizados, UI y fuentes

### Cargar contenido individual instalado

Abre **Ctrl+F10 → Maps**. Elige **Campaigns**, **Firefight** u **Other levels**, pulsa **Refresh**, selecciona grupo y misión, y confirma **Load selected**. Selecciona antes un perfil; la carga puede descartar el progreso sin guardar. No activa trucos automáticamente.

El navegador busca mapas individuales válidos en la carpeta principal y la configurada para descargas. Excluye mapas multijugador, UI y recursos. Los mapas individuales sin clasificar aparecen en **Other levels**. El archivo local opcional `custom_content.json`, junto a `chimera.ini`, puede definir grupos de campaña o Firefight y un orden explícito de misiones. Las misiones ausentes no se pueden cargar. El nombre no basta para identificar Firefight y el navegador no descarga campañas.

Las transiciones dependen de los scripts del autor. No se inventan finales ni una siguiente misión universal. Usa el selector si la mod exige cargar manualmente. Los recursos deben ser compatibles con la edición Shared o English Individual; Chimera no elimina los requisitos OpenSauce/YELO o SPV3.

### Fuentes personalizadas y Universal UI opcional

El contenido desconocido conserva las fuentes nativas. **Maps → Custom fonts → Override ON** permite sustituirlas solo en el mapa actual con valores manuales INI. Cambiar de mapa restablece el permiso. **Match native** sigue necesitando una fuente reconocida. Para una desconocida, desactiva Match y elige Family manualmente. Se conservan los ajustes guardados.

Solo English Individual incluye **Universal UI 1.1** inactiva en `Optional Add-ons`. Su PDF inglés explica la copia de seguridad y la instalación manual de `maps/ui.map`. La UI original sigue activa por defecto. Botones y rótulos “Coming Soon” siguen siendo los de 2014; actualizar enlaces no los modifica. Usa **Maps** para mapas compatibles posteriores. El complemento no incluye misiones personalizadas.

## 10 · Copia opcional de Chimera oficial

Chimera Restored permanece activo por defecto. Se incluye la **DLL oficial Chimera 1.0.0r1326 sin modificar** (1 de noviembre de 2026), con licencia y README originales, para comparar o usar como alternativa. El ZIP solo contiene esos tres archivos, sin INI predeterminado ni fuentes. No se activa automáticamente.

El archivo está en `Optional Add-ons\Chimera Official`:

`Chimera 1.0.0r1326 - Official Backup.zip`

1. Cierra Halo. Guarda la `strings.dll` Restored activa y tu `chimera.ini` en otra carpeta de seguridad.
2. Extrae el ZIP en otro lugar. Copia solo su `strings.dll` junto al cliente `haloce.exe`; conserva las fuentes existentes.
3. Conserva INI, `fonts`, `My Games`, red, DXVK y Dedicated Server. No los sobrescribas con la configuración oficial predeterminada.
4. Inicia Halo y consulta la versión con `chimera` en la consola. El panel Restored Ctrl+F10 ya no estará disponible.

Chimera oficial mantiene sus funciones estándar, pero no paneles Restored, ajustes de idioma/Match, restauración de textos gráficos, correcciones geométricas, protección de fuentes personalizadas, navegador Maps, efectos Spartan/escudos, cámara lenta o descargador multiserver mejorado. Lee familia, tamaño, peso, desplazamiento y sombras estándar; ignora Width, Match y ajustes del panel Restored. El aspecto puede variar y no se garantiza compatibilidad con mapas/UI.

**Volver a Restored:** Cierra Halo y restaura la DLL Restored guardada. Restaura también su INI correspondiente si lo modificaste. No hace falta reemplazar mapas ni perfiles.
