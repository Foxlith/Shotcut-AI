# Sistema de IA en vivo (MCP) de Shotcut AI

Shotcut AI incluye un servidor **MCP** (Model Context Protocol) para que una IA controle la aplicación **mientras está abierta**: lee el proyecto, reproduce, edita la línea de tiempo, añade filtros y "mira" el vídeo. Cada cambio aparece al instante en la ventana y se puede deshacer con **Ctrl+Z**.

- **Dirección:** `http://127.0.0.1:9999/mcp` (MCP con el transporte *Streamable HTTP*).
- **Solo este equipo:** escucha únicamente en `127.0.0.1` y `::1`, y rechaza las peticiones que vienen de páginas web (cabeceras `Origin`/`Host`, HTTP 403). Otros ordenadores de la red no pueden conectarse.
- **Activarlo o desactivarlo:** *Settings > AI Agent (MCP) > Enable AI Agent Server*, o **Activar** en el panel *Asistente IA*. Viene activado y el cambio es inmediato, sin reiniciar. En ese menú se ve también el estado (*Listening on …*).
- **Para quien no sabe editar:** el panel **Asistente IA** y el botón **IA** de la barra superior muestran si hay una IA conectada, peticiones listas para copiar y lo que cambió la IA, con *Deshacer este paso*. Guía paso a paso: [guia-principiante.md](guia-principiante.md).

## Conectar tu IA

**En un clic (Claude Desktop y Claude Code):** en el panel *Asistente IA*, **Conectar con Claude**, o *Settings > AI Agent (MCP) > Connect to Claude Desktop / Connect to Claude Code*.
- **Claude Desktop:** Shotcut AI añade `shotcut-ai` y `shotcut-analysis` a `claude_desktop_config.json` sin tocar lo demás. También funciona con la copia privada de la versión de Microsoft Store (`AppData\Local\Packages\Claude_…\LocalCache\Roaming\Claude`). Antes guarda una copia en `claude_desktop_config.json.bak`, y si el archivo está roto no lo cambia y lo explica. Después hay que cerrar Claude Desktop del todo y volver a abrirlo.
- **Claude Code:** ejecuta `claude mcp add --scope user …` por ti. Si `claude` no está instalado, copia los comandos.
- En Windows usa el **Python que viene con Shotcut AI** (`python\python.exe`), así que no hay que instalar Python.

**Copiando la configuración:** *Settings > AI Agent (MCP) > Copy MCP Configuration* y elige tu cliente. Se copia al portapapeles la configuración con las rutas de tu instalación; pégala donde se indica abajo. Incluye también `shotcut-analysis`, el servidor que analiza tus medios (escenas, audio, voz); ver [ai-analysis.md](ai-analysis.md).

### Claude Code

Se conecta directo por HTTP. En una terminal (`--scope user` lo deja disponible en todas tus carpetas):

```
claude mcp add --scope user --transport http shotcut-ai http://127.0.0.1:9999/mcp
```

### OpenCode

Se conecta directo por HTTP. En `opencode.json` (el global, `~/.config/opencode/opencode.json`, o el de tu proyecto):

```json
{
  "$schema": "https://opencode.ai/config.json",
  "mcp": {
    "shotcut-ai": {
      "type": "remote",
      "url": "http://127.0.0.1:9999/mcp",
      "enabled": true
    }
  }
}
```

### Claude Desktop

Claude Desktop solo arranca servidores locales por stdio, así que usa el **puente** `shotcut_mcp_bridge.py` que viene con Shotcut AI (en `share\shotcut\mcp\`). Necesita **Python 3.8 o posterior**, solo con la biblioteca estándar, sin `pip install`. El paquete de Windows ya lo trae en `python\python.exe`, y *Conectar con Claude* lo usa. En `claude_desktop_config.json` (Windows: `%APPDATA%\Claude\claude_desktop_config.json`):

```json
{
  "mcpServers": {
    "shotcut-ai": {
      "command": "python",
      "args": ["C:\\ruta\\a\\Shotcut-AI\\share\\shotcut\\mcp\\shotcut_mcp_bridge.py"]
    }
  }
}
```

El menú *Copy MCP Configuration* escribe la ruta real por ti. Reinicia Claude Desktop después de guardar el archivo.

### Antigravity

En la gestión de servidores MCP de Antigravity (*Manage MCP Servers* → *View raw config*, que edita el archivo `mcp_config.json`) usa el mismo formato que Claude Desktop (el puente):

```json
{
  "mcpServers": {
    "shotcut-ai": {
      "command": "python",
      "args": ["C:\\ruta\\a\\Shotcut-AI\\share\\shotcut\\mcp\\shotcut_mcp_bridge.py"]
    }
  }
}
```

Si tu versión de Antigravity admite servidores remotos por URL, también puedes usar `"serverUrl": "http://127.0.0.1:9999/mcp"` en lugar de `command`/`args`.

### El puente (para cualquier cliente stdio)

- Puede arrancar **antes** que Shotcut AI. Mientras la app está cerrada responde que no está abierta y, en cuanto la abres, avisa al cliente (`notifications/tools/list_changed` y `notifications/prompts/list_changed`) para que cargue las herramientas y las recetas.
- Otra dirección o puerto: variable de entorno `SHOTCUT_AI_URL` (por ejemplo `http://127.0.0.1:8765/mcp`).
- Si una herramienta espera a que cierres un diálogo, la llamada puede tardar; el límite es `SHOTCUT_AI_TIMEOUT` (300 s por defecto).

### Análisis de medios

Para que la IA **vea y oiga** el material antes de editar (escenas, hojas de miniaturas, volumen, silencios, tempo y transcripción con tiempos) está el servidor `shotcut-analysis`, que viene en la misma carpeta (`share\shotcut\mcp\shotcut_analysis.py`). Todo corre en tu equipo con el ffmpeg y el whisper.cpp de Shotcut AI. Configuración, herramientas y modelos: [ai-analysis.md](ai-analysis.md).

## Recetas (prompts)

El servidor ofrece **peticiones listas** para trabajos comunes, pensadas para quien no sabe editar. En Claude Desktop salen en el botón **+** del chat; en Claude Code, como comandos `/mcp__shotcut-ai__…`. El panel *Asistente IA* tiene las mismas para copiarlas. Están en el idioma de Shotcut AI.

| Receta | Qué pide | Argumentos (opcionales) |
|---|---|---|
| Hacer un vídeo con mis clips (`make_video`) | Un vídeo con los mejores momentos de tus clips, en buen orden. | `folder`, `duration`, `style` |
| Quitar silencios y pausas (`remove_silences`) | Quitar silencios y pausas largas, cortando entre palabras. | |
| Poner música y cortar al ritmo (`cut_to_music`) | Añadir música con los cortes al ritmo y la música más baja cuando alguien habla. | `music` |
| Escribir lo que se dice (`transcribe_speech`) | El texto de lo que se dice, con tiempos, y un archivo SRT. | |
| Explicar mi proyecto (`explain_project`) | Explicar qué hay en el proyecto, sin cambiar nada. | |
| Revisar mi vídeo (`review_video`) | Revisar el vídeo como un editor y proponer arreglos, sin cambiar nada. | |
| Prepararlo para YouTube (`prepare_for_youtube`) | Comprobar formato, sonido (-14 LUFS), inicio y huecos para YouTube, y explicar cómo exportar. | |

Las que actúan sobre el proyecto piden a la IA que primero mire el material, proponga un plan de 3 a 5 puntos y espere el «sí».

Además, el servidor envía **instrucciones** a la IA. Le dicen que el usuario puede no saber editar: debe hablar con palabras sencillas, explicar los términos, pedir confirmación antes de cambios grandes, no borrar archivos ni sobrescribir proyectos sin preguntar y, al final, decir qué cambió y qué se puede pedir después.

## Cómo trabaja la IA

- **Tiempos:** en segundos (`5.5`) o como timecode (`"00:01:02.500"`, `"01:02.5"`, `"00:01:02:12"` con fotogramas, o `"120f"`). Las respuestas dan segundos y fotogramas.
- **Pistas:** índice desde arriba (`0` es la pista superior) o su código, como en la línea de tiempo: `"V1"` (vídeo de abajo), `"V2"`, `"A1"`, `"A2"`…
- **Clips:** índice dentro de su pista (de `get_timeline`) o su `uuid`, que no cambia aunque se muevan otros clips.
- **Archivos:** para ahorrar contexto, cada clip y cada elemento de la playlist nombra su archivo con un id (`"media": "m1"`), y la respuesta trae una tabla `media` con la ruta de cada id una sola vez. El id de un archivo no cambia mientras Shotcut AI está abierto, y `append_clip`, `insert_clip` y `overwrite_clip` lo aceptan en lugar de la ruta. `get_timeline` acepta `track` (solo una pista) y `detail: "full"` (añade fotogramas y todos los nombres).
- **Formato del proyecto:** `get_state` da el tamaño, los fps y la relación de aspecto (`"1920x1080, 25 fps, 16:9"`), el modo de vídeo (`video_mode`: *Automatic* o el elegido en *Settings > Video Mode*) y `adapts_to_first_clip`: en modo automático, un proyecto vacío toma el formato del primer clip que se añade.
- **Deshacer:** cada llamada que edita es **un solo paso** llamado *AI: …* en el panel Historial (por ejemplo *AI: Split clip*); Ctrl+Z o la herramienta `undo` lo revierte. Las llamadas que no cambian nada no dejan paso.
- **Aviso visible:** el visor muestra *AI: … (Ctrl+Z para deshacer)* unos segundos con cada edición, y el paso aparece en *Lo que cambió la IA* del panel *Asistente IA*. Ahí, **Deshacer este paso** vuelve a como estaba antes de ese paso.
- **Una cosa a la vez:** si una llamada está esperando (por ejemplo, un diálogo abierto), otra llamada responde "busy" en lugar de mezclarse.
- **Con un diálogo abierto no se edita:** si Shotcut AI espera una respuesta del usuario, está arrancando o se está cerrando, las herramientas no hacen nada y devuelven un error que lo explica (con el título y el texto del diálogo). Conectarse y listar herramientas sigue funcionando.
- **Errores útiles:** los argumentos incorrectos devuelven un mensaje que la IA puede leer para corregirse (por ejemplo, qué argumentos son válidos o qué pistas existen).

## Herramientas

| Herramienta | Qué hace |
|---|---|
| `get_state` | Estado general: archivo del proyecto y si tiene cambios, perfil de vídeo, reproductor, resumen de la línea de tiempo, playlist y qué haría deshacer/rehacer. |
| `get_timeline` | Pistas (código V1/A1, nombre, silenciada, oculta, bloqueada) con sus clips: inicio, fin, duración, entrada/salida, id del archivo, fundidos, filtros y uuid; una pista o todas, compacto o completo. |
| `get_playlist` | Medios de la playlist (panel Medios): índice, id del archivo, tipo y duración. |
| `get_frame` | Imagen JPEG del vídeo: lo que muestra el visor, o el fotograma de otra posición sin mover el cabezal. |
| `list_actions` | Acciones con nombre de Shotcut (menús, barras y atajos) que `run_action` puede ejecutar. |
| `list_filters` | Filtros de vídeo y audio disponibles, con su id para `add_filter`. |
| `get_clip_filters` | Filtros de un clip de la línea de tiempo, con sus parámetros. |
| `play` | Reproduce (también hacia atrás o a otra velocidad). |
| `pause` | Pausa. |
| `seek` | Mueve el cabezal a un tiempo, en el proyecto o en el clip fuente. |
| `step` | Avanza o retrocede un número de fotogramas. |
| `undo` | Deshace el último cambio (como Ctrl+Z). |
| `redo` | Rehace el último cambio deshecho. |
| `run_action` | Ejecuta una acción con nombre (por ejemplo `timelineSplitAction` o `timelineZoomFitAction`); no permite las que cierran o reinician la app. |
| `open_media` | Abre un archivo en el visor Fuente. |
| `add_to_playlist` | Añade archivos o carpetas al final de la playlist. |
| `open_project` | Abre un proyecto `.mlt` (si hay cambios sin guardar, pide guardarlos o `discard_changes`). |
| `save_project` | Guarda el proyecto, o lo guarda en otra ruta (como *Guardar como*); no sobrescribe otro archivo sin `overwrite`. |
| `append_clip` | Añade un clip (de la playlist o de un archivo) al final de una pista; crea las primeras pistas si la línea de tiempo está vacía. |
| `insert_clip` | Inserta un clip en un tiempo y desplaza los siguientes (ripple). |
| `overwrite_clip` | Coloca un clip en un tiempo reemplazando lo que haya. |
| `split_clip` | Divide un clip en dos en un tiempo (por defecto, el cabezal). |
| `remove_clip` | Quita un clip (cerrando el hueco o dejándolo). |
| `move_clip` | Mueve un clip a otro tiempo y/u otra pista, como arrastrarlo. |
| `trim_clip` | Recorta o alarga un clip por el inicio y/o el final. |
| `set_fade` | Pone o quita fundido de entrada y de salida. |
| `add_track` | Añade una pista de vídeo o de audio. |
| `set_track` | Renombra una pista o la silencia, oculta o bloquea. |
| `select_clips` | Selecciona clips (como hacer clic en ellos). |
| `add_filter` | Añade un filtro a un clip (con sus valores por defecto y, opcionalmente, parámetros). |
| `set_filter_param` | Cambia parámetros de un filtro de un clip. |
| `set_filter_enabled` | Activa o desactiva un filtro de un clip. |
| `remove_filter` | Quita un filtro de un clip. |
| `export_video` | Exporta la línea de tiempo a un MP4 en segundo plano, con el perfil `youtube_1080p`, `youtube_4k` o `draft` (360p rápido para revisar). Respeta la forma del proyecto: uno vertical sale vertical. Por defecto lo guarda en la carpeta Vídeos con el nombre del proyecto y no sobrescribe sin `overwrite`. |
| `get_jobs` | Trabajos en segundo plano (exportaciones…): estado (`pending`, `running`, `done`, `failed`…), progreso, archivo y, si falla, el final del registro. |
| `add_transition` | Fundido cruzado (con el audio mezclado) entre un clip y el anterior de su pista; los siguientes se mueven a la izquierda para no dejar hueco. |
| `add_title` | Texto sobre el vídeo desde un tiempo y durante un rato, arriba, en el centro o abajo, en una pista «Títulos» que crea si no existe; color y fondo opcionales. |
| `set_volume` | Cambia el volumen de un clip en dB (filtro *Ganancia / Volumen*; si ya lo tiene, cambia el mismo). |
| `normalize_audio` | Iguala la sonoridad de un clip a −14 LUFS (u otro valor) con *Normalizar: una pasada*. |
| `add_marker` | Pone un marcador (o un rango) en la línea de tiempo con una nota. |
| `list_markers` | Marcadores de la línea de tiempo: texto, inicio, fin y color. |
| `apply_edit_plan` | Monta una edición entera desde un **EditPlan v1** (clips con entrada/salida, fundidos cruzados, fundidos, volumen, filtros, textos, marcadores y, si se pide, la exportación) en **una sola llamada y un solo paso de deshacer**. Primero revisa el plan: si algo está mal no cambia nada y dice dónde y cómo arreglarlo. Con `dry_run` solo lo revisa y cuenta lo que haría. |
| `export_edit_plan` | El proyecto actual como EditPlan v1, para cambiarlo y volver a aplicarlo con `mode: replace`. |
| `render_preview` | Hoja de contactos del montaje: N fotogramas repartidos por toda la línea de tiempo (o un tramo) en una sola imagen, con su tiempo, para revisarlo de un vistazo antes de exportar. |
| `review_timeline` | Revisa el montaje como un editor y lista qué arreglar, con su tiempo y cómo: tramos en negro, cortes de menos de 0,4 s, textos demasiado cortos para leerse o a la vez, sonido después de la imagen o música que se acaba antes, pistas silenciadas u ocultas con clips, ganancia excesiva y final sin fundido. Incluye una lista de comprobación final. |
| `add_subtitles` | Subtítulos quemados con estilo: una pista de subtítulos nueva (panel *Subtítulos*) y el filtro *Quemar subtítulos* en la salida. Acepta los segmentos de `transcribe`; `words_per_item` los parte en trozos cortos como en los *reels*. |
| `reframe_vertical` | Versión vertical (9:16) para Reels, Shorts o TikTok: un proyecto nuevo junto al actual donde cada clip llena el cuadro, y lo abre. Con `follow` el encuadre de cada clip sigue a su sujeto (lo que se mueve, las personas) como lo haría un cámara: con calma y saltando solo en los cortes; sin él, va centrado. El original no cambia; hay que guardarlo antes. |
| `set_clip_speed` | Cámara lenta o acelerado de un clip de vídeo o audio (de 0,1x a 20x), como el campo *Velocidad* de sus *Propiedades*: usa el mismo trozo del archivo, así que el clip se alarga o se acorta, y conserva sus filtros. Por defecto mueve los clips siguientes de la pista (`ripple`) y mantiene el tono de las voces (`keep_pitch`). |
| `speed_ramp` | Rampa de velocidad: la velocidad cambia poco a poco entre puntos (por ejemplo normal → cámara lenta → rápido). Parte el clip en tramos cortos, cada uno a su velocidad, así que funciona con cualquier vídeo y cada tramo se puede retocar. |
| `ken_burns` | Movimiento lento en un clip, sobre todo en fotos: acercarse o alejarse de un punto (`zoom_in`, `zoom_out`) o recorrerla (`pan_left`, `pan_right`), con *Tamaño, posición y rotación*. |
| `picture_in_picture` | Imagen dentro de imagen: el clip se ve pequeño en una esquina (o en el centro) sobre el vídeo de debajo, por ejemplo la cara sobre una grabación de pantalla. Avisa si no hay nada debajo. |
| `adjust_color` | Corrige o da estilo al color de un clip o de todo el vídeo (`whole_video`): brillo, contraste y saturación (de −100 a 100; saturación −100 es blanco y negro), temperatura en Kelvin (6500 neutro; menos calienta la imagen, más la enfría) y una LUT 3D (`.cube`). Usa los filtros de Shotcut (*Brillo*, *Contraste*, *Saturación*, *Balance de blancos* y *LUT (3D)*): llamarla otra vez cambia los mismos y se pueden ajustar en *Filtros*. |

### Estilos de texto

`add_title`, los textos del EditPlan (`"style"`) y `add_subtitles` comparten cuatro estilos:
- `classic`: blanco con contorno oscuro (por defecto);
- `bold`: letras grandes amarillas con contorno negro, para *reels*;
- `boxed`: blanco sobre una caja oscura, se lee bien sobre vídeo cargado;
- `minimal`: letras finas con sombra suave.

Un `color` o un `background` indicados mandan sobre el estilo. `export_edit_plan` devuelve el estilo de cada texto.

### EditPlan v1: una edición entera en una llamada

En lugar de 30 llamadas clip a clip, la IA describe el resultado y Shotcut AI lo construye. Los tiempos van en segundos (o un *timecode*); `in` y `out` son del archivo; los clips de una pista van uno detrás de otro salvo que lleven `start`; los textos siempre llevan `start`.

```json
{
  "version": 1,
  "mode": "replace",
  "media": {"a": {"path": "C:/Videos/playa.mp4"}, "m": {"path": "C:/Musica/verano.mp3"}},
  "tracks": [
    {"type": "video", "items": [
      {"media": "a", "in": 3.2, "out": 6, "fade_in": 0.5},
      {"media": "a", "in": 10, "out": 13.5,
       "transition_in": {"type": "crossfade", "duration": 0.5},
       "filters": [{"id": "brightness", "params": {"level": 1.1}}]}]},
    {"type": "text", "items": [{"text": "Verano 2026", "start": 0, "end": 2.5, "position": "center"}]},
    {"type": "audio", "items": [{"media": "m", "out": 6, "volume_db": -12, "fade_out": 2}]}
  ],
  "markers": [{"time": 3, "text": "clímax"}],
  "export": {"profile": "draft"}
}
```

- `mode`: `replace` (el plan es la edición entera; las pistas son V1, V2… y A1, A2… en el orden del plan) o `add` (añade a lo que hay; `"track": "V1"` continúa esa pista, y un fundido cruzado puede empezar sobre su último clip). Si la línea de tiempo tiene clips, hay que decirlo.
- `media`: claves cortas para los archivos; un clip también acepta un id como `m1` (de `get_timeline`) o una ruta absoluta.
- Clips: `media`, `in`, `out` (o `duration`), `start`, `transition_in` (`crossfade` o `cut`, con `duration`), `fade_in`, `fade_out`, `volume_db`, `loudness_lufs`, `filters` (ids de `list_filters`), `speed` (con `keep_pitch`; `in` y `out` siguen siendo del archivo, así que el clip dura `(out − in) / speed`) y `grade` (el color, con las claves de `adjust_color`: `{"saturation": 20, "temperature": 5500}`).
- Textos (en pistas `text` o `video`): `text`, `start`, `end` (o `duration`), `position` (`top`, `center`, `bottom`), `color` y `background`.
- `project` es opcional: un plan no cambia el modo de vídeo; si no coincide, o si `target_duration` no cuadra, la respuesta lo avisa.
- Aún no: subtítulos (se ponen con `add_subtitles`) y *ducking*; el plan los rechaza con un mensaje claro.
- Si algo falla a mitad (por ejemplo, un filtro que solo se puede poner una vez), Shotcut AI deshace lo hecho: o se aplica todo o nada.

**Evals:** `ai/evals/` tiene 16 encargos con su plan de referencia y comprobaciones (duración, clips, fundidos, textos y estilo, música, tramos, marcadores, filtros, velocidad, sonoridad, exportación o lo que diga `review_timeline`); 5 tienen también la versión clip a clip. `python scripts/run_edit_plan_evals.py --make-media DIR` los ejecuta en la app abierta (el CI de Linux también):
- con el plan: **16/16, una llamada por encargo**;
- clip a clip: 30 llamadas y 29 pasos para 5 encargos.

Más opciones:
- `--save-dir` guarda el plan y una hoja de contactos de cada uno;
- `--grade plan.json --task id` puntúa un plan escrito por cualquier IA;
- `scripts/run_ai_evals.py` hace que **Claude** ejecute los encargos solo, con la Skill y las herramientas MCP (`--without-plan` le quita `apply_edit_plan`, para comparar).
- Con `--provider openai --model … [--base-url …] [--api-key-env …]` hace lo mismo con **otra IA**: OpenAI, Gemini (su API compatible), OpenRouter o un `llama.cpp` local. Así se comprueba que Shotcut AI no depende de un solo modelo (6.4).

Rúbrica: [ai/evals/RUBRICA.md](../ai/evals/RUBRICA.md).

### Ejemplos de peticiones

- «Añade `C:\Videos\toma1.mp4` a la playlist y ponlo al final de V1.»
- «Divide el segundo clip de V1 en el segundo 12 y quita la parte final.»
- «Pon un fundido de entrada de 1 segundo al primer clip y enséñame cómo queda en el segundo 0.5.»
- «Añade el filtro de brillo al clip de A1… perdón, al de V1, y súbelo a 1.3.»

## Skill `editor-video` y plugin de Claude Code

`ai/plugin` empaqueta lo que Claude necesita para editar bien:
- el servidor MCP de la app (`.mcp.json`, `http://127.0.0.1:9999/mcp`);
- la Skill **`editor-video`**: cómo leer un encargo, mirar el material, montar con un EditPlan, revisar con `review_timeline` y `render_preview`, y entregar, con las reglas de oficio;
- una plantilla de *brief*;
- 6 estilos (`reel_dinamico`, `vlog`, `tutorial`, `entrevista`, `trailer`, `corporativo`) con su ritmo, sus transiciones, sus textos, sus subtítulos y su audio.

En Claude Code:

```
/plugin marketplace add Foxlith/Shotcut-AI
/plugin install shotcut-ai@shotcut-ai
```

Para Claude Desktop, sube la carpeta `ai/plugin/skills/editor-video` como Skill (*Ajustes > Capacidades*) además de conectar la app con *Conectar con Claude*.

## Chat dentro de la app (Etapa 5)

El panel **Coproducer** (el chat del Shotcut oficial) edita también el vídeo, sin Claude Desktop ni ningún otro programa:

- **Claude (Anthropic)**, el proveedor por defecto: usa la API de Mensajes (`claude-opus-5-5` por defecto; también `claude-sonnet-5-5` y `claude-haiku-5-5`), con *streaming*. Recibe las **52 herramientas** de Shotcut AI y las 4 del servidor oficial.
  - Las herramientas se ejecutan **dentro de la app** con el mismo código que el servidor MCP (no hace falta que el servidor esté activado).
  - Cada cambio es un paso «IA: …» que aparece en el chat y en *Lo que cambió la IA*.
- **Análisis de medios:** con Claude, el panel arranca también `shotcut-analysis` (silencios, transcripción, escenas, sonoridad…) y le da sus 12 herramientas (`get_jobs` se llama allí `analysis_get_jobs`), así que *«quita los silencios»* funciona sin otro programa. También arranca los generadores de `shotcut-generate` (`generate_voice_over`, `generate_background_music`…), así que *«pon música animada debajo»* crea la música y la coloca.
- **Caché de prompts:** un punto de caché tras las herramientas y las instrucciones, que no cambian, y la caché automática para la conversación, que crece en el bucle de herramientas.
- **Razonamiento:** en el bucle, los bloques de razonamiento vuelven a la API tal cual, con su firma.
- **Entradas de herramientas en *streaming*:** el JSON se comprueba de forma estricta y una entrada rota vuelve a Claude como error, sin ejecutarse. Si la respuesta se corta (`max_tokens`) o Claude la rechaza (`refusal`), no se ejecuta nada.
- **Clave:** la clave se guarda en los ajustes del panel; en Windows va cifrada con DPAPI para el usuario. Si no hay ninguna, se usa `ANTHROPIC_API_KEY`.
- **Modelo local (llama.cpp) u OpenAI compatible:** reciben 17 herramientas básicas (ver, añadir, cortar, recortar, fundidos, transiciones, títulos, volumen, velocidad, color, exportar y deshacer), porque tienen menos contexto.
- **Pruebas:**
  - `tests/test_anthropic_provider.cpp` comprueba la petición y la lectura de un *stream* grabado;
  - para probar la app sin clave, `SHOTCUT_AI_CLAUDE_URL` apunta el proveedor a un servidor simulado (solo `http://127.0.0.1` o `localhost`).

## Dos servidores MCP: el de Shotcut AI y el del Shotcut oficial

Desde la sincronización con el Shotcut oficial (diciembre de 2026) la app tiene dos servidores MCP, y no se estorban:

| | Shotcut AI (este documento) | Shotcut oficial (*Coproducer*) |
|---|---|---|
| Dirección | `http://127.0.0.1:9999/mcp`, puerto fijo | `http://127.0.0.1:<puerto>/mcp`; el puerto cambia en cada arranque. *Ayuda > Copiar el punto de acceso MCP* lo copia |
| Herramientas | Las 52 de arriba, que **editan** el proyecto y exportan, cada una un paso «IA: …» deshacible | 4 de **solo lectura**: `shotcut_project_inspect`, `shotcut_timeline_summary`, `shotcut_forum_search` y `shotcut_documentation_search` |
| Para qué | Claude Desktop, Claude Code, OpenCode, Antigravity (*Conectar con Claude*) | El panel *Chat con IA* (*Ayuda > Chat con IA*), con un modelo local (`llama-server`) o una API compatible con OpenAI |

Para que una IA edite, conecta la de Shotcut AI. La oficial sirve para preguntar dudas sobre Shotcut desde el propio chat.

## Para agentes propios: el WebSocket

En el mismo puerto (`ws://127.0.0.1:9999`) sigue el WebSocket de la primera versión, ahora con comandos que **sí se ejecutan**:

```json
{"command": "play"}
{"command": "seek", "position": 12.5}
{"command": "split_clip", "arguments": {"track": "V1", "clip": 0, "position": 3}}
```

Cualquier herramienta de la tabla sirve como `command` (`open` equivale a `open_media` y `stop` a `pause`). Responde `{"status": "success", "result": …}` o `{"status": "error", "error": …}`; un comando desconocido devuelve la lista de comandos válidos. También acepta mensajes JSON-RPC de MCP.

## Problemas comunes

- **La IA dice que Shotcut AI no está abierto:** ábrelo y mira el botón **IA** de la barra superior: en amarillo o verde, el servidor escucha. En *Settings > AI Agent (MCP)* debe decir *Listening on http://127.0.0.1:9999/mcp*.
- **"Not running: …" en ese menú:** otro programa (u otra ventana de Shotcut AI) ya usa el puerto 9999. Cierra la otra instancia, o cambia el puerto con la clave `aiServer/port` de la configuración y usa esa dirección en tu cliente (o `SHOTCUT_AI_URL` para el puente).
- **Claude Desktop o Antigravity no encuentran `python`:** usa *Conectar con Claude*, que apunta al `python\python.exe` de Shotcut AI. Si no, instala Python 3 desde python.org (marcando *Add python.exe to PATH*) o pon la ruta completa de `python.exe` en `command`.
- **Usa `127.0.0.1`, no `localhost`:** algunos programas resuelven `localhost` a IPv6 primero; el servidor escucha en los dos cuando el sistema lo permite, pero `127.0.0.1` evita dudas.
- **«File not found» con una ruta de `AppData`:** Claude Desktop instalado desde Microsoft Store guarda los archivos que escribe en `AppData` dentro de su propia carpeta privada (`AppData\Local\Packages\…\LocalCache`). Shotcut AI los busca ahí automáticamente; si aun así no aparece, guarda el archivo en Documentos, Vídeos o el Escritorio.
- **Dos procesos `shotcut.exe`:** es normal. Shotcut arranca un vigilante (*watchdog*) que abre la aplicación como segundo proceso y la vuelve a abrir con otro modo gráfico si se cuelga al arrancar.

## Pruebas

- `tests/test_mcp_protocol.cpp` (QtTest, en el CI de Linux): protocolo, HTTP, reglas de origen, configuraciones de los clientes, recetas y la configuración de Claude Desktop (fusión, copia `.bak`, archivo roto, Microsoft Store).
- `tests/test_phase10_ai_beginner_ux_verification.py`: recetas, instrucciones, panel *Asistente IA*, *Conectar con Claude*, lanzador, instalador y traducciones.
- `tests/test_phase8_ai_mcp_verification.py` (en `python tests/run_e2e_tests.py --fast`): seguridad, herramientas, esquemas, pasos de deshacer, menú y el puente de extremo a extremo contra un Shotcut AI simulado.
- `tests/test_edit_plan.cpp` (QtTest): el validador del EditPlan (tiempos, colocación, fundidos cruzados, modo `add`, errores con su sitio).
- `tests/live_mcp_smoke.py`: prueba contra la app abierta (`--read-only`, o `--media archivo` para editar y deshacer; `--bridge` para probar también el puente). El build de Windows la ejecuta con la app recién compilada.
- `scripts/sc.py`: llama a cualquier herramienta desde una terminal, por ejemplo `python scripts/sc.py call get_timeline track=V1` o `python scripts/sc.py call split_clip track=V1 clip=0 position=3`.
