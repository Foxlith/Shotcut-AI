# 🤖 AGENT.MD — Contexto del Proyecto Shotcut AI

> **Para cualquier Agente de IA o LLM que trabaje en este repositorio:**  
> Este archivo resume el estado exacto del proyecto, la arquitectura, los componentes implementados y las directrices para continuar el desarrollo sin romper funcionalidades.

---

## 🎯 Visión del Proyecto
**Shotcut AI** es una bifurcación moderna del editor de video de código abierto Shotcut, rediseñado para ofrecer una experiencia de usuario intuitiva, limpia y visualmente similar a **CapCut / editores modernos**, incorporando además un servidor WebSocket nativo para colaboración en tiempo real con agentes de Inteligencia Artificial.

---

## 📍 Estado del Proyecto: En Desarrollo Activo (Post-Auditoría 100% Exitosa)
- **Repositorio:** `C:\Users\Fox\Desktop\Shotcut-AI`
- **Última Auditoría de Victoria:** Aprobada al 100% (624/624 tests pasando, cero fallos).
- **Fase 3 (Layout Grafito):** Completada — `--fast` sube a 647 tests (23 nuevos de Fase 3). Ver detalle y estado de pruebas en *Estado de Tareas*.
- **Fase 4 (Visor y Transporte):** Completada — `--fast` sube a 670 tests (23 nuevos de Fase 4). Verificada además ejecutando la app real (Qt 6.10 + MLT 7.36 en Linux) con capturas; ver *Estado de Tareas*.
- **Fase 5 (Línea de Tiempo):** Completada — `--fast` sube a 685 tests (15 nuevos de Fase 5). Verificada en la app real con un proyecto de 4 pistas (V2, V1, A1, A2): mover clips entre pistas, bloquear, pistas más altas y selección.
- **Fase 6 (Inspector y Panel de Medios):** Completada — `--fast` sube a 715 tests (30 nuevos de Fase 6). Verificada en la app real con un proyecto con vídeos, imagen y audio en la playlist: cuadrícula de 2 columnas, búsqueda, Escala desde el Inspector (añade el filtro y se deshace), interruptores de filtros, doble clic → Filtros y cambio de clip.
- **Fase 7 (Acentos y Tema Clásico):** Completada — `--fast` sube a 735 tests (20 nuevos de Fase 7). Verificada en la app real cambiando el acento en vivo entre los 4 colores, reiniciando con el acento guardado y con el tema *Classic Fusion Dark*. Con esta fase quedan completadas todas las fases del rediseño.
- **Fase 8 (Sistema de IA en vivo, MCP):** Completada — `--fast` sube a 754 tests (19 nuevos de Fase 8) y el CI de Linux ejecuta además las pruebas C++ (`tests/test_mcp_protocol.cpp`, 34 comprobaciones). Verificada en la app real controlándola por MCP (HTTP y puente stdio) y por WebSocket: dividir, mover, recortar, fundidos, pistas, filtros, fotogramas, deshacer y seguridad (solo local, orígenes web rechazados). Guía: `docs/ai-mcp.md`.
- **Fase 9 (Percepción de la IA, Entrega 1 de `docs/ROADMAP_SHOTCUT_AI.md`):** Completada — `--fast` sube a 777 tests (23 nuevos) y QtTest a 36 comprobaciones. Nuevo servidor MCP `shotcut-analysis` (escenas, miniaturas, volumen, silencios, tempo y transcripción con whisper.cpp) y arreglos de las primeras pruebas de Fox con Claude Code (respuestas compactas, perfil real, rutas de apps de Microsoft Store). Guías: `docs/ai-analysis.md`, `docs/build-windows.md`.
- **Fase 10 (Shotcut AI para quien no sabe editar, Entrega UX):** Completada — `--fast` sube a 799 tests (22 nuevos) y QtTest a 40 comprobaciones. Incluye:
  - panel **Asistente IA**: estado de la IA con colores, *Conectar con Claude* en un clic, peticiones para copiar y lo que cambió la IA con *Deshacer este paso*;
  - 7 recetas MCP e instrucciones para principiantes;
  - el servidor se enciende y se apaga sin reiniciar;
  - Python incluido;
  - `Shotcut AI.exe` con icono e instalador con acceso directo en el escritorio.

  Guía: `docs/guia-principiante.md`.
- **Fase 11 (Línea de tiempo al estilo CapCut):** Completada.
  - Estudio de CapCut con fuentes: `docs/estudio-capcut-linea-de-tiempo.md`.
  - Ctrl+B, Ctrl+Shift+B, Q y W como segundos atajos.
  - Vista previa al pasar el ratón (botón del ojo).
  - Guía del imán y duración en cada clip.
- **Lanzador de Pruebas en Escritorio:** `C:\Users\Fox\Desktop\Probar Shotcut AI.lnk` (ejecuta con `capcut_theme.qss` y proyecto demo).

---

## 🧩 Componentes Ya Construidos y Verificados

### 1. 🖤 Identidad y Logotipo (M1)
- **Paleta de Color Oscura:** Carbón Profundo (`#1F1F26`), Grafito Pizarra (`#353744`), Titanio Sigiloso (`#8E93A4`) y Playhead Blanco (`#FFFFFF`).
- **55 Archivos de Branding:** Totalmente generados e integrados en:
  - `icons/shotcut-logo-64.svg` (vector maestro) y PNGs (16px a 1024px).
  - `packaging/windows/shotcut-logo-64.ico` (multi-frame 16..256).
  - `packaging/macos/shotcut.icns` (multi-frame 16..1024 Retina).
  - 40 imágenes adaptadas para Microsoft Store y paquetes Linux.

### 2. 🎨 Tema Visual Global QSS & Tokens "Grafito" (M2 / Fase 1)
- **Hoja de Estilos:** `capcut_theme.qss` como fuente de verdad autoritativa (eliminadas las colisiones por inyecciones inline en `MainWindow`).
- **Tokens de Diseño Grafito:**
  - Canvas base / Fondo de app: `#0B0C0F`
  - Paneles / Docks: `#15171C`, bordes: `#22252D` (12px border-radius), divisores internos: `#1F2229`
  - Tarjetas elevadas y filas de filtro: `#1D2027`
  - Estados hover: `#262A33`
  - Inputs de texto y búsqueda: `#0F1115`, borde activo: `#FF7A45`
  - Acento primario: `#FF7A45` (Naranja Grafito), texto/iconos sobre acento: `#140A05`
  - Acento suave para selecciones y píldoras activas: `#FF7A452E` / `rgba(255, 122, 69, 0.18)` (18% opacidad)
  - Jerarquía tipográfica: `#E8EAEE` (primario), `#C9CED6` (secundario), `#9AA1AD` (apagado), `#858C98` (secciones/labels), `#5F6672` (deshabilitado).
  - Tipografía Geist: `"Geist", "Segoe UI", sans-serif` para UI y `"Geist Mono", monospace` para números/timecodes.
  - Radii: 12px paneles, 7-8px botones estándar, 9px barra lateral, 9-10px segmented controls (6-7px píldoras internas), 6px clips, 4-6px chips, 9px toggles.
  - Espaciado: 8px inter-panel y márgenes externos.
- **Harmonización C++:** `MainWindow::changeTheme()` configurado con la `QPalette` oscura Grafito oficial. Inyecciones inline de constructor eliminadas.

### 3. 🧹 Barra de Herramientas Principal (M3)
- Archivo: `src/mainwindow.ui`.
- 27 botones planos reorganizados en **7 grupos lógicos con separadores**:
  1. *Archivo* (`actionOpen`, `actionOpenOther2`, `actionSave`)
  2. *Deshacer/Rehacer* (`undoStartSeparator`, `undoEndSeparator`)
  3. *Paneles Principales* (`actionTimeline`, `actionPlaylist`, `actionFilters`, `actionKeyframes`)
  4. *Paneles Secundarios* (`actionProperties`, `actionFiles`, `actionMarkers`, `actionSubtitles`, `actionNotes`)
  5. *Monitoreo y Exportación* (`actionAudioMeter`, `actionEncode`, `actionJobs`)
  6. *Utilidades* (`actionRecent`, `actionHistory`, `actionWhatsThis`)
  7. *Layouts de Trabajo* (Logging, Editing, Effects, Color, Audio, Player)

### 4. 🎛️ Reproductor y Línea de Tiempo QML (M4) — sustituido por las Fases 4 y 5
- **Barra de Transporte (`src/player.cpp`):** `layoutToolbars()` bloqueado a **1 sola fila fija compacta**, eliminando el salto dinámico a 2 filas al redimensionar.
- **Clips de Video/Audio (`src/qml/views/timeline/Clip.qml`):**
  - Esquinas redondeadas tipo píldora (`_cornerRadius: 12`).
  - Colores modernos: Video Cyan (`#20e6c5`), Audio Rosa (`#ff3b7c`), Transición Naranja (`#ff8800`).
- **Línea de Tiempo (`src/qml/views/timeline/timeline.qml`):** Selección activa en Cyan Neón transparente (`rgba(32, 230, 197, 0.2)`).
- **Purga de Íconos Heredados:** 0 referencias a íconos Oxygen antiguos. Migrado al 100% a siluetas oscuras (`:/icons/dark/32x32/`).

### 5. 🚀 Pantalla de Carga Animada (Splash Launcher)
- Archivo: `splash_launcher.pyw`.
- Reemplaza el splash screen clásico azul por una ventana moderna flotante oscura (`#16161a`).
- Muestra el nuevo **logotipo minimalista oscuro** en alta definición con un haz láser en **Cyan Neón** que se anima continuamente de **arriba hacia abajo** mientras carga.
- Conectado al acceso directo del Escritorio: `Probar Shotcut AI.lnk`.

### 6. 🤖 Servidor de IA en vivo (MCP + WebSocket) — Fase 8
- Archivos: `src/aiagentserver.cpp/.h` (transporte), `src/ai/mcpprotocol.cpp/.h` (protocolo MCP puro, probado con QtTest), `src/ai/aitools.cpp/.h` (las 33 herramientas), `scripts/shotcut_mcp_bridge.py` (puente stdio). Guía de uso: `docs/ai-mcp.md`.
- Un solo puerto (`9999`, clave `aiServer/port`), **solo en 127.0.0.1 y ::1**: MCP en `http://127.0.0.1:9999/mcp` (Claude Code, OpenCode, Antigravity) y el WebSocket `ws://127.0.0.1:9999` de siempre (comandos `{"command": ...}` que ahora sí se ejecutan). Claude Desktop usa el puente stdio instalado en `share/shotcut/mcp/`.
- Se crea al final del constructor de `MainWindow` si *Settings > AI Agent (MCP) > Enable AI Agent Server* está activado (clave `aiServer/enabled`, por defecto sí). Desde la Fase 10 ese interruptor, y *Activar* del panel *Asistente IA*, lo crean o lo borran al momento (`MainWindow::setAiServerRunning()`), sin reiniciar.
- Desde la Fase 10 también ofrece **recetas** (`prompts/list`, `prompts/get`; `AiTools::recipes()`) e **instrucciones para principiantes** (`AiTools::instructions()`). `Mcp::Server::setObserver()` le dice al panel qué cliente habla (señal `AIAgentServer::clientActivity`).

### 8. 🧑‍🏫 Asistente IA para quien no sabe editar — Fase 10
- `src/docks/aiassistantdock.cpp/.h` (`AiAssistantDock`, en *Ver*, pestaña del Inspector) tiene tres partes:
  1. **Estado:** apagada (gris), no pudo arrancar (rojo), esperando (amarillo) o conectada a *cliente* (verde, si hubo actividad en los últimos 10 min). Botones **Conectar con Claude** (Claude Desktop / Claude Code) y **Activar**.
  2. **Lo que cambió la IA:** los pasos `AI: …` de la pila de deshacer, con hora (señal `AiTools::stepDone`). *Deshacer/Rehacer este paso* llama a `QUndoStack::setIndex()`.
  3. **¿Qué quieres hacer?:** tarjetas que copian el texto de las recetas, las mismas que ofrece MCP.
- `src/ai/clientsetup.cpp/.h` (solo Qt Core, probado con QtTest) busca y fusiona `claude_desktop_config.json`, también la copia de Microsoft Store en `Packages/Claude*/LocalCache/Roaming/Claude`. Guarda antes una copia `.bak` y no toca un archivo roto. Claude Code se configura con `claude mcp add --scope user`.
- `AIAgentServer::pythonPath()` usa `<app>/python/python.exe` (el Python *embeddable* del paquete de Windows) y, si no lo hay, `python`/`python3`.
- Barra superior: el botón **IA** (`QToolButton#aiStatusButton`, antes de *Tareas*) muestra el color del estado y abre el panel. `adjustMainToolbar()` lo oculta si no cabe, para que *Exportar* nunca salga de la barra.
- La primera vez (clave `aiServer/assistantShown`) el panel se abre solo. También hay *Help > AI Assistant: First Steps* (abre `docs/guia-principiante.md` en GitHub) y *Settings > AI Agent (MCP) > Show AI Assistant / Connect to Claude Desktop / Connect to Claude Code*.
- Windows:
  - `packaging/windows/shotcut-ai-launcher.c/.rc` → `Shotcut AI.exe`, con el icono, que arranca `bin\shotcut.exe`;
  - `packaging/windows/shotcut-ai.iss` → `Shotcut-AI-Setup.exe` (Inno Setup, español/inglés, sin administrador, acceso directo en el escritorio marcado por defecto, menú Inicio, `AppMutex`);
  - el instalador de Shotcut `shotcut.iss` sigue intacto.

### 7. 👂 Análisis de medios para la IA (`shotcut-analysis`) — Fase 9
- Archivo: `scripts/shotcut_analysis.py`, instalado en `share/shotcut/mcp/` junto al puente. Es un servidor MCP por stdio con **solo la biblioteca estándar de Python** y los programas del zip (`bin/ffmpeg`, `ffprobe`, `whisper-cli`; se pueden cambiar con `SHOTCUT_FFMPEG`/`SHOTCUT_FFPROBE`/`SHOTCUT_WHISPER`). Guía: `docs/ai-analysis.md`.
- 11 herramientas:
  - `check_setup`, `probe_media`, `describe_clip`;
  - `detect_scenes` (puntuación de escena de ffmpeg), `contact_sheet` (tile + drawtext; imagen MCP);
  - `analyze_audio` (ebur128, silencedetect y tempo/beats propios: dos envolventes de *onsets*, graves y ataques, y tempo por suma de armónicos de la autocorrelación sobre los graves, con beats por programación dinámica);
  - `transcribe` (`whisper-cli -ojf`: frases, palabras y SRT; repite sin GPU si falla);
  - `analyze_folder`, `download_model` (la lista y la carpeta de modelos de Shotcut, `extensions/whispermodel`), `get_jobs` y `cancel_job`.
- Trabajos largos en hilos: cada llamada espera hasta `wait` segundos y, si no, devuelve un id de trabajo. La caché va por archivo (ruta, tamaño y fecha) en `%LOCALAPPDATA%\Meltytech\Shotcut\analysis`.
- `scripts/sc.py`: CLI para las herramientas de Shotcut AI (HTTP) o, con `--analysis`, las de este servidor.

### 6. 🧪 Infraestructura de Pruebas (E2E & Adversarial)
- Script maestro: `python tests/run_e2e_tests.py` y con `--fast` (809 tests tras la Fase 11: 624 previos + 23 de `tests/test_phase3_layout_verification.py` + 23 de `tests/test_phase4_viewer_verification.py` + 15 de `tests/test_phase5_timeline_verification.py` + 30 de `tests/test_phase6_media_inspector_verification.py` + 20 de `tests/test_phase7_accent_theme_verification.py` + 19 de `tests/test_phase8_ai_mcp_verification.py` + 23 de `tests/test_phase9_ai_analysis_verification.py` + 22 de `tests/test_phase10_ai_beginner_ux_verification.py` + 10 de `tests/test_phase11_capcut_timeline_verification.py`).
- **Entorno de pruebas en un contenedor Linux limpio** (como el de Claude Code en la nube). Hacen falta:
  - Pillow, numpy, PySide6 y pymupdf (en un *venv*), más `libegl1` y `libgl1`;
  - `.agents/TEST_INFRA.md`, que está ignorado por git;
  - un `powershell` de mentira en el PATH;
  - ejecutar la batería desde una carpeta que tenga un enlace llamado literalmente `C:\Users\Fox\AppData\Local\Programs\Shotcut\share\shotcut\qml` apuntando a `src/qml`.

  Con `gcc-mingw-w64-x86-64` instalado, la Fase 10 compila además `Shotcut AI.exe`; sin él, esa prueba se salta.
- **App real bajo Xvfb:** hace falta `SDL_AUDIODRIVER=dummy`. Sin servidor de sonido el reproductor no arranca, así que el visor se queda negro y en 00:00:00.000 aunque se haga clic en la regla.
- Prueba en vivo del servidor de análisis con los programas reales: `python tests/live_analysis_smoke.py` (genera medios de contenido conocido con `tests/media/make_samples.py`; `--speech archivo --expect texto` y `--download-model nombre` para la transcripción). El build de Windows la ejecuta con el zip, un modelo `tiny-q5_1` descargado por el servidor y la muestra `jfk.wav` de whisper.cpp. En `--fast`, ffmpeg, ffprobe y whisper-cli están simulados (`tests/media/fake_ffmpeg.py`, `fake_whisper.py`).
- Pruebas C++ (QtTest, `-DSHOTCUT_BUILD_TESTS=ON` y `ctest`, también en el CI de Linux): `tests/test_mcp_protocol.cpp` (protocolo, recetas, observador y `ClientSetup`) y las dos de upstream.
- Prueba en vivo del servidor de IA con la app abierta: `python tests/live_mcp_smoke.py` (`--read-only`, `--media archivo`, `--bridge ruta`); el build de Windows la ejecuta con la app recién compilada.
- Validador AST: Escaneo de 436 archivos QML/JS con 0 errores de sintaxis.
- Pruebas de estrés y adversariales integradas en Tier 5.

---

## 🔄 Estado de Tareas
- **Fase 1: Rediseño Radical — Tema Base, Tipografía y Tokens Grafito (`capcut_theme.qss`, `src/mainwindow.cpp`):** [COMPLETADO - REVISIÓN ADVERSARIAL R3 APROBADA AL 100%]
  - `capcut_theme.qss`: Reescrito integralmente con la especificación "Grafito" (Canvas base `#0B0C0F`, Paneles `#15171C`, Bordes `#22252D`, Divisores `#1F2229`, Tarjetas elevadas `#1D2027`, Hover `#262A33`, Inputs `#0F1115`, Acento primario `#FF7A45` con texto `#140A05` de alto contraste, acento suave `#FF7A452E` / `rgba(255, 122, 69, 0.18)` al 18% para selecciones activas).
  - Jerarquía tipográfica y radios normalizados: `#E8EAEE` (primario), `#C9CED6` (secundario), `#9AA1AD` (apagado), `#858C98` (secciones), `#5F6672` (deshabilitado). Radios de 12px en paneles, 7-8px botones estándar, 9px barra lateral, 9-10px segmented controls con píldoras internas de 6-7px, 6px clips, 4-6px chips, 9px toggles y separación inter-panel de 8px.
  - Tipografía Geist: Integrada en CSS/QSS (`"Geist", "Segoe UI", sans-serif` para interfaz y `"Geist Mono", monospace` para timecodes, posiciones y campos numéricos, incluyendo `TimeSpinBox`, `QPlainTextEdit` y `QTextEdit`).
  - Blindaje Adversarial R3:
    - Integración de `QTabWidget` y `QTabWidget::pane` (`border: 1px solid #22252D; border-radius: 8px; background-color: #15171C;`) en `capcut_theme.qss` y fallback de C++, garantizando que el panel de Exportar (`encodedock.ui`) y Propiedades adopten la estética Grafito en lugar de los bordes Fusion por defecto.
    - Integración de `QStatusBar` (`#0B0C0F` canvas, divisor `#1F2229`, texto `#9AA1AD`) y `QDialog` en el canvas global.
    - Subcontroles explícitos `::item:hover` (`#262A33`) y `::item:selected` (acento suave `#FF7A452E` con texto `#FF7A45`) en `QTreeView`, `QListView` y `QTableView`.
    - Eliminadas URLs vacías (`titlebar-close-icon: url()`) en `QDockWidget` que generaban ruido en motores de estilos.
  - `src/mainwindow.cpp`:
    - Purgadas las cadenas inline del constructor `MainWindow::MainWindow` eliminando la colisión de triple-inyección y consolidando `capcut_theme.qss` como fuente de verdad autoritativa.
    - Actualizado `MainWindow::changeTheme()` con la `QPalette` oscura Grafito oficial (`Window` `#0B0C0F`, `Base` `#0F1115`, `AlternateBase` `#1D2027`, `Highlight` `#FF7A45`, `HighlightedText` `#140A05`, `Button` `#15171C`, `ButtonText` `#E8EAEE`, `ToolTipBase` `#1D2027`, `ToolTipText` `#E8EAEE`, `Disabled WindowText` `#5F6672`).
    - Hoja de estilos de respaldo (fallback) en `changeTheme()` blindada con soporte completo para `QDialog`, `QTabWidget::pane`, `QStatusBar`, `QToolTip` y tipografía `Geist Mono` para displays numéricos.
  - `src/mainwindow.ui` y `src/docks/playlistdock.ui`:
    - Purgados los estilos inline residuales con `#20e6c5` (cian obsoleto), migrando `dropZoneCard` y `mainToolBar` al 100% de tokens Grafito (#0B0C0F, #15171C, #FF7A45, #1D2027, #343944).
  - Validación automatizada: 100% pass (613/613 tests en modo fast, 624/624 tests en modo completo, exit code 0). Cero advertencias del motor QSS en PySide6, llaves 100% balanceadas y contrastes WCAG AA/AAA verificados matemáticamente (>4.5:1).

- **Rediseño del Panel de Medios (`src/docks/playlistdock.ui`, `src/docks/playlistdock.cpp`, `src/docks/playlistdock.h`):** [COMPLETADO - SINCRONIZADO A GRAFITO]
  - Antiguo texto instructivo en `textBrowser` reemplazado por la tarjeta visual moderna estilo CapCut con contorno punteado (`border: 2px dashed #343944`), fondo `#15171C` / `#1D2027`, hover naranja Grafito `#FF7A45`.
  - Incluye ícono circular prominente de importación (`document-import.png`), títulos amigables *"Importar Archivos / Arrastra videos, fotos o audios aquí"*, botón interactivo de importación (`list-add.png`) conectado a `onAddFilesActionTriggered()`, y texto informativo de formatos compatibles.
  - Accesibilidad por teclado completa (`StrongFocus` en contenedor `dropZoneCard`, ícono y botón; activación por `Return`, `Enter` y `Space`).
  - Sincronización bidireccional de ciclo de vida en `PlaylistDock::onPlaylistModified()` (`ui->stackedWidget->setCurrentIndex(nonEmptyModel ? 1 : 0)`), asegurando que el placeholder reaparece al vaciar la lista y se oculta automáticamente al importar clips nuevos.
  - Validación completa: 624/624 pruebas E2E (80.93s) y 613/613 pruebas fast (8.64s) pasando con 0 errores (Exit code 0).

- **Fase 2: Rediseño Radical — Iconografía Lucide de Trazo SVG y Estandarización de Barras de Herramientas (`icons/dark/32x32/`, `icons/resources.qrc`, `capcut_theme.qss`, `src/widgets/docktoolbar.cpp`, `src/widgets/docktoolbar.h`, `src/mainwindow.ui`, `src/mainwindow.cpp`, `src/docks/timelinedock.cpp`, `src/docks/playlistdock.cpp`, `src/docks/filesdock.cpp`):** [COMPLETADO - REVISIÓN ADVERSARIAL R3 FINAL APROBADA AL 100%]
  - **Biblioteca de Iconos de Trazo Lucide:**
    - 87 iconos maestros modernizados a la especificación de trazo continuo Lucide (viewBox `0 0 24 24`, grosor de trazo `1.75`, uniones y extremos redondeados `round cap / round join`, sin relleno superfluo, trazo `#9AA1AD` Grafito Muted en reposo).
    - Cobertura completa de las familias de acciones requeridas y barras de docks:
      1. *Controles de transporte:* `media-playback-start`, `media-playback-pause`, `media-seek-backward`, `media-seek-forward`, `media-skip-backward`, `media-skip-forward`, `media-playback-loop`, `media-playback-stop`, `player-volume`.
      2. *Herramientas de edición de línea de tiempo:* `edit-cut`, `edit-copy`, `edit-paste`, `edit-delete`, `split`, `slice`, `lift`, `overwrite`, `list-add`, `list-remove`, `marker`, más `audio-input-microphone` (grabación de voz en off / audio).
      3. *Conmutadores de modo:* `snap` (herradura magnética Lucide), `target` (ripple de pista individual Lucide concéntrico), `ripple-all` (ripple multitrap), `ripple-marker`, `scrub_drag` (mano de arrastre).
      4. *Cabecera de pistas (TrackHead):* `layer-visible-on`, `layer-visible-off`, `object-locked`, `object-unlocked`, `audio-volume-high`, `audio-volume-muted`.
      5. *Navegación global, docks y utilidades (87 iconos totales):* `document-new`, `document-open`, `document-save`, `edit-undo`, `edit-redo`, `view-filter`, `help-contextual`, `audio-meter`, `window-close`, `media-record`, `view-fullscreen`, `system-file-manager`, `view-history`, `run-build`, `chronometer`, `document-edit`, `view-media-playlist`, `dialog-information`, `document-open-recent`, `subtitle`, `view-time-schedule`, `edit-clear`, `zoom-fit-best`, `zoom-in`, `zoom-out`, `zoom-original`, `show-menu`, `format-indent-less`, `format-indent-more`, `view-grid`, `folder-new`, `list-add-files`, `dialog-ok`, `view-list-details`, `view-list-icons`, `view-list-text`, `server-database`, `view-refresh`, `document-import`, `document-export`.
      6. *Adiciones de Blindaje Adversarial R3 (15 iconos clave):* `view-choose` (conmutador de paneles/carpetas en Playlist y Files docks), `quickopen` (smart bins en Playlist dock), `keyframes-filter-in` y `keyframes-filter-out` (límites de filtro y subtítulos en Keyframes y Subtitles docks), `keyframes-simple-in` y `keyframes-simple-out` (rampas de fade de keyframes simples), `4-direction` (traslación de subtítulos), `speech-to-text` (transcripción por voz), `text-speak` (síntesis de voz a texto), `font` (incrustación de subtítulos), `zoom-select` (enfoque y zoom de alcance de video), `folder` (carpeta unificada), `download` (descarga de modelos y extensiones), `fire` (elementos populares), `keyframe-linear` (interpolación lineal de keyframes).
    - **Purga Total de Íconos Heredados Oxygen:** El recuento de imágenes rasterizadas de 8 bits indexadas (`mode: P`) en `icons/dark/32x32/` descendió exactamente de 13 a **0 (100% erradicado)**.
    - *Integración Dual SVG/PNG y QRC:* Cada icono cuenta con su vector maestro SVG (`icons/dark/32x32/*.svg`) y contraparte rasterizada en 32x32 PNG de alta resolución con canal alfa anti-aliased (RGBA).
    - `icons/resources.qrc` actualizado a **677 recursos registrados** (87 nuevos SVG añadidos), con 100% de existencia física en disco y 0 duplicados.
  - **Estandarización de Dimensiones (18px / 15px), Especificidad QSS y Escalado DPI:**
    - `capcut_theme.qss`: Regla global `QToolBar { qproperty-iconSize: 18px 18px; }`. Regla compacta redefinida con especificidad precisa: `DockToolBar#timelineToolbar, DockToolBar[compact="true"], QToolBar#timelineToolbar, QToolBar[compact="true"], QToolBar.compactToolbar, #timelineDock QToolBar { qproperty-iconSize: 15px 15px; }`.
    - Eliminado el defecto de anulación inline en `src/docks/playlistdock.cpp` y `src/docks/filesdock.cpp` en `toolbar2` (filtros Video, Audio, Imagen, Otros). Se asignaron los objectNames `playlistFiltersToolbar` y `filesFiltersToolbar`, aplicando la hoja de estilos con tokens Grafito (`#1D2027` base, `#22252D` borde, 6px radio, `#9AA1AD` texto reposo, `#262A33` hover con texto `#E8EAEE`, acento suave `rgba(255, 122, 69, 0.18)` al estar activo/marcado con texto `#FF7A45`, `#FF7A45` presionado, `#5F6672` deshabilitado).
    - `src/mainwindow.ui`: Propiedad `iconSize` fijada en 18×18 px en `mainToolBar`.
    - `src/mainwindow.cpp`: Inicialización en constructor y toggle `on_actionShowSmallIcons_toggled` estandarizados al binomio 18px estándar / 15px compacto (`Settings.smallIcons() ? QSize(15, 15) : QSize(18, 18)`). Hoja de estilos de respaldo sincronizada con 18px para `QToolBar`, 15px para toolbars compactas (`QToolBar.compactToolbar`), `playlistFiltersToolbar` / `filesFiltersToolbar`, color `#9AA1AD`, y reglas completas `:pressed`, `:checked:pressed` y `:disabled`.
    - `src/docks/timelinedock.cpp`: Corregido defecto de orden de inicialización: `toolbar->setObjectName("timelineToolbar"); toolbar->setProperty("compact", true); toolbar->updateStyle();`.
    - `src/widgets/docktoolbar.h` / `src/widgets/docktoolbar.cpp`: `updateStyle()` expuesto como slot público y añadido manejador reactivo `DockToolBar::event()` para `QEvent::DynamicPropertyChange`. Añadido soporte `:pressed`, `:checked:hover` y `:checked:pressed` en stylesheet interna.
    - Escalado DPI continuo y nítido verificado en pruebas unitarias a 100%, 125%, 150% y 200%.
  - **Armonización de Estados de Color Grafito:**
    - Reposo / Inactivo: `#9AA1AD` (Muted).
    - Hover: `#E8EAEE` (Texto primario) sobre fondo `#262A33`.
    - Presionado: `#FF7A45` de alto contraste sobre fondo `#FF7A45` / texto `#140A05`.
    - Activo / Seleccionado: `#FF7A45` (Acento Naranja Grafito) con fondo suave al 18% `rgba(255, 122, 69, 0.18)` (`#FF7A452E`).
    - Activo y Presionado (`:checked:pressed`): `#FF7A45` de alto contraste sobre texto `#140A05`.
    - Deshabilitado: `#5F6672`.
  - **Validación Automatizada:**
    - Suite de regresión e2e completa: 635/635 tests pasando (81.34s, exit code 0).
    - Suite rápida e2e: 624/624 tests pasando (9.05s, exit code 0).
    - Suite unitaria `tests/test_phase2_icon_and_theme_verification.py` ampliada y blindada con 11/11 tests pasando al 100% en 0.246s incluyendo validación real bajo `capcut_theme.qss` y barras de filtro de docks.

- **Fase 3: Estructura de Docks y Layout Superior — Barra superior de 52 px, barra lateral de 52 px y cuadrícula de 4 columnas (`src/mainwindow.ui`, `src/mainwindow.cpp`, `src/mainwindow.h`, `src/defaultlayouts.h`, `src/settings.cpp`, `src/settings.h`, `capcut_theme.qss`, `scripts/generate_grafito_layout.py`, `tests/test_phase3_layout_verification.py`, `tests/test_adversarial_m4_icons.py`, `tests/run_e2e_tests.py`):** [COMPLETADO — COMPILA Y ENLAZA EN CI LINUX (Qt 6.11); PENDIENTE DE VALIDACIÓN VISUAL EN EL BINARIO DE WINDOWS]
  - **Barra superior (52 px) — `ui->mainToolBar`:**
    - `src/mainwindow.ui`: la toolbar contiene solo `actionMainMenu` (nuevo, icono `show-menu`), `dummyAction` (ancla), `undoStartSeparator`/`undoEndSeparator` (Deshacer/Rehacer se insertan entre ellos), `actionJobs` y `actionEncode`. Las 20 acciones de docks que vivían allí se reubicaron (ver invarianza).
    - `MainWindow::setupTopBar()`: logotipo `QLabel#topBarLogo` de 28 px sobre acento `#FF7A45`; bloque de proyecto `QToolButton#projectButton` (nombre + desplegable con los 10 proyectos `.mlt` recientes, Abrir, Guardar, Guardar como, Mostrar carpeta) y `QLabel#projectMeta` con `"1920×1080 · 30 fps · Stereo · Saved"` (`updateProjectInfo()`, se refresca desde `updateWindowTitle()` y `changeEvent(QEvent::ModifiedChange)`).
    - Altura: `setFixedHeight(kTopBarHeight + kPanelGap)` = 52 + 8 y `setContentsMargins(0, 0, 0, kPanelGap)` para centrar los controles en la barra de 52 px; el QSS pinta los 8 px como margen. **Importante:** el pulido (hoy `Util::repolish()`, antes `ensurePolished()`, ver Fase 4) va antes de `setFixedHeight()` porque el motor QSS reinicia el tamaño mínimo al pulir el widget (sin ello la barra medía 57 px).
    - `updateLayoutSwitcher()` reescrito: un único control segmentado `QWidget#workspaceSwitcher` (Registro | Edición | Efectos | Color | Audio | Reproductor) con los `actionLayout*` existentes (mismos atajos Alt+1..6). `kLayoutSwitcherName` = `"workspaceSwitcher"`.
    - Derecha: Deshacer/Rehacer, `QToolButton#jobsButton` (texto `Jobs (n)` con los trabajos pendientes vía `updateJobsButton()` conectado a `JOBS`) y `QToolButton#exportButton` primario (`actionEncode` → abre el panel Exportar, `onEncodeTriggered()`).
    - `applyTopBarButtonStyles()` re-aplica los estilos fijos cuando cambia "Show Text Under Icons" (QToolBar propaga su estilo a todos sus botones). Deshacer/Rehacer siguen respetando esa preferencia (por defecto `textUnderIcons=true` muestra texto bajo el icono; desactivarla deja la barra idéntica al mockup).
    - `adjustMainToolbar()` ahora oculta la línea de metadatos en ventanas < 1200 px (antes quitaba botones de docks).
  - **Menú hamburguesa y barra de menús clásica:**
    - `updateMenuBarVisibility()`: oculta `menuBar()` (salvo barra nativa de macOS) y nunca oculta a la vez la barra de menús y la barra superior. Nueva opción `View > Show Menu Bar` (`actionShowMenuBar`, `Settings.showMenuBar()`, clave `menuBar`, por defecto `false`).
    - `setupMainMenu()`: `m_mainMenu` reutiliza exactamente los mismos `QMenu` de la barra (Archivo, Editar, Ver, Reproductor, Ajustes, Ayuda) más Abrir / Generar (`actionOpenOther2`) al inicio.
    - `registerMenuShortcuts()`: registra todas las acciones de los menús en la ventana; con la barra de menús oculta Qt desactivaría sus atajos (Ctrl+S, Ctrl+Z, Alt+1..6, Ctrl+1..9…).
    - Tecla `Alt` sola (pulsar y soltar) abre el menú principal (`eventFilter` + `showMainMenu()`).
    - `on_actionOpenOther2_triggered()` blindado: si el botón ya no está en la barra, abre el menú Generar en la posición del cursor.
  - **Barra lateral de iconos (52 px) — `MainWindow::setupSideBar()`:** dock `sideBarDock` sin barra de título (ancho fijo 52, solo `DockWidgetClosable` para `View > Sidebar`) con `QToolBar#sidebarToolBar` vertical: Medios (`actionPlaylist`), Filtros, Fotogramas clave, Subtítulos, Notas, Reciente y, al fondo, Ayuda (`actionWhatsThis`). Botones de 40×40; el icono del panel visible se marca con la propiedad `active` (acento suave). `on_actionShowTitleBars_triggered()` nunca le añade barra de título.
  - **Cuadrícula de 4 columnas — `setupAndConnectDocks()`:** `setTabPosition(North)`, márgenes exteriores `setContentsMargins(8, 0, 8, 8)`.
    - Col. 1 `sideBarDock` (52) · Col. 2 Medios (300): `PlaylistDock` + `FilesDock` + `RecentDock` (visibles) + Notes/Subtitles/Elements (ocultos, se abren como pestaña desde la barra lateral) · Col. 3 visor (flexible, widget central) · Col. 4 Inspector (300): `propertiesDock` + `FiltersDock` + `JobsDock` + `historyDock` (+ `EncodeDock` oculto, lo abre Exportar) · Inferior: `TimelineDock` a ancho completo con `KeyframesDock`/`MarkersDock` como pestañas. `resetDockCorners()` sin cambios (esquinas inferiores → área inferior).
    - `m_filtersDock->setMinimumSize(300, 300)` (antes 400) para caber en la columna Inspector.
    - Todos los docks reciben `Qt::WA_StyledBackground`, de modo que la regla `QDockWidget` de `capcut_theme.qss` los pinta como paneles flotantes `#15171C` con borde `#22252D` y radio 12 px separados por el `QMainWindow::separator` de 8 px.
  - **Estados serializados (`src/defaultlayouts.h`) y migración:**
    - Los 6 `kLayout*Default` se regeneraron con `scripts/generate_grafito_layout.py` (réplica PySide6 con los mismos `objectName`; `restoreState()` solo empareja por nombre). Todos comparten el esqueleto Grafito y conservan el propósito de cada espacio: Registro (sin timeline), Edición (referencia), Efectos (Filtros al frente + medidor de picos junto al visor + Keyframes), Color (scopes de vídeo bajo el Inspector), Audio (scopes de audio + medidor), Reproductor (solo visor + barra lateral). Motivo: los estados antiguos no conocían `sideBarDock` y lo dejaban en posiciones erróneas (incluso fuera de pantalla).
    - Geometría verificada a 1440×900: `8 | 52 | 8 | 300 | 8 | 748 | 8 | 300 | 8` px, barra 52 + 8, fila superior 500 px, separador 8, timeline 324 px a ancho completo (1424 px), margen inferior 8.
    - `kDockLayoutVersion` = 2: en el primer arranque con un layout guardado anterior se aplica una vez el nuevo `kLayoutEditingDefault`, se borran los estados por espacio de trabajo guardados (`__1`..`__6`) y el modo pasa a Edición. Los layouts personalizados con nombre se conservan.
    - Regenerar: `python scripts/generate_grafito_layout.py --write`; vista previa: `python scripts/generate_grafito_layout.py --screenshot preview.png --workspace Editing`.
  - **`capcut_theme.qss` (sección 3b) + respaldo en `changeTheme()`:** `QToolBar#mainToolBar` (`#0B0C0F`, divisor `#1F2229`, margen inferior 8 px), `QLabel#topBarLogo`, `QToolButton#projectButton`, `QLabel#projectMeta` (`#858C98` 11 px), `QWidget#workspaceSwitcher` (`#0F1115`, radio 10 px; píldora activa `#262A33`/`#E8EAEE` radio 7 px), `QToolButton#jobsButton` (secundario, borde `#2A2E37`), `QToolButton#exportButton` (`#FF7A45`/`#140A05`, hover `#FF8F61`, pressed `#E66835`, disabled `#262A33`/`#5F6672`), `QToolBar#sidebarToolBar` (panel `#15171C` radio 12 px, botones radio 9 px).
  - **Invarianza (Matriz de Correspondencia):** ninguna acción eliminada. Las 24 acciones de la toolbar anterior siguen accesibles: Abrir/Generar/Guardar → menú principal y selector de proyecto; paneles → barra lateral, pestañas de Medios/Inspector/Timeline y `View` (mismos atajos Ctrl+1..9); Medidor de audio → `View > Scopes` (se integrará en el visor en la Fase 4); Exportar/Tareas → barra superior; Espacios de trabajo → control segmentado + `View > Layout`. Verificado por `test_l6_former_toolbar_commands_keep_an_entry_point`.
  - **Pruebas:**
    - Nueva suite `tests/test_phase3_layout_verification.py` (23 tests, registrada en Tier 5 de `tests/run_e2e_tests.py`): contratos estáticos de `.ui`/`.cpp`, restauración de los 6 estados en la réplica con medición exacta de geometría, determinismo del generador, reglas QSS (parseo sin advertencias) y colores renderizados (Exportar `#FF7A45`, divisor `#1F2229`, hueco `#0B0C0F`, panel lateral `#15171C`). Mutaciones comprobadas: cambiar el color de Exportar, volver a los estados antiguos, quitar Notas de la barra lateral o añadir un botón a la toolbar hacen fallar la suite.
    - `tests/test_adversarial_m4_icons.py::test_dimension3_toolbar_separator_clusters` actualizado: exigía > 20 botones y ≥ 5 separadores en `mainToolBar` (diseño M3), incompatible con la especificación de Fase 3; ahora valida los clústeres de la barra Grafito y que los paneles estén en la barra lateral.
    - Resultado `python tests/run_e2e_tests.py --fast`: **647/647 (exit code 0)** reproduciendo el entorno de Windows de Fox (`.agents/TEST_INFRA.md` presente, `powershell` disponible y QML instalado en la ruta de `INSTALLED_QML`). En un contenedor Linux limpio fallan solo 2 tests dependientes de ese entorno, igual que antes de la Fase 3: `test_f13_01_test_infra_spec_exists` (`.agents/` está en `.gitignore`) y `setUpClass` de `test_adversarial_m4_icons` (llama a `powershell`) / `test_dimension2_qml_source_installed_sync` (ruta `C:\Users\Fox\...`).
    - C++: `mainwindow.cpp` (y la salida de moc/uic) compila sin errores ni advertencias nuevas contra Qt 6.4 con `-Wall -Wextra` en el contenedor. En el PR [Foxlith/Shotcut-AI#1](https://github.com/Foxlith/Shotcut-AI/pull/1) el check **Check Linux Build** (Debian unstable, Qt 6.11) compila y enlaza la aplicación completa en verde, y **check-code-format** (clang-format-14) también pasa. **Para ver la Fase 3 en la app de Windows hay que recompilar el binario**; con el binario actual solo cambia el estilo QSS de la toolbar.
  - **Arreglo de CI (commit `2c78aff`):** ambos checks estaban en rojo en `master` desde el commit de las Fases 1 y 2.
    - `src/widgets/docktoolbar.cpp`: añadido `#include <QEvent>`; `DockToolBar::event()` (Fase 2) usaba `QEvent::DynamicPropertyChange` con solo una declaración adelantada y no compilaba con Qt 6.11.
    - clang-format-14 aplicado a `src/aiagentserver.cpp`, `src/aiagentserver.h`, `src/docks/filesdock.cpp`, `src/docks/playlistdock.cpp`, `src/mainwindow.cpp`, `src/player.cpp` y `src/widgets/scopes/videozoomscopewidget.cpp` (solo formato). En `mainwindow.cpp` los bloques de QSS en línea (`capcutQss` y el respaldo de `changeTheme()`) quedan entre `// clang-format off` / `// clang-format on` para conservar una regla por línea, que las pruebas de Fases 1–3 comparan literalmente. Tras el arreglo: 647/647 en `--fast`.

- **Fase 4: Visor de Video y Controles de Transporte — cabecera de 44 px, escenario `#08090B` con medidor de picos de 6 px, barra de progreso de 4 px y fila de transporte con Play de 44 px (`src/player.cpp`, `src/player.h`, `src/scrubbar.cpp`, `src/scrubbar.h`, `src/widgets/transportplaybutton.cpp/.h` (nuevo), `src/widgets/scopes/playerpeakmeterwidget.cpp/.h` (nuevo), `src/widgets/scopes/audiopeakmeterscopewidget.cpp/.h`, `src/util.cpp`, `src/util.h`, `src/mainwindow.cpp`, `src/CMakeLists.txt`, `capcut_theme.qss`, `scripts/generate_lucide_icons.py`, `icons/dark/32x32/go-{first,previous,next,last,down}.{svg,png}`, `icons/resources.qrc`, `tests/test_phase4_viewer_verification.py` (nuevo), `tests/test_phase3_layout_verification.py`, `tests/run_e2e_tests.py`):** [COMPLETADO — COMPILADO, INSTALADO Y EJECUTADO CON Qt 6.10 + MLT 7.36 EN LINUX; PENDIENTE DE RECOMPILAR EL BINARIO DE WINDOWS]
  - **Panel único `QWidget#Player`** (`#15171C`, borde `#22252D`, radio 12 px, `WA_StyledBackground`): cabecera, escenario, barra de progreso y fila de transporte (márgenes de 1 px para no pisar el borde).
  - **Cabecera (44 px, `QWidget#playerHeader`, divisor `#1F2229`):**
    - `[ Fuente | Proyecto ]`: el mismo `m_tabs` (mismas señales `onTabBarClicked`, mismos índices `SourceTabIndex`/`ProjectTabIndex`) como control segmentado `QTabBar#playerTabs` (`#0F1115`, pestaña activa `#262A33`/`#E8EAEE`), de tamaño fijo para que nunca se recorte.
    - Mensajes de estado (`StatusLabelWidget`) en el espacio libre, elididos a ese ancho.
    - Chip `QLabel#playerProfileChip` `1920×1080 · 30 fps` (tooltip *Video mode* / *Video mode: Automatic*); se actualiza con `MainWindow::profileChanged` → `Player::onProfileChanged()` y al abrir un productor.
    - Zoom `QToolButton#playerZoomButton` con texto `Fit`/`N%` y el mismo menú (Fit, 10 %…1000 %); rejilla con el mismo menú (2×2…9:16 y *Snapping*); botón de pantalla completa enlazado a `ui->actionEnterFullScreen` con `Player::setFullScreenAction()`.
    - La parte de menú de los botones `MenuButtonPopup` (zoom, rejilla, bucle) usa `::menu-button` transparente y la flecha Lucide `go-down` (antes el estilo base dibujaba cajas oscuras).
  - **Escenario (`QWidget#playerStage`, `#08090B`):** por QSS y por paleta (`kStageColor`); además la paleta `Window` de `m_videoWidget` pasa a `#08090B` porque el `VideoWidget` usa ese color como color de borrado (el letterbox era `#0B0C0F`). Relleno de 8 px.
  - **Medidor de picos integrado (`PlayerPeakMeterWidget`):** subclase de `ScopeWidget` (calcula en el hilo de scopes como los demás scopes, sin bloquear la UI); dos barras de 6 px a la derecha del vídeo, pista `#1D2027`, degradado `#2BB596`→`#F5C542` (escala IEC −18 dB → −6 dB), línea de pico `#E8EAEE` con caída de 0,2 dB por fotograma. Se alimenta en `Player::onFrameDisplayed()` y se limpia en pausa/reset. Los niveles salen de `AudioPeakMeterScopeWidget::peakLevels()` (extraído, el scope *Audio Peak Meter* lo sigue usando igual). Colores y ancho tematizables (`qproperty-*`).
  - **Barra de progreso (`ScrubBar`, reescrita):** widget de 26 px con pista de 4 px `#2A2E37`, progreso `#FF7A45`, manija circular blanca de 12 px con halo `#FF7A452E` al pasar el ratón, corchetes de entrada/salida arrastrables con banda de selección, marcadores y rango de bucle. Misma API y señales (`seeked`, `paused`, `inChanged`, `outChanged`, `setMarkers`, `setLoopRange`, `onSeek`…) y mismo comportamiento del ratón; el tooltip con el tiempo bajo el cursor se mantiene. Se retiró la regla de ticks/timecodes dibujada sobre la barra (la especificación pide una barra de 4 px). Alineada con el vídeo (excluye la columna del medidor).
  - **Fila de transporte (`QWidget#playerTransport`, `CenteredRowLayout`):**
    - Izquierda: timecode actual `TimeSpinBox#playerPositionSpinner` 15 px Geist Mono + `/` + duración `#858C98`; debajo, entrada / duración seleccionada (11 px). Los anchos se calculan con el formato de tiempo y la duración reales (`Player::updateTimeWidths()`) midiendo con la fuente que pinta el texto (el `QLineEdit` interno del spin box).
    - Centro: Inicio (`go-first`), Fotograma anterior (`go-previous`), **Play/Pausa** `TransportPlayButton#playerPlayButton` (círculo de 44 px `#FF7A45`, glifo `#140A05`, hover `#FF8F61`, pressed `#E66835`, deshabilitado `#262A33`/`#5F6672`; sigue el icono de la acción: play/pausa/stop), Fotograma siguiente (`go-next`) y Final (`go-last`). Centrados bajo el vídeo.
    - Derecha: Bucle (con su menú de rangos) y Volumen (mismo popup con deslizador y silencio).
    - Si la fila no cabe, el bloque de tiempo pasa a una línea propia encima (ningún control se oculta, como las dos filas del Shotcut original); por debajo de 560 px se ocultan la línea entrada/selección y el chip.
  - **Invarianza:** se conservan las 32 acciones del reproductor con sus atajos. Saltar anterior/siguiente (Alt+←/→), Rebobinar (J) y Avance rápido (L) salen de la fila de transporte pero siguen en el menú **Reproductor** (y en el menú principal); Inicio/Final/Fotograma ±1 pasan a la fila y siguen en el menú. Zoom, rejilla, volumen/silencio, bucle y rangos de bucle intactos. Verificado por la suite V6.
  - **Hallazgo de Qt al ejecutar la app real (corrige también la Fase 3):** `QToolBar` calcula los márgenes y el espaciado de su layout desde la hoja de estilos **en su constructor**, antes de `setObjectName()`, y solo los recalcula con `QEvent::StyleChange`. Con la regla genérica `QToolBar { margin: 4px 8px; padding: 4px 8px; border: 1px }` todas las toolbars con nombre quedaban con 13 px de margen (Qt 6.10): el selector de espacios de trabajo se recortaba a 26 px de alto, los botones de la barra lateral quedaban descentrados y las toolbars del reproductor se inflaban. Nuevo `Util::repolish(QWidget *)` (unpolish + polish + `StyleChange`) aplicado a `mainToolBar`, `sidebarToolBar`, las 4 toolbars del reproductor y los botones con nombre de la barra superior (`mainMenuButton`, `jobsButton`, `exportButton`: sus reglas `#id` no se aplicaban, p. ej. el menú hamburguesa mostraba flecha).
  - **Otros arreglos de la barra superior (Fase 3) detectados en la app real:** el logotipo SVG necesita el motor de iconos SVG de Qt; se añade como respaldo el PNG con el mismo diseño (`shotcut-logo-320x320.png`). Con los márgenes corregidos, Deshacer/Rehacer con *Show Text Under Icons* (activado por defecto) recortaban el texto: ahora son `QToolButton#undoButton`/`#redoButton` compactos (padding 2px 8px, 11 px) y el texto cabe en la barra de 52 px.
  - **Iconos nuevos (Lucide, trazo `#9AA1AD`):** `go-first`, `go-previous`, `go-next`, `go-last` y `go-down` (SVG + PNG 32×32, registrados en `icons/resources.qrc`). `scripts/generate_lucide_icons.py` acepta `--only nombre1,nombre2` para generar solo iconos nuevos.
  - **QSS:** nueva sección *3c. GRAFITO VIEWER & TRANSPORT* en `capcut_theme.qss`, replicada en el respaldo de `MainWindow::changeTheme()` (la suite comprueba la sincronización).
  - **Fuentes:** Geist y Geist Mono no se distribuyen con la app; si no están instaladas, `"Geist Mono", monospace` cae en la sans por defecto (Noto Sans en Linux). Los anchos del timecode se miden en tiempo de ejecución, así que el diseño se adapta a la fuente disponible.
  - **Verificación en la app real:** Shotcut compilado (Debug) contra Qt 6.10.2 + MLT 7.36.1 en un chroot de Ubuntu 26.04, instalado y ejecutado bajo Xvfb a 1440×900 con un proyecto demo (barras de color + tono de 440 Hz a −9 dB). Capturas en reposo, reproduciendo, a 1180 px, a 1024 px y con hover sobre la manija. Medido: escenario y letterbox `#08090B`, botón Play centrado exactamente en el centro del vídeo (ambos en x = 724,5), medidor en ≈ −9 dB, fila en dos líneas en ventanas estrechas sin perder controles.
  - **Pruebas:**
    - Nueva suite `tests/test_phase4_viewer_verification.py` (23 tests, Tier 5): V1 cabecera, V2 escenario y medidor, V3 barra de progreso (métricas y API), V4 fila de transporte, `Util::repolish` e iconos, V5 QSS aplicado a **réplicas PySide6 construidas desde los `Q_PROPERTY` de los headers C++** (detecta cualquier `qproperty-*` inexistente o valor mal parseado, con `capcut_theme.qss` y con el respaldo) y colores renderizados, V6 invarianza (32 acciones, menú Reproductor, atajos, zoom/rejilla/volumen/silencio). Mutaciones comprobadas: renombrar un `qproperty` en el QSS hace fallar la suite.
    - `tests/test_phase3_layout_verification.py::test_l1_top_bar_metrics`: la aserción de `ensurePolished()` pasa a `Util::repolish(ui->mainToolBar)` (y exige que vaya antes de `setFixedHeight()`).
    - Resultado `python tests/run_e2e_tests.py --fast`: **670/670 (exit code 0)** en el entorno Windows simulado de siempre (`.agents/TEST_INFRA.md`, `powershell` y QML instalado); en Linux limpio fallan solo los mismos 2 tests dependientes de ese entorno.
    - clang-format-14 sin cambios pendientes en todos los archivos C++ tocados.

- **Fase 5: Línea de Tiempo Multipista — lienzo `#111317`, cabezal de 2 px en acento, regla de 28 px a 60 px/s, cabeceras de 164 px con insignias, alturas por pista y tokens de clips (`src/qml/views/timeline/timeline.qml`, `TrackHead.qml`, `Track.qml`, `Clip.qml`, `Ruler.qml`, `Timeline.js`, `src/models/multitrackmodel.cpp/.h`, `src/qmltypes/qmlapplication.cpp/.h`, `src/qmltypes/timelineitems.cpp`, `src/widgets/docktoolbar.cpp/.h`, `src/docks/timelinedock.cpp`, `src/mainwindow.cpp`, `capcut_theme.qss`, `tests/test_phase5_timeline_verification.py` (nuevo), `tests/run_e2e_tests.py`):** [COMPLETADO — COMPILADO Y EJECUTADO CON Qt 6.10 + MLT 7.36 EN LINUX; PENDIENTE DE RECOMPILAR EL BINARIO DE WINDOWS Y COPIAR EL QML INSTALADO]
  - **Tokens del lienzo (`timeline.qml`):** todos en propiedades de `root` con un interruptor `grafito` (paleta oscura) para que la Fase 7 pueda alternar al tema clásico: `trackBgDark` `#111317` (lienzo y separaciones), carriles `#15171C`, `selectedTrackColor` `#1D2027` (carril de la pista actual), cabeceras `#1B1E24` / hover `#262A33` / actual o seleccionada `#22252D`, divisores `#1F2229`, textos `#C9CED6` / `#858C98` / `#5F6672`, zonas de soltar `#343944`, `accentColor` = color del cabezal. Con temas claros se usan los colores de la paleta, como antes.
  - **Alturas por pista (`Timeline.js::trackHeight(isAudio, isMain)`):** V1 (pista de vídeo principal) 58 px, otras de vídeo 44 px, A1 (audio principal) 52 px, otras de audio 40 px con la altura por defecto (50); *Make Tracks Taller/Shorter* (Ctrl++ / Ctrl+−), Mayús+rueda y *Reset Track Height* las escalan juntas (antes todas medían `trackHeight × 2` = 100 px). Cabeceras, carriles y pistas usan la misma función y la misma separación de 4 px (`trackSpacing`), así que siguen alineadas; mover clips entre pistas, la selección por rectángulo y soltar desde fuera ya calculaban con la `y`/altura de cada pista.
  - **Cabeceras (`TrackHead.qml`, 164 px por defecto en `MultitrackModel::trackHeaderWidth()`, antes 165; el divisor sigue permitiendo 150–500 px):** insignia `V2`/`V1`/`A1`/`A2` coloreada como los clips (vídeo `#24346B`/`#4D6BE0`, audio `#0F3B35`/`#2BB596`, borde de acento en la pista actual, texto atenuado si está oculta o silenciada), numerada con la nueva propiedad `MultitrackModel::videoTrackCount` (se notifica al añadir, quitar o recargar pistas). El nombre editable se muestra junto a la insignia; con el nombre por defecto (igual a la insignia) se muestra el tipo, *Video* / *Audio*. Botones alineados a la derecha en el mismo orden en todas las pistas (filtros, ocultar, nivel, bloqueo, volumen): una línea en pistas bajas, dos líneas desde 44 px y medidor + volumen en línea desde 80 px (por pista). Se conservan todos los controles y llamadas: bloqueo, silencio/volumen (popup), ocultar, Alt+clic sobre otras pistas, filtros, renombrar, arrastrar para reordenar.
  - **Cabezal:** línea de 2 px (ya lo era) en el color de acento: `QmlApplication::playheadColor()` devuelve el `Highlight` de la paleta con temas oscuros (Grafito: `#FF7A45`; seguirá al acento de la Fase 7) y el rojo clásico con temas claros. `TimelinePlayhead` dibuja una cabeza con esquinas redondeadas y punta (12 × 16 px); con proporciones de triángulo (Keyframes, 16 × 8) sigue siendo el triángulo de antes.
  - **Regla (`Ruler.qml`, 28 px):** fondo `#15171C`, etiquetas Geist Mono 10 px `#858C98` en el intervalo redondo más corto con ≥ 90 px (1, 2, 5, 10, 15, 30 s, 1 min…) y marcas menores. Las líneas de tiempo nuevas empiezan a 60 px por segundo (`MultitrackModel::scaleFactor()` por defecto = 60 / fps); el zoom guardado en cada proyecto no cambia.
  - **Clips (`Clip.qml`):** radio 6 px; vídeo `#24346B` / borde `#4D6BE0` / texto `#EEF1FF` / subtexto `#B7C2F0`; imagen o superposición (`qimage`, `pixbuf`, `color`, `qtext`, `kdenlivetitle`, `glaxnimate`) `#34275A` / `#8E6FE0` / `#EEE8FF` / `#C9B8FF`; audio `#0F3B35` / `#2BB596` / `#E6FFF8` con onda `#3DD6B0` al 85 %; transiciones con la X en el color de la pista y ajustes en ámbar. Texto claro sin las cajas grises; hover: borde +15 % de brillo. **Seleccionado:** borde interno de 1 px de acento (gris claro si el clip pertenece a un grupo, como antes se distinguía en blanco) más un anillo exterior de 1 px (capa nueva en `timeline.qml` sobre `timeline.selection`, oculta al arrastrar). Rectángulo de selección en acento.
  - **Pista vacía:** área punteada `#343944` (radio 6) con *Drag audio here* / *Drag video here* (`Track.qml::isEmpty`: sin clips, solo huecos). Es solo visual; soltar sigue funcionando igual.
  - **Barra de herramientas (44 px):** `DockToolBar` pinta la del timeline con la hoja de estilos (`DockToolBar#timelineToolbar`: `#15171C`, divisor inferior y separadores `#1F2229`) cuando el tema es oscuro. Grupos: Menú | Cortar, Copiar, Pegar | Generar, Añadir al final, Borrar y cerrar hueco, Levantar, Sobrescribir, Dividir | Marcador, anterior, siguiente | Imán, Arrastre con vista previa, Ripple, Ripple en todas las pistas, Ripple de marcadores | (espacio) Grabar voz en off | Zoom −, deslizador, Zoom +, Ajustar. Ninguna acción eliminada; en ventanas estrechas las últimas se ocultan primero, y el zoom sigue en el menú del timeline, Ctrl+rueda y atajos.
  - **Detalle del layout en la app real (Fase 3):** con la ventana creada a 1440×900 el estado por defecto se restaura exacto (viewer 748 × 500, timeline 324 px, las 4 pistas visibles). Si la app arranca más pequeña (p. ej. el primer arranque a 1270 × 688) y luego se maximiza, Qt da todo el alto extra al visor y el timeline se queda en ~240 px; basta con arrastrar el separador o volver a elegir el espacio de trabajo tras maximizar.
  - **Pruebas:** nueva suite `tests/test_phase5_timeline_verification.py` (15 tests, Tier 5). Ejecuta el código real en un motor JavaScript (`QJSEngine`): `Timeline.js::trackHeight` (44/58/52/40 y su escalado), el cálculo de intervalos de `Ruler.qml` y la expresión de las insignias (V2, V1, A1, A2). Además tokens, anillo de selección, orden de la barra, QSS + respaldo, invarianza de las acciones de la barra, de los comandos de las cabeceras y de la altura de pistas, y sintaxis QML. Mutación comprobada: cambiar la altura de V1 hace fallar la suite. `python tests/run_e2e_tests.py --fast`: **685/685 (exit code 0)** en el entorno Windows simulado; en Linux limpio solo fallan los mismos 2 tests de entorno. clang-format-14 limpio.
  - **Verificación en la app real:** Qt 6.10.2 + MLT 7.36.1 bajo Xvfb a 1440×900 con un proyecto de 4 pistas (V2 título, V1 vídeo + color, A1 tono, A2 vacía): insignias y alturas correctas, clips por tipo, regla cada 2 s a 60 px/s, cabezal naranja, anillo de selección, pista vacía punteada; mover `Toma_02` de V1 a V2 arrastrando, bloquear A1 y Ctrl++ funcionan. El único aviso de QML (`scrubTimer`, `parent.skim`) ya existía antes.


- **Fase 6: Inspector y Panel de Medios — cuadrícula de 2 columnas 16:9, cabecera con buscador e Importar, zona de soltar, pestañas segmentadas/subrayadas e Inspector con TRANSFORMAR y FILTROS (`src/docks/playlistdock.cpp/.h`, `src/widgets/playlisticonview.cpp/.h`, `src/models/playlistmodel.cpp/.h`, `src/widgets/inspectorwidget.cpp/.h` (nuevo), `src/widgets/toggleswitch.cpp/.h` (nuevo), `src/widgets/docktoolbar.cpp/.h`, `src/mainwindow.cpp/.h`, `src/player.cpp`, `src/qml/views/filter/AttachedFilters.qml`, `src/defaultlayouts.h`, `src/CMakeLists.txt`, `capcut_theme.qss`, `scripts/generate_grafito_layout.py`, `scripts/generate_lucide_icons.py`, `icons/dark/32x32/{edit-find,upload}.{svg,png}`, `icons/resources.qrc`, `tests/test_phase6_media_inspector_verification.py` (nuevo), `tests/test_phase3_layout_verification.py`, `tests/run_e2e_tests.py`):** [COMPLETADO — COMPILADO Y EJECUTADO CON Qt 6.10 + MLT 7.36 EN LINUX; PENDIENTE DE RECOMPILAR EL BINARIO DE WINDOWS Y COPIAR EL QML INSTALADO]
  - **Panel Medios (`PlaylistDock`):**
    - Cabecera `QWidget#mediaHeader` fuera del `stackedWidget` (visible también con la playlist vacía): el mismo `m_searchField` (`QLineEdit#mediaSearchField`, `#0F1115`, lupa Lucide `edit-find`, mismo filtrado `m_proxyModel->setFilterFixedString()` y mismo tooltip) y el botón secundario `QPushButton#mediaImportButton` *+ Import* (→ `onAddFilesActionTriggered()`, igual que *Add Files*).
    - Conmutador segmentado: la barra de pestañas de la columna Medios (*Playlist | Files | Recent*) con estilo de control segmentado (ver pestañas más abajo).
    - Cuadrícula: la vista *Icons* (modo por defecto) pasa a `PlaylistIconView::setCardMode(true)`: columnas = ancho / 128 px (2 en el panel de 300 px, más si se ensancha), tarjetas `#1D2027` / borde `#22252D` / radio 8, hover `#262A33` / `#343944`, seleccionada con borde de acento + anillo al 18 %, foco con anillo de 2 px; miniatura 16:9 recortada a la tarjeta (nuevo rol `PlaylistModel::FIELD_CARD_THUMBNAIL` con la miniatura de entrada a 160 × 90 en vez de la de 80 × 45; marca del clip abierto en el reproductor), chip de duración abajo a la derecha (`00:06`, Geist Mono), chip de proxy, nombre y tipo (*Video / Image / Audio / Other*). Audio: glifo de onda `#3DD6B0`. Solo con paleta oscura (en temas claros, la vista clásica). Arrastrar para reordenar, selección, doble clic y menú contextual sin cambios.
    - Zona de soltar inferior `QFrame#mediaDropZone` (borde punteado `#343944`, radio 10): *Drag files here* / *Video, audio or images*; clic, Intro o Espacio → importar; soltar archivos → `onDropped(mime, -1)` como la tarjeta de la Fase 1 (que sigue siendo el estado vacío). A su derecha va el contador de elementos (`m_label`, *N item(s)*), que ya no cabía en la barra.
    - Barras planas: `DockToolBar#playlistControlsToolbar` (compacta, 15 px, divisor superior `#1F2229`) y `DockToolBar#playlistBinToolbar` con `Util::repolish()` (antes los márgenes de la regla genérica encogían sus iconos a puntos). `DockToolBar::isGrafitoFlat()` evita el degradado en ellas. Los chips de tipo (Video, Audio, Image, Other) caben en 300 px (padding 6 px y espaciador sin mínimo). Se conservan todos los controles.
  - **Pestañas de las columnas:** `MainWindow::updateDockTabBars()` etiqueta las barras de pestañas de los docks (no tienen nombre) con la propiedad `grafitoTabs` según la columna de sus docks (`tabData()` guarda el puntero del dock; alternativa por geometría): izquierda `segmented` (contenedor `#0F1115` radio 10, pastilla activa `#262A33`), derecha `underline` (texto `#9AA1AD`, activa `#E8EAEE` con línea inferior de 2 px `#FF7A45`). Se reetiquetan al crear barras (`childEvent`), al mover docks, al cambiar de pestaña y al cambiar de espacio de trabajo.
  - **Inspector (antes Propiedades):** `m_propertiesDock` se titula *Inspector* (mismo `objectName` `propertiesDock`, mismo atajo Ctrl+2) y su widget es `InspectorWidget` (subclase de `QScrollArea`) en lugar de la `QScrollArea` desnuda; `loadProducerWidget()`/`hideProducer()` usan `setProducerWidget()` (misma semántica: borra el anterior) y desaparecen los casts `(QScrollArea *) m_propertiesDock->widget()`.
    - Orden de pestañas: *Inspector | Jobs | History | Filters* (+ Export oculto). `scripts/generate_grafito_layout.py` regenera los estados (Editing, Logging y Player cambian; Effects/Color/Audio siguen con Filtros al frente) y `kDockLayoutVersion` = 3 aplica una vez el nuevo orden a los layouts guardados.
    - Cabecera: miniatura 64 × 36 (misma caché que las miniaturas del timeline, `ThumbnailProvider` en un hilo con `QtConcurrent`), nombre (`Util::producerTitle`, elidido) y metadatos *Video · 320×180 · 00:06* (tipo, resolución, duración). Pistas, salida y transiciones con su tipo.
    - **TRANSFORMAR** (clips de vídeo, imagen o generador; no audio, pistas, salida ni transiciones): Posición X/Y (desplazamiento del centro en píxeles, `QSpinBox` sin flechas que aplica con Intro), Escala 1–400 % (campo hasta 1000 %), Rotación −180–180° (campo ±360°) y Opacidad 0–100 %, cada slider con su campo numérico. Edita el filtro *Size, Position & Rotate* (`affineSizePosition`: `transition.rect`, `transition.fix_rotate_x` y `_shotcut:middleValue`/`_shotcut:rotationMiddleValue` que usa su interfaz) y *Opacity* (`brightnessOpacity`: `alpha` y `opacity`) **a través del filtro actual del `FilterController`**: los cambios son deshacibles (se agrupan al arrastrar) y el panel Filtros muestra lo mismo. Si el clip no tiene el filtro, el primer cambio lo añade (*Add … filter*, deshacible) con los valores por defecto de su interfaz. Con fotogramas clave (valores con `=` o animación de entrada/salida) los controles quedan de solo lectura con un aviso. El rectángulo se centra con tamaños de la misma paridad que el marco, así que escalar nunca desplaza la posición.
    - **FILTROS · N:** filas `#1D2027` (hover `#262A33`, pulsada `#1F2229`, radio 6) con icono del filtro, nombre y `ToggleSwitch` (32 × 18; `#2A2E37` / `#343944` / `#262A33`, acento de la paleta activo, deshabilitado `#1F2229` / `#5F6672`). Interruptor → `AttachedFiltersModel::setData(CheckStateRole)` (mismo comando deshacible que la casilla de Filtros); clic → filtro actual (borde izquierdo de 2 px de acento); doble clic o Intro → abre Filtros en ese filtro. *+ Add filter* punteado → `filtersAddFilterAction` (abre Filtros y su menú). Los *links* (filtros de tiempo) no tienen interruptor, como en Filtros.
    - Propiedades: el widget del clip/pista/salida de siempre, bajo la etiqueta PROPERTIES. Las secciones se ajustan al ancho visible aunque ese widget sea más ancho (sigue desplazándose en horizontal como antes).
    - **Reactividad (riesgo del plan):** se actualiza (agrupado en un temporizador de 0 ms) con `modelReset`/filas/`dataChanged` del modelo de filtros, `trackTitleChanged`, `currentFilterChanged`, `filterChanged`, `undoOrRedo` y `QUndoStack::indexChanged`; los controles que el usuario está usando no se sobrescriben.
  - **Arreglos colaterales detectados en la app real:** `AttachedFilters.qml::updateMobility()` fallaba (`itemAtIndex()` nulo) al seleccionar un filtro con el panel Filtros aún sin mostrar; ahora lo tolera y se recalcula al cambiar de alto. En `Player`, el mensaje de estado tiene política `Ignored`: un mensaje largo (p. ej. el de Size, Position & Rotate) ya no ensancha la columna del visor ni estrecha la de Medios.
  - **Iconos nuevos (Lucide):** `edit-find` (buscador) y `upload` (zona de soltar), SVG + PNG en `icons/dark/32x32` y `icons/resources.qrc`.
  - **QSS:** nueva sección *3e. GRAFITO MEDIA & INSPECTOR* en `capcut_theme.qss`, replicada regla a regla en el respaldo de `MainWindow::changeTheme()` (la suite lo comprueba).
  - **Pruebas:** nueva suite `tests/test_phase6_media_inspector_verification.py` (30 tests, Tier 5): cabecera y búsqueda, cuadrícula (cálculo de columnas y 16:9 con las constantes del C++), chips de duración, rol de miniatura, zona de soltar, barras e invarianza de controles; `tabData()` = dock en `QMainWindow` y estilos de pestañas renderizados en la réplica del layout (`#0F1115`, `#262A33`, subrayado `#FF7A45`); orden de pestañas; Inspector (casts eliminados, widgets de propiedades conservados, ediciones deshacibles, valores por defecto, geometría sin deriva, fotogramas clave de solo lectura, filas, interruptor, reactividad); `updateMobility()` ejecutado en `QJSEngine` con delegados nulos; QSS, respaldo y parseo sin avisos. `tests/test_phase3_layout_verification.py` actualizado al nuevo orden de pestañas. Mutaciones comprobadas: revertir `AttachedFilters.qml` o cambiar el color del subrayado hacen fallar la suite. `python tests/run_e2e_tests.py --fast`: **715/715 (exit code 0)** en el entorno Windows simulado; en Linux limpio solo fallan los mismos 2 tests de entorno. clang-format-14 limpio.
  - **Verificación en la app real:** Qt 6.10.2 + MLT 7.36.1 bajo Xvfb a 1440×900 con dos vídeos, una imagen, un audio y un color en la playlist y un clip con Brillo y Desenfoque (desactivado): cuadrícula 2 × N con miniaturas y duraciones, búsqueda *toma* → 2 tarjetas; seleccionar el clip → cabecera + TRANSFORMAR + FILTROS · 2; arrastrar Escala → añade *Size, Position & Rotate* (FILTROS · 3) con la posición en 0/0; interruptor de Desenfoque; Deshacer ×3 vuelve al estado inicial; doble clic en Brillo → pestaña Filtros en Brillo; seleccionar otro clip → el Inspector cambia al instante.

- **Mantenimiento tras la Fase 6 — pruebas de color independientes de la escala de pantalla (`tests/test_phase3_layout_verification.py`, `tests/test_phase4_viewer_verification.py`, `tests/test_phase6_media_inspector_verification.py`):** [COMPLETADO]
  - En el Windows de Fox (escala de pantalla al 125 %) fallaba `test_l7_rendered_top_bar_and_sidebar_colors` (`'#0B0C0F' != '#FF7A45'` en el botón Exportar). La app estaba bien: `QWidget.grab()` devuelve una imagen escalada por el monitor (125 % → 1,25 veces más grande) y las pruebas leían los píxeles con coordenadas del widget, así que caían fuera del botón. Con escala ≠ 100 % también fallaban `test_v5_rendered_stage_header_and_chip` (Fase 4) y `test_t1_rendered_segmented_and_underline_tabs` (Fase 6).
  - Las tres pruebas usan ahora `render_1x(widget)`, que pinta el widget en una `QImage` con `devicePixelRatio` 1 (`widget.render()`), de modo que coordenadas de widget y de imagen coinciden con cualquier escala. Comprobado con `QT_SCALE_FACTOR` 1, 1,25, 1,5, 1,75 y 2: las 102 pruebas de las Fases 2–6 pasan, y cambiar el color de Exportar o del subrayado sigue haciéndolas fallar. `--fast`: **715/715 (exit code 0)** a escala 100 % y 125 %.

- **Fase 7: Ajustes, Acentos Dinámicos y Retrocompatibilidad — selector de acento con cambio en vivo y tema *Classic Fusion Dark* (`src/settings.cpp/.h`, `src/util.cpp/.h`, `src/mainwindow.cpp/.h/.ui`, `src/qmltypes/qmlapplication.cpp/.h`, `src/qmltypes/timelineitems.cpp`, `src/qml/views/timeline/timeline.qml`, `Track.qml`, `src/docks/timelinedock.cpp`, `src/docks/playlistdock.cpp`, `src/docks/filesdock.cpp`, `src/widgets/docktoolbar.cpp`, `src/widgets/playlisticonview.cpp`, `src/widgets/inspectorwidget.cpp`, `src/widgets/timespinbox.cpp/.h`, `src/player.cpp`, `tests/test_phase7_accent_theme_verification.py` (nuevo), `tests/test_phase4_viewer_verification.py`, `tests/test_phase5_timeline_verification.py`, `tests/test_phase6_media_inspector_verification.py`, `tests/run_e2e_tests.py`):** [COMPLETADO — COMPILADO Y EJECUTADO CON Qt 6.10 + MLT 7.36 EN LINUX]
  - **Punto de partida:** la rama `fase-7-acentos` (commit `c630988`) tenía la idea base (clave `accentColor`, reemplazo de `#FF7A45` en el QSS, acción de tema clásico) pero no compilaba (paréntesis de más al cerrar el QSS de respaldo en `changeTheme()`), no tenía pruebas ni documentación, el cambio de acento reconstruía todo el tema, el tema clásico no era el de Shotcut y varios tonos (hover, pressed, rgba, hojas de estilo propias de widgets) quedaban en naranja. Se terminó sobre esa rama.
  - **Ajustes (`ShotcutSettings`):** `accentColor()` devuelve siempre `#RRGGBB` en mayúsculas; un valor roto en el registro (`HKCU\Software\Meltytech\Shotcut\accentColor`) o en el `.conf` vuelve a `#FF7A45` (riesgo del plan). `setAccentColor()` valida, guarda y emite la señal nueva `accentColorChanged()` solo si cambia. `isGrafito()`/`setGrafito()` (no persistente) lo fija `changeTheme()`: es **el único interruptor Grafito** y sustituye a las comprobaciones de la luminosidad de la paleta en `DockToolBar` (barra del timeline y barras planas), `PlaylistIconView` (tarjetas), `InspectorFilterRow`, el escenario del `Player` y `QmlApplication::grafito` (QML).
  - **Sustitución del acento (`Util::accentStyleSheet()`):** una sola pasada con `#(FF7A45|FF8F61|FF9366|E66835|E0622F|D96232)` y `rgba(255, 122, 69, a)`: el principal pasa a ser el acento y cada tono (hover, pressed, enlace visitado) conserva su diferencia de luminosidad y saturación respecto al naranja, con el tono (hue) del acento; el alfa de `rgba` se mantiene. Con el naranja devuelve la hoja sin tocar. `Util::followAccentColor(widget)` guarda la hoja original del widget y la vuelve a aplicar con el acento cada vez que cambia (barras de tipos de Medios y Archivos, zona de soltar de Medios); `DockToolBar::updateStyle()` la usa y se reaplica con `accentColorChanged`.
  - **Tema (`MainWindow::changeTheme()`):** la rama Grafito usa dos funciones nuevas, `setGrafitoPalette()` (paleta Grafito con `Highlight`/`Link` = acento) y `grafitoStyleSheet()` (`capcut_theme.qss` o la copia interna, ahora `qss = QStringLiteral(...)` cerrada antes de `// clang-format on`, con el acento aplicado). Rama nueva `classic-dark`: la paleta oscura original de Shotcut (`#323232`, resaltado `#175C76`) con sus pestañas clásicas, sin QSS Grafito ni acento.
  - **Menú *Settings > Theme*:** *System, System Fusion, Grafito Modern* (antes *Fusion Dark*, mismo `actionFusionDark` y clave `dark`)*, Classic Fusion Dark* (nuevo `actionClassicFusionDark`, clave `classic-dark`)*, Fusion Light* — cambiar de tema sigue pidiendo reiniciar, como siempre — y, tras un separador, el submenú **Accent Color** (`menuAccentColor`) con *Grafito Orange, Electric Blue, Golden Amber, Neon Lavender*, cada uno con una muestra de color redonda (la activa con un anillo). Solo está habilitado con Grafito. Elegir un acento llama a `Settings.setAccentColor()` y `MainWindow::onAccentColorChanged()` vuelve a aplicar paleta y QSS **al instante, sin reiniciar**.
  - **QML y cabezal:** `QmlApplication::playheadColor` notifica `accentColorChanged` (conectada a la de los ajustes) y devuelve el acento con Grafito y el rojo clásico con los temas clásicos; `timeline.qml` sigue usando `accentColor: application.playheadColor` (se descartó la propiedad duplicada `application.accentColor`). `TimelinePlayhead` se repinta al cambiar el acento. Keyframes y subtítulos ya usaban `application.playheadColor`.
  - **Arreglos colaterales detectados en la app real:** (1) al reaplicar el QSS, el timeline se recarga (`TimelineDock::event` con `PaletteChange`/`StyleChange`, comportamiento original) y la vista nueva leía una selección vacía porque aún no había objeto raíz: el clip seguía seleccionado pero sin resaltar. `TimelineDock::load(true)` emite ahora `selectionChanged()` y el anillo de selección depende de contadores de elementos creados (`tracksEpoch`, `clipsEpoch`) además de los recuentos. (2) El timecode del visor (`TimeSpinBox`) fijaba su ancho una sola vez con la fuente inicial y, al reaplicar el QSS (Geist Mono / monospace 15 px), se recortaba: ahora recalcula el ancho en cada `FontChange`.
  - **Pruebas:** nueva suite `tests/test_phase7_accent_theme_verification.py` (20 tests, Tier 5): los 4 preajustes en el menú y el naranja por defecto; validación con el patrón real del C++ (valores rotos → naranja) y señal; **cobertura de la sustitución** (todo color anaranjado de `capcut_theme.qss`, `mainwindow.cpp`, `docktoolbar.cpp`, `playlistdock.cpp/.ui` y `filesdock.cpp` está en el patrón, y con otro acento no queda ningún naranja); el naranja deja la hoja igual; `rgba` conserva el alfa; los tonos mantienen el hue del acento (hover más claro, pressed más oscuro); **renderizado**: una ventana con el QSS real cambia Exportar y una hoja propia al azul, ámbar, lavanda y de vuelta al naranja sin recrear widgets; cambio en vivo sin reinicio; widgets y QML que siguen el acento; interruptor Grafito único; acciones de tema (orden, reinicio) y tema clásico original; selección tras recargar y ancho del timecode; sintaxis QML. Actualizadas: Fase 4 (fin del bloque de respaldo en `// clang-format on`), Fase 5 (cabezal) y Fase 6 (tarjetas con `Settings.isGrafito()`). Mutaciones comprobadas: quitar `E0622F|D96232` del patrón o `followAccentColor(ui->dropZoneCard)` hace fallar la suite. `python tests/run_e2e_tests.py --fast`: **735/735 (exit code 0)** a escala 100 % y 125 % en el entorno Windows simulado. clang-format-14 limpio.
  - **Verificación en la app real:** Qt 6.10.2 + MLT 7.36.1 bajo Xvfb a 1440×900 con el proyecto de la Fase 6: *Ajustes > Tema > Accent Color > Electric Blue* cambia al instante Exportar, logo, barra lateral, Play, cabezal, sliders, interruptores, chip de vista, imán del timeline, anillo del clip seleccionado y zona de soltar; después ámbar, lavanda y de vuelta al naranja (idéntico al arranque salvo el timecode, que pasa a la fuente mono del diseño). Reiniciar con `accentColor=#F5B83D` arranca en ámbar; `accentColor=banana` arranca en naranja. Con *Classic Fusion Dark* la app se ve como Shotcut antes del rediseño (gris, resaltado azul petróleo, cabezal rojo, lista clásica) y el submenú de acento aparece deshabilitado.

- **Compilación de Windows desde este repositorio (`.github/workflows/build-windows-shotcut-ai.yml`, `scripts/bundle-windows-msys2.sh`):** [COMPLETADO — EN VERDE; DESDE EL RUN 36361788945 CARGA TODOS LOS MÓDULOS DE MLT E INCLUYE LOS PLUGINS LADSPA]
  - **Por qué:** `build-windows.yml` (el oficial) solo se ejecuta si el dueño del repositorio es `mltframework` y además clona y compila el Shotcut **oficial** (`REPOLOCS` de `scripts/build-shotcut-msys2.sh`), no este fork; quitarle la condición no daría el .exe de Shotcut AI.
  - **Cómo:** en `windows-latest` con MSYS2 UCRT64 se instalan los paquetes precompilados de Qt 6, MLT 7.40, FFmpeg, FFTW, frei0r y las bibliotecas de los módulos de MLT (sin compilar FFmpeg/MLT desde cero), se compila este repositorio con `-DWINDOWS_DEPLOY=OFF` (define `NODEPLOY`: Shotcut y MLT buscan sus datos en `bin/..`) y `scripts/bundle-windows-msys2.sh` arma una carpeta portátil con la misma estructura que el prefijo de MSYS2: `bin/` (`shotcut.exe`, `melt.exe`, `ffmpeg.exe`, `ffprobe.exe`, `capcut_theme.qss`, `qt.conf` y todas las DLL, halladas con `ldd`), `lib/mlt`, `lib/frei0r-1`, `lib/ladspa` (plugins de audio SWH compilados en el workflow desde `ddennedy/ladspa-swh`, rama `shotcut`, como el build oficial), `share/mlt`, `share/qt6/{plugins,qml,translations}`, `share/shotcut` y `etc/fonts`, más `Shotcut AI.bat`. El workflow ejecuta el `melt` empaquetado sin MSYS2 en el `PATH` y **falla si algún módulo de MLT no carga** (`failed to dlopen`, casi siempre una DLL que falta); además avisa (*warning*) con los servicios de MLT que usan los filtros de Shotcut (`src/qml/filters`) y faltan en el build. Después arranca `shotcut.exe` 60 s, comprueba el servidor de IA (`tests/live_mcp_smoke.py`) y guarda una captura (artefacto `smoke-test`, con `melt-*.txt` y `*-services.txt`; el log del paso muestra además las últimas líneas de `shotcut-log.txt`).
  - **Primera ejecución (run 36354837302, ~11 min):** MSYS2 con Qt 6 y MLT 7.40, compilación Release sin errores, 4808 archivos empaquetados, `melt -query producers` correcto sin MSYS2 en el `PATH` y `shotcut.exe` abierto a los 60 s.
  - **Módulos de MLT (corregido en el run 36361788945):** hasta entonces `plus`, `resample`, `rnnoise`, `rtaudio`, `rubberband` y `sox` no cargaban en el zip ("failed to dlopen"): sus bibliotecas (libebur128, libsamplerate, rnnoise, rtaudio, rubberband, sox) son dependencias *opcionales* del paquete `mingw-w64-ucrt-x86_64-mlt` y no se instalaban, así que Shotcut ocultaba sus filtros (Size, Position & Rotate, Text: Simple, Sepia, Loudness, Pitch, Noise Reduction…) y tampoco había filtros LADSPA (Compressor, Limiter, Reverb, Delay, Equalizer…). Ahora el workflow instala esas bibliotecas y compila los plugins LADSPA: 0 módulos sin cargar, **107 filtros de vídeo y 33 de audio** en `list_filters` (antes 91 de vídeo; referencia Linux del chroot: 108 y 16).
  - **Cuándo:** en cada push a `master`, `claude/**` o `fase-*` (salvo cambios solo de `.md` o `tests/`) y a mano desde *Actions > Build Windows (Shotcut AI) > Run workflow* (una vez fusionado en `master`).
  - **Descarga:** página de la ejecución en *Actions* → sección *Artifacts* → `Shotcut-AI-windows-x64` (zip). Descomprimir y abrir `Shotcut AI.bat` o `bin\shotcut.exe`. Es una compilación Release sin firmar: Windows SmartScreen puede pedir *Más información > Ejecutar de todas formas*.
  - **Diferencias con el instalador oficial:** usa las versiones de MSYS2 (MLT, FFmpeg, Qt) en lugar de las que compila Meltytech. Faltan los filtros que dependen de complementos que el oficial compila aparte y el paquete de MLT de MSYS2 no trae (el *warning* del paso *Check MLT in the bundle* los lista): efectos GPU (movit, 13 filtros, solo en modo GPU), *Motion Tracker* (OpenCV), *Ambisonic Encoder/Decoder* (libspatialaudio), los 9 filtros 360° (bigsh0t), *NTSC* (ntsc-rs, OpenFX) y *Valhalla Supermassive* (VST2 de terceros); tampoco whisper.cpp (voz a texto) ni vmaf. Las traducciones de Shotcut no se empaquetan (interfaz en inglés).

- **Fase 8: Sistema de IA en vivo (MCP) — servidor MCP dentro de la app, puente stdio, 33 herramientas y WebSocket que ahora ejecuta (`src/ai/mcpprotocol.cpp/.h`, `src/ai/aitools.cpp/.h` (nuevos), `src/aiagentserver.cpp/.h`, `src/mainwindow.cpp/.h`, `src/settings.cpp/.h`, `src/docks/timelinedock.cpp/.h`, `src/docks/playlistdock.cpp/.h`, `src/CMakeLists.txt`, `scripts/shotcut_mcp_bridge.py` (nuevo), `docs/ai-mcp.md` (nuevo), `tests/test_mcp_protocol.cpp`, `tests/test_phase8_ai_mcp_verification.py`, `tests/live_mcp_smoke.py` (nuevos), `tests/CMakeLists.txt`, `tests/run_e2e_tests.py`, `.github/workflows/check-linux-build.yml`, `.github/workflows/build-windows-shotcut-ai.yml`, `plan.md`):** [COMPLETADO — COMPILADO Y EJECUTADO CON Qt 6.10 + MLT 7.36 EN LINUX]
  - **Punto de partida:** `AIAgentServer` escuchaba en `0.0.0.0:9999`, respondía `"success"` a cualquier comando (incluso inventados) y no ejecutaba nada (`play`/`pause` comentados con un `TODO`); no había servidor MCP. Prueba en vivo: 5 comandos, 0 píxeles cambiados.
  - **Protocolo (`src/ai/mcpprotocol.*`, solo Qt Core):** JSON-RPC 2.0 con `initialize` (negocia 2025-11-25, 2025-06-18, 2025-03-26 y 2024-11-05), `ping`, `tools/list`, `tools/call` (herramienta desconocida = error -32602; argumentos inválidos = resultado `isError` con un mensaje que la IA puede corregir), notificaciones = HTTP 202, lotes, listas vacías para `resources/prompts`. Validador de argumentos (tipos, obligatorios, `enum`, mínimos/máximos, `additionalProperties: false`). Piezas HTTP (lectura con `Content-Length` o `chunked`, `Expect: 100-continue`, límite de 8 MB), reglas de `Origin`/`Host` locales y la configuración de los 4 clientes (`Mcp::clientConfiguration`).
  - **Transporte (`AIAgentServer`):** `QTcpServer` en `127.0.0.1` y `::1` (y rechaza pares que no sean de loopback); mira las cabeceras con `peek()`: si piden WebSocket, pasa la conexión sin leer a `QWebSocketServer::handleConnection()`; si es HTTP, `POST /mcp` → MCP, `GET` → 405, otra ruta → 404, `Content-Type` que no sea JSON → 415, `Origin`/`Host` externos → 403 (también para el WebSocket y en `originAuthenticationRequired`). Una petición por conexión y 15 s de espera máxima. El WebSocket acepta JSON-RPC o `{"command": ...}` (`open` → `open_media`, `stop` → `pause`) y responde errores reales con la lista de comandos.
  - **Herramientas (`src/ai/aitools.*`, 33):** estado (`get_state`, `get_timeline`, `get_playlist`, `get_frame`, `list_actions`, `list_filters`, `get_clip_filters`), reproducción (`play`, `pause`, `seek`, `step`), `undo`/`redo`, `run_action` (las ~470 acciones con nombre; bloquea salir, reiniciar, temas e idioma), proyecto y medios (`open_media`, `add_to_playlist`, `open_project` con `discard_changes`, `save_project` sin sobrescribir otro archivo salvo `overwrite`), línea de tiempo (`append_clip`, `insert_clip`, `overwrite_clip`, `split_clip`, `remove_clip`, `move_clip`, `trim_clip`, `set_fade`, `add_track`, `set_track`, `select_clips`) y filtros (`add_filter`, `set_filter_param`, `set_filter_enabled`, `remove_filter`). Usan el mismo código que la interfaz (`TimelineDock`, `PlaylistDock`, `FilterController`, `QmlFilter` con `startUndoParameterCommand()`/`endUndoCommand()` como el Inspector, `MLT.setupNewProducer()` como el panel Medios). Tiempos en segundos o timecode; pistas por índice o código (`V1`, `A1`); clips por índice o `uuid`.
  - **Deshacer y visibilidad:** cada llamada que edita es **una macro** `AI: …` en la pila de deshacer (las vacías se eliminan con `setObsolete()`), el visor muestra *AI: …* 3 s, y un indicador de ocupado rechaza llamadas mientras otra espera (por ejemplo, un diálogo). `get_frame` usa la imagen del visor (`VideoWidget::image()`) o, para otra posición, una copia del proyecto (XML), sin mover el cabezal. `move_clip` entrega al momento la llamada en cola de `moveClip()` (`sendPostedEvents`) para que el comando quede dentro del paso.
  - **API nuevas:** `TimelineDock::flushSelection()` (emite la selección ya, también si no cambió), `TimelineDock::appendXml()` (añadir un XML al final creando las primeras pistas como `append()`), `PlaylistDock::appendFiles()` (añadir archivos sin diálogo, como soltarlos).
  - **Ajustes:** submenú *Settings > AI Agent (MCP)* (antes de *App Data Directory*): *Enable AI Agent Server*, estado (*Listening on …*, *Not running: …*, *Starts after a restart*) y *Copy MCP Configuration* (Claude Code, Claude Desktop, OpenCode, Antigravity) con la ruta real del puente.
  - **Puente (`scripts/shotcut_mcp_bridge.py`):** stdio ↔ HTTP solo con la biblioteca estándar; responde `initialize`/`ping` si la app está cerrada, lista 0 herramientas y envía `notifications/tools/list_changed` cuando se abre; reabre la sesión tras un 404; admite respuestas SSE. Se instala en `share/shotcut/mcp` (Windows, Linux y macOS) y va en el zip de Windows.
  - **Pruebas:** `tests/test_mcp_protocol.cpp` (34 comprobaciones QtTest; el CI de Linux ahora compila con `-DSHOTCUT_BUILD_TESTS=ON` y ejecuta `ctest`), `tests/test_phase8_ai_mcp_verification.py` (19 tests, Tier 5: seguridad, un puerto, protocolo probado, 33 herramientas con esquemas JSON válidos y cerrados, anotaciones, pasos de deshacer, documentación sincronizada, reutilización del código de la interfaz, acciones bloqueadas, WebSocket, menú y ajustes, y el puente de extremo a extremo contra un Shotcut AI simulado: reenvío, app cerrada → abierta, sesión nueva tras 404, SSE, proceso stdio real; instalación). Mutaciones comprobadas: escuchar en `QHostAddress::Any` o quitar la macro de deshacer de `split_clip` hacen fallar la suite. `python tests/run_e2e_tests.py --fast`: **754/754 (exit code 0)** a escala 100 % y 125 %. clang-format-14 limpio.
  - **Verificación en la app real (Qt 6.10.2 + MLT 7.36.1, Xvfb 1440×900, proyecto de la Fase 6):** por MCP (`curl` y cliente Python) se dividió Toma_01 en el segundo 3 (se ve al momento, el visor muestra *AI: Split clip*), se añadió *Sepia Tone* (el panel Filtros lo abre con sus valores por defecto) y se cambiaron sus parámetros, se ocultó V2 para ver el efecto con `get_frame`, fundidos, recortes (la herramienta encuentra el clip aunque cambie de índice), mover a otra pista, añadir al final de una pista vacía, insertar/sobrescribir, pista nueva, acciones, abrir medio y proyecto, guardar (y negarse a sobrescribir), deshacer/rehacer; el Historial muestra un paso *AI: …* por llamada. Seguridad: solo escucha en 127.0.0.1 (la interfaz de red rechaza la conexión), `Origin` y `Host` externos → 403 (HTTP y WebSocket). WebSocket: `play`/`pause` reproducen de verdad y un comando inventado da error con la lista de comandos. `tests/live_mcp_smoke.py --media … --bridge …` pasa entero, también a través del puente.
  - **Windows:** el workflow arranca `shotcut.exe` y ejecuta `tests/live_mcp_smoke.py --read-only --bridge …` contra la app recién compilada (MCP por HTTP y por el puente del zip); un fallo hace fallar el build.

- **Fase 9: Percepción de la IA — Entrega 1 de `docs/ROADMAP_SHOTCUT_AI.md` (`scripts/shotcut_analysis.py`, `scripts/sc.py`, `tests/test_phase9_ai_analysis_verification.py`, `tests/live_analysis_smoke.py`, `tests/media/make_samples.py`, `tests/media/fake_ffmpeg.py`, `tests/media/fake_whisper.py`, `docs/ai-analysis.md`, `docs/build-windows.md`, `docs/ROADMAP_SHOTCUT_AI.md` (nuevos), `src/ai/aitools.cpp`, `src/ai/mcpprotocol.cpp/.h`, `src/aiagentserver.cpp/.h`, `src/CMakeLists.txt`, `tests/test_mcp_protocol.cpp`, `tests/run_e2e_tests.py`, `scripts/bundle-windows-msys2.sh`, `.github/workflows/build-windows-shotcut-ai.yml`, `docs/ai-mcp.md`, `.gitignore`, `plan.md`):** [COMPLETADO — VERIFICADO EN LINUX Y EN EL BUILD DE WINDOWS CON WHISPER REAL]
  - **Contexto:** Fox conectó Claude Code (Windows) al MCP de la Fase 8 y escribió `docs/ROADMAP_SHOTCUT_AI.md`: un editor de vídeo por IA en 6 fases. Decidió avanzar por entregas con PR, con todo en este repositorio, todo local y YouTube 16:9 primero. Esta es la Entrega 1: la Fase 0 (preparación) y la Fase 1 (percepción).
  - **Los 4 problemas de sus pruebas:**
    - *Respuestas largas:* `ToolResult::toJson()` enviaba los datos dos veces (texto JSON y `structuredContent`); ahora van una sola vez. Clips, elementos de la playlist y el clip fuente nombran su archivo con un id estable (`mediaRef()`: `m1`, `m2`…), y `AiTools::run()` añade a la respuesta la tabla `media` con cada ruta una vez. Los nombres solo aparecen si difieren del archivo, y los fotogramas solo con `detail: "full"`. `get_timeline` acepta `track`, y `append_clip`/`insert_clip`/`overwrite_clip` aceptan `media`.
    - *Perfil:* `profileJson()` construye la descripción con los valores (`"1920x1080, 25 fps, 16:9"`) y añade `aspect`, `progressive`, `video_mode` (*Automatic* o el modo elegido) y `adapts_to_first_clip`. Antes daba el `description()` de MLT, que en modo automático se queda en el del perfil por defecto (*PAL 4:3 DV or DVD*).
    - *Rutas de Claude Desktop (Microsoft Store):* `Mcp::unvirtualizedPath()` busca `Packages/<paquete>/LocalCache/{Roaming,Local}/…` (primero los paquetes de Claude). `localPath()` la usa en Windows al abrir, añadir o insertar archivos, y `fileNotFound()` explica el caso. Tiene prueba unitaria en QtTest.
    - *Dos `shotcut.exe`:* el *watchdog* de arranque de `src/main.cpp`. Está documentado, y el paso *Screenshot and stop* cierra el árbol con `taskkill /T`, así que ya no queda un proceso huérfano en el CI.
  - ***Copy MCP Configuration*:** configura `shotcut-ai` y `shotcut-analysis` en los 4 clientes; en Claude Code usa `--scope user`. `AIAgentServer::analysisPath()` solo lo incluye si el script está instalado.
  - **Servidor de análisis:** ver el componente 7.
  - **Precisión:**
    - tempo: se ajustó con pistas sintéticas (bombo + *hi-hat* a corcheas y patrón pop). Acierta de 60 a 160 BPM con beats a ±10 ms; por encima de ~165 BPM puede dar la mitad (los beats siguen alineados);
    - cortes de escena exactos;
    - silencios exactos;
    - volumen a ±0,1 dB en la diferencia de 10 dB.
  - **Windows:**
    - `mingw-w64-ucrt-x86_64-whisper.cpp` en el workflow; el script de empaquetado copia `whisper-cli.exe` y los backends `ggml-cpu*`/`ggml-vulkan` (los carga en tiempo de ejecución, así que `ldd` no los ve). Con ello vuelve *Subtitles > Speech to Text*, que faltaba en el zip;
    - el zip pasa de 187 a 208 MB;
    - nuevos pasos del CI: `whisper-cli.exe --help` sin MSYS2 y *Check the media analysis server*. Este último ejecuta `tests/live_analysis_smoke.py` con el servidor del zip, un modelo `tiny-q5_1` que descarga el propio servidor y la muestra `jfk.wav`.
  - **Verificación:**
    - *Linux:* app real (Qt 6.10.2 + MLT 7.36.1).
      - Proyecto vacío: `get_state` da `"1920x1080, 25 fps, 16:9"`, `video_mode` *Automatic* y `adapts_to_first_clip`.
      - Proyecto de la Fase 6: `get_timeline` compacto con la tabla `media`, `track`, `detail: "full"`, `get_playlist` con los mismos ids, `append_clip` por id (se deshace con un paso), errores de id desconocido o fuentes dobles, y aviso de `AppData`.
      - `tests/live_mcp_smoke.py --media … --bridge …` pasa entero con el nuevo formato.
      - `tests/live_analysis_smoke.py` pasa con ffmpeg 6.1.
    - *Build de Windows (run 36380033493):* las 11 herramientas; cortes [2.0, 4.4, 6.0] exactos; hoja de miniaturas con los tiempos encima (las fuentes funcionan); silencios exactos; −27,1/−37,1 LUFS; 120 BPM. Además, `download_model tiny-q5_1` en 1,3 s y `transcribe` de `jfk.wav`: *"And so, my fellow Americans, ask not what your country can do for you…"*, en 4,6 s para 11 s de audio, 22 palabras con tiempos y SRT.
  - **Pruebas:**
    - `tests/test_phase9_ai_analysis_verification.py` (23 tests, Tier 5):
      - lectura de ffprobe, escenas, ebur128/silencedetect y whisper;
      - tempo y beats con audio generado en la prueba (120, 96 y 70 BPM con *hi-hat*);
      - servidor por stdio con ffmpeg y whisper simulados: todas las herramientas, errores, reintento sin GPU, SRT, caché y trabajos;
      - solo biblioteca estándar, modelos de Shotcut, instalación y empaquetado;
      - arreglos de la app, `sc.py`, guías y roadmap.
    - Mutaciones comprobadas: quitar el reintento sin GPU o calcular el tempo con la envolvente combinada hacen fallar la suite.
    - QtTest: 36 comprobaciones (+2: `messageAndDataAreSeparateTexts`, `findsFilesOfStoreApps`).
    - `python tests/run_e2e_tests.py --fast`: **777/777 (exit code 0)** a escala 100 % y 125 %. clang-format-14 limpio.
  - **Roadmap:** marcadas 0.1, 0.2, 0.4, 0.5 y 1.1–1.4, 1.6–1.8, con notas; respondidas las preguntas abiertas que dependían del código; nuevas secciones *Entregas* y registro. Siguen abiertas la 0.3 (material real de Fox en `muestras/`, ya en `.gitignore`) y la 1.5 (medir 5 min de entrevista en el PC de Fox).

- **Fase 10: Shotcut AI para quien no sabe editar — Entrega UX (`src/docks/aiassistantdock.cpp/.h`, `src/ai/clientsetup.cpp/.h`, `packaging/windows/shotcut-ai-launcher.c/.rc`, `packaging/windows/shotcut-ai.iss`, `docs/guia-principiante.md`, `tests/test_phase10_ai_beginner_ux_verification.py` (nuevos), `src/ai/mcpprotocol.cpp/.h`, `src/ai/aitools.cpp/.h`, `src/aiagentserver.cpp/.h`, `src/mainwindow.cpp/.h`, `src/settings.cpp/.h`, `src/CMakeLists.txt`, `translations/shotcut_es.ts`, `scripts/shotcut_mcp_bridge.py`, `scripts/bundle-windows-msys2.sh`, `.github/workflows/build-windows-shotcut-ai.yml`, `tests/test_mcp_protocol.cpp`, `tests/CMakeLists.txt`, `tests/live_mcp_smoke.py`, `tests/live_analysis_smoke.py`, `tests/test_phase8_ai_mcp_verification.py`, `tests/run_e2e_tests.py`, `docs/ai-mcp.md`, `docs/build-windows.md`, `docs/ROADMAP_SHOTCUT_AI.md`, `plan.md`):** [COMPLETADO — VERIFICADO EN LA APP REAL EN LINUX Y EN EL BUILD DE WINDOWS; PENDIENTE LA PRUEBA CON USUARIOS]
  - **Contexto:** Fox pidió (27/11/2026) validar mejoras para que alguien que no sabe editar pueda hacerlo, más el icono en el ejecutable y un instalador que pregunte por el acceso directo. El zip se abría con `Shotcut AI.bat`, sin icono; `bin\shotcut.exe` ya tenía el logo nuevo.
  - **Barreras encontradas en el código:**
    - conectar pedía instalar Python y pegar JSON;
    - encender el servidor pedía reiniciar;
    - el estado solo estaba en un submenú;
    - `prompts/list` estaba vacío;
    - el servidor no enviaba `instructions` útiles para principiantes;
    - lo que hacía la IA solo se veía 3 s.
  - **Hecho:** componente 8, más:
    - recetas e instrucciones (componente 6);
    - el puente anuncia `prompts` y envía `notifications/prompts/list_changed` cuando Shotcut abre;
    - el mensaje de cada paso dura 6 s e incluye «Ctrl+Z para deshacer»;
    - 122 textos traducidos al español (los nuevos y otros de las fases 3–8 que faltaban).
  - **Invarianza:** se conservan el submenú *AI Agent (MCP)*, el estado, *Copy MCP Configuration* (4 clientes), la línea del constructor que crea el servidor, el instalador de Shotcut y el kDockLayoutVersion (el panel nuevo no reinicia el diseño guardado). El `.bat` se sustituye por `Shotcut AI.exe`, que hace lo mismo (Matriz de Correspondencia de `plan.md`).
  - **Verificación en la app real (Qt 6.10.2 + MLT 7.36.1, Xvfb), en inglés y en español:**
    - el panel se abre solo la primera vez, como pestaña del Inspector;
    - `sc.py` hizo 3 ediciones y las tres aparecieron con hora, la deshecha en gris;
    - *Deshacer este paso* sobre el segundo paso quitó b.mp4 (comprobado con `get_timeline`);
    - una tarjeta copió su receta;
    - *Conectar con Claude > Claude Desktop* fusionó `~/.config/Claude/claude_desktop_config.json`: conservó `globalShortcut` y el servidor `filesystem`, añadió los dos de Shotcut AI y creó `.bak`;
    - desactivar en el menú cerró el puerto 9999 y puso el panel en gris; *Activar* lo volvió a abrir sin reiniciar;
    - el puente stdio ofreció `prompts` y `prompts/get make_video` devolvió la receta;
    - `tests/live_mcp_smoke.py --media … --bridge … --python python3` pasó entero, incluidas las comprobaciones nuevas de recetas e instrucciones.
  - **Barra superior:** a 1366 px en español con un proyecto modificado, el botón **IA** se oculta y *Exportar* sigue visible; a 1440 px se ven los dos. A 1300 px *Exportar* ya no cabía antes de esta fase (fallo previo, no del botón **IA**).
  - **Pruebas:**
    - `tests/test_phase10_ai_beginner_ux_verification.py` (22 tests, Tier 5): protocolo y recetas; el puente con y sin Shotcut; instrucciones; *Conectar con Claude*; panel, deshacer por paso, encendido en vivo, botón **IA**, primera vez y ayuda; invarianza de la Fase 8; lanzador (lo compila con MinGW si está), empaquetado, instalador y CI; traducciones completas con los mismos `%1`; guías y trazabilidad.
    - QtTest: 40 comprobaciones (+4: `promptsAreReadyMadeRequests`, `observerSeesClients`, `connectsClaudeDesktop`, `quotesPythonWithSpaces`).
    - `tests/test_phase8_ai_mcp_verification.py` cambia la comprobación del mensaje de estado (6 s, «Ctrl+Z to undo», `stepDone`).
  - **Arreglos del CI (fallaban por cambios del entorno, no del código):**
    - las imágenes nuevas de `ubuntu-latest` ya no traen el paquete `clang-format-14`: `check-code-format.yml` instala la misma versión (14.0.6) desde PyPI y la enlaza como `clang-format-14`;
    - MSYS2 pasó a MLT 7.42, cuyo módulo `ladspa` (LADSPA, LV2 y VST2) enlaza con `lilv`, una dependencia opcional del paquete. El workflow la instala y, si otro módulo no carga, lista las DLL que le faltan.
  - **Build de Windows (run 46038840297, todo en verde):**
    - el Python incluido (3.12.10) arranca sin MSYS2;
    - el puente y el servidor de análisis pasan sus pruebas en vivo con ese Python, incluidas las recetas;
    - `Shotcut AI.exe` abre `bin\shotcut.exe`;
    - el instalador (`Shotcut-AI-Setup.exe`, unos 150 MB) instala para el usuario, crea los accesos directos del escritorio y del menú Inicio hacia `bin\shotcut.exe`, y el desinstalador los quita.

    Artefactos: `Shotcut-AI-Setup` y `Shotcut-AI-windows-x64`.
  - **Primer recorrido de usabilidad (27/11/2026):** evaluación hecha por Claude en la app real, en español, desde un perfil nuevo; no es la prueba con una persona.
    - Conectar: 3 clics. Deshacer: 2 clics.
    - Se arreglaron:
      - el menú de conexión (**Claude Desktop (recomendado)** / **Claude Code (para programadores)**);
      - el estado tras conectar, que ahora dice el siguiente paso (clave `aiServer/clientConfigured`);
      - el aviso con la ruta `.bak`, que ahora es una frase sencilla;
      - 35 textos visibles más en español (*Importar*, *Arrastra archivos aquí*, *Ajustar*, el Inspector, el modo de vídeo…).

    Detalle en `docs/guia-principiante.md`.
  - **Pendiente:** la **prueba con alguien que no edita** (guion en `docs/guia-principiante.md`).

- **Fase 11: Línea de tiempo al estilo CapCut (`docs/estudio-capcut-linea-de-tiempo.md`, `tests/test_phase11_capcut_timeline_verification.py`, `icons/dark/32x32/hover_preview.svg/.png`, `icons/light/32x32/hover_preview.png` (nuevos), `src/docks/timelinedock.cpp/.h`, `src/settings.cpp/.h`, `src/qml/views/timeline/timeline.qml`, `Track.js`, `Clip.qml`, `icons/resources.qrc`, `translations/shotcut_es.ts`, `docs/guia-principiante.md`, `tests/run_e2e_tests.py`, `plan.md`, `docs/ROADMAP_SHOTCUT_AI.md`):** [COMPLETADO — VERIFICADO EN LA APP REAL]
  - **Contexto:** Fox pidió estudiar cómo se mueve la gente por la línea de tiempo de CapCut, cómo interactúa y por qué es tan usado, y llevarlo a la app.
  - **Ya lo tenía Shotcut:** imán, *ripple*, zoom con Ctrl+rueda bajo el ratón, recortar en el cabezal (Shift+I/O), miniaturas y ondas, y *skimming* con Shift+Alt.
  - **Añadido:**
    - **atajos de CapCut como segundos atajos** (`setShortcuts`; `ShotcutActions::add` guarda los dos como atajos por defecto): Ctrl+B y Ctrl+Shift+B dividen; Q y W hacen *Ripple Trim Clip In/Out*;
    - **vista previa al pasar el ratón**:
      - ajuste `timeline/hoverPreview`, activado por defecto, y acción `timelineHoverPreviewAction` con el icono `hover_preview` entre *Scrub While Dragging* y *Ripple*;
      - un `HoverHandler` dentro de `scrubMouseArea` (recibe el *hover* también sobre los clips) mueve `timeline.position`;
      - `hoverSavedPosition` guarda el cabezal: vuelve al salir, `commitHoverPreview()` lo deja tras un clic en la regla o en un hueco, o tras una edición (`multitrack.modified`);
      - nada mientras se reproduce (`TimelineDock::isPlaying()`, con `MLT.isPaused()`) ni con un botón pulsado;
      - `onPositionChanged` no desplaza la vista mientras dura la vista previa, porque si no la línea de tiempo correría bajo el ratón;
      - una línea tenue (`hoverOrigin`) marca dónde estaba el cabezal;
    - **guía del imán:** `snapAt(x, valor)` en `Track.js` llama a `snapGuide.show(x)` en los 11 puntos de pegado de `snapClip`, los 8 de `snapTrimIn` y los 7 de `snapTrimOut`. La guía se oculta 350 ms después del último pegado;
    - **duración en el clip** (`Clip.qml`, `durationLabel`): «3,2 s» con el separador del idioma, o «1:05», abajo a la derecha si cabe.
  - **No se copia la pista principal magnética:** *Ripple* ya evita los huecos y cambiar las ediciones por pista tocaría 19 sitios (14 en C++ y 5 en QML).
  - **Verificación en la app real (Xvfb, español):**
    - el cabezal siguió al ratón, con la línea tenue en su sitio anterior; al salir volvió y tras un clic se quedó;
    - Ctrl+B dividió 6 s en 3,04 + 2,96 s; Q dejó 2,96 s desde 0; W dejó 3,04 s (comprobado con `get_timeline`);
    - al arrastrar b.mp4 cerca del final de a.mp4 se pegó en +00:03.040 y la guía apareció ahí;
    - la duración se ve en los clips.

    El visor también sigue al ratón. Con el cabezal en 00:00:05.120 mostraba el primer clip; al pasar el ratón por los 8 s mostró las barras de color del segundo (00:00:08.040, `get_state`); al salir volvió a 00:00:05.120.
  - **Pruebas:** `tests/test_phase11_capcut_timeline_verification.py` (10 tests, Tier 5):
    - los atajos (y que nadie más los use);
    - el ajuste, la acción y su sitio en la barra;
    - la vista previa (seguir al ratón, volver, confirmar y no desplazar);
    - la guía en cada punto de pegado;
    - la duración, el icono (svg, png y qrc), las traducciones, el estudio y la trazabilidad.

    Cuatro errores introducidos a propósito hacen fallar la suite: no devolver el cabezal, ocultar la guía, cambiar la Q y desplazar la vista durante la vista previa. `--fast`: **809/809 (exit 0)** a escala 100 % y 125 %.

- **Arreglo: el idioma no cambiaba en Windows (`translations/CMakeLists.txt`, `src/main.cpp`, `.github/workflows/build-windows-shotcut-ai.yml`, `tests/test_windows_translations_verification.py` (nuevo), `tests/run_e2e_tests.py`, `docs/build-windows.md`):** [CORREGIDO — PENDIENTE DE CONFIRMAR EN EL PC DE FOX]
  - **Síntoma:** Fox eligió Español en la versión de Windows, la app se reinició y todo siguió en inglés salvo «Aceptar» y «Cancelar», que vienen de `qtbase_es.qm`.
  - **Causas:**
    - los `.qm` de Shotcut solo se instalaban en Linux (`if(UNIX AND NOT APPLE)`), así que el zip y el instalador no llevaban `shotcut_es.qm`;
    - en Windows, `main.cpp` los buscaba en `bin/share/translations`, pero el paquete usa la estructura de MSYS2 (`NODEPLOY`), con los datos en `share/shotcut`.
  - **Arreglo:**
    - CMake instala los `.qm` en Windows: en `share/shotcut/translations` con `WINDOWS_DEPLOY=OFF` y en `share/translations` con `ON`, la estructura oficial, que no cambia;
    - `main.cpp` busca en `../share/shotcut/translations` con `NODEPLOY`, como `QmlApplication::dataDir()`;
    - el workflow falla si falta `shotcut_es.qm` en el zip o en la instalación.
  - **Pruebas:** `tests/test_windows_translations_verification.py` (7 tests, Tier 5). Deshacer cualquiera de los dos arreglos la hace fallar. `--fast`: **816/816 (exit 0)**. clang-format-14 limpio.
- **Cambiar de idioma sin molestias (`src/mainwindow.cpp/.h`, `src/settings.cpp/.h`, `src/main.cpp`, `translations/shotcut_es.ts`, `src/docks/playlistdock.ui`, `tests/test_windows_translations_verification.py`):** [COMPLETADO — VERIFICADO EN LA APP REAL]
  - **Contexto:** Fox pidió que el idioma cambiara sin cerrar la app. Shotcut no está hecho para eso: unos 1.900 textos en C++ (128 archivos), 41 formularios y 375 archivos QML, y nada atiende `QEvent::LanguageChange`. Fox eligió el «reinicio sin molestias».
  - **Cómo funciona:**
    - elegir un idioma ya no pregunta; elegir el idioma actual no hace nada;
    - `restartForLanguage()` guarda los cambios sin guardar en el archivo de autoguardado (`doAutosave()`) y lo «suelta» para que `AutoSaveFile` no lo borre al cerrarse;
    - después anota en los ajustes (`restart/project`, `restart/position`, `restart/modified`) el proyecto y el cabezal, y reinicia (`EXIT_RESTART`) sin la pregunta de guardar (`m_restartKeepsProject` en `closeEvent`);
    - al arrancar, `main.cpp` llama primero a `restoreAfterLanguageRestart()`: borra la nota (solo una vez), reabre el proyecto, recupera el autoguardado sin preguntar (`m_recoverWithoutAsking` en `checkAutoSave`), devuelve el cabezal y avisa «Idioma: Español».
  - **Casos especiales:**
    - con trabajos en marcha sigue la pregunta de siempre;
    - si el autoguardado falla, pregunta si guardar como al cerrar;
    - si algo para el reinicio, todo vuelve a la normalidad.
  - **Tarjeta vacía de la Lista de reproducción:** sus textos («Importar Archivos», «Arrastra videos, fotos o audios aquí», el tooltip y los formatos) estaban escritos en español dentro de `src/docks/playlistdock.ui` (Fase 1), así que salían en español también con la app en inglés. Ahora están en inglés, con su traducción en `shotcut_es.ts`.
  - **Verificado en la app real (Xvfb):** con un proyecto sin guardar de dos clips, de inglés a español y de vuelta, la app volvió en el otro idioma con los dos clips, «Modificado» y el cabezal en su sitio (00:00:07.520 y 00:00:03.200), sin ninguna pregunta, y con el aviso en el visor. A 1270 px de ancho el aviso se corta («Idiom…»), pero el tooltip lo muestra entero.
  - **Nota de compilación:** tras cambiar un `.ui`, ninja a veces regenera `ui_*.h` sin recompilar el `.cpp` (AUTOUIC). Si un texto no cambia, basta con compilar otra vez.
  - **Pruebas:** 5 tests más en `tests/test_windows_translations_verification.py` (12 en total). `--fast`: **821/821 (exit 0)**. clang-format-14 limpio.

- **Análisis del proyecto y rutas a futuro (`docs/analisis-y-rutas-2026-12.md` (nuevo), `docs/ROADMAP_SHOTCUT_AI.md`):** [COMPLETADO — PENDIENTE DE DECISIONES DE FOX]
  - **Contexto:** Fox pidió analizar cómo va el programa y planificar mejoras y rutas. A mitad del trabajo pidió también que las apps instaladas muestren «Actualizar» cuando él actualice el repositorio.
  - **Hallazgos:**
    - el Shotcut oficial lleva 143 commits más desde el fork (`ce58962`, 21/09), con su asistente *Coproducer* (chat con `llama.cpp` u OpenAI) y un MCP de solo lectura (4 herramientas). Traerlos hoy: 13 archivos en conflicto, unos 24 bloques (fusión de prueba con `git merge-tree`);
    - en español, con un proyecto abierto, «Exportar» se oculta a 1280 px y el chip IA a 1366 px (medido en la app real);
    - la IA no puede exportar (no hay herramienta), así que no puede entregar un vídeo;
    - 0 releases: los artefactos caducan a los 90 días;
    - la mayoría de las pruebas leen el código en lugar de ejecutar la app;
    - siguen pendientes la prueba con usuarios y la medición de Whisper.
  - **Plan:**
    - Etapa 0: arreglos rápidos (Exportar siempre visible, pestaña cortada, nombres de idioma, humo en vivo en Linux);
    - Etapa 1: sincronizar con el oficial;
    - Etapa 2: release por fusión y botón «Actualizar» (con el comprobador de versiones de Shotcut apuntando a `api.github.com/repos/Foxlith/Shotcut-AI/releases/latest`);
    - Etapas 3–6: exportar, EditPlan, chat dentro de la app y revisión/*evals*.
  - **Ruta del chat con Claude:** el conector MCP de la API no llega a `127.0.0.1`, así que las 33 herramientas irían como herramientas propias (*tool use*) por HTTP desde la app, con caché de prompts. Mejor como proveedor del *Coproducer* tras sincronizar.

- **Etapa 0 del análisis: arreglos rápidos (`src/mainwindow.cpp`, `capcut_theme.qss`, `translations/shotcut_es.ts`, `.github/workflows/check-linux-build.yml`, `tests/test_stage0_quick_fixes_verification.py` (nuevo), `tests/test_phase10_ai_beginner_ux_verification.py`, `tests/run_e2e_tests.py`):** [COMPLETADO — VERIFICADO EN LA APP REAL]
  - **Exportar nunca se oculta.** `adjustMainToolbar()` parte cada vez de la barra completa y, mientras no cabe, da estos pasos en orden:
    1. oculta la línea del proyecto;
    2. deja Deshacer, Rehacer, Tareas y el chip IA solo con icono, y pone el selector de espacios en compacto (`[compact="true"]`, en el QSS y en la copia dentro del código);
    3. oculta el chip IA.

    En español con un clip: a 1024 px *Exportar* sigue visible (antes desaparecía a 1280).
  - **El panel Lista de reproducción es «Medios» en español** (contexto `PlaylistDock`), así que su pestaña ya no se corta. Los menús siguen diciendo «Lista de reproducción».
  - **Menú *Idioma* en la lengua de cada idioma,** con una tabla fija de 42 entradas y el nombre en inglés en el tooltip. El aviso «Idioma: …» tras reiniciar usa el mismo nombre.
  - **CI de Linux:** tras `ctest`, instala la app, la abre con `xvfb-run` y pasa `tests/live_mcp_smoke.py` completo (añadir, dividir, filtro y deshacer) más el puente stdio.
  - **Pruebas:** `tests/test_stage0_quick_fixes_verification.py` (8 tests). Quitar el paso de compactar o el nombre «Español» la hace fallar. `--fast`: **829/829 (exit 0)**. clang-format-14 limpio.

- **Etapa 1 del análisis: al día con el Shotcut oficial (fusión de `mltframework/shotcut` hasta `5364ad6`, 05/12/2026; `.github/workflows/sync-upstream.yml`, `tests/test_stage1_upstream_sync_verification.py` (nuevos), `src/mainwindow.cpp/.h`, `src/player.cpp`, `src/scrubbar.cpp`, `src/qml/views/timeline/{Clip,Track,TrackHead,timeline}.qml`, `src/qml/views/coproducer/coproducer.qml`, `src/qml/views/keyframes/ParameterHead.qml`, `src/docks/playlistdock.ui`, `scripts/shotcut_analysis.py`, `scripts/bundle-windows-msys2.sh`, `.github/workflows/build-windows-shotcut-ai.yml`, `translations/shotcut_es.ts`, `tests/live_mcp_smoke.py`, pruebas de las Fases 4, 5, 7, 9 y 10, `docs/ai-mcp.md`, `plan.md`):** [COMPLETADO — COMPILADO Y PROBADO EN LA APP REAL]
  - **143 commits oficiales.** 13 archivos en conflicto, resueltos así:
    - `mainwindow.cpp/.h`: los dos lados. El *Coproducer* se crea antes de la disposición Grafito y queda como pestaña junto al *Asistente IA* (`tabifyDockWidget(m_aiAssistantDock, m_coproducerDock)`);
    - `player.cpp`: el código del volumen vivía en otro sitio desde la Fase 4, así que el cambio oficial (etiquetas dB pulsables, rango 0–990) se trasladó a mano;
    - `scrubbar.cpp` y `TrackHead.qml`: los nuestros. El oficial solo cambió el triángulo del cabezal, que Grafito ya no usa, y aplicó `qmlformat`;
    - `Track.qml`: el nuevo `scheduleClipLayout()`/`applyClipLayout()` oficial (rendimiento), que incrementa `layoutEpoch` para el aviso de pista vacía;
    - `Clip.qml`: colores Grafito con el ajuste oficial *Esquinas redondeadas*;
    - `timeline.qml`: cabezal de 2 px en acento;
    - iconos: los nuestros;
    - `.ts`: los dos lados.
  - **Arreglos tras fusionar:**
    - iconos Oxygen → Lucide en `coproducer.qml` y `ParameterHead.qml`;
    - el analizador lee el `sha256` nuevo de los modelos de Whisper y comprueba sus descargas, como hace Shotcut desde `773013d`;
    - `live_mcp_smoke.py` acepta el prefijo traducido «IA: …».
  - **Español:**
    - con `lupdate` sobre una copia salieron 132 textos sin traducir: los del chat oficial y textos Grafito de fases anteriores («Grafito Modern», «Show Menu Bar», «Drag video here»…). Se añadieron solo esos al `.ts`, sin reordenar el archivo;
    - `playlistdock.ui` tenía otro texto escrito en español («Haga clic para importar archivos»).
  - **Windows:** `llama-server.exe` (paquete `llama.cpp` de MSYS2, `-DSHOTCUT_ENABLE_LLAMA_SERVER=ON`) para el modelo local del chat. El CI comprueba que viene en el zip.
  - **Dos servidores MCP:** el nuestro sigue en el 9999 con 33 herramientas de edición, y el oficial usa un puerto propio con 4 de solo lectura. Explicado en `docs/ai-mcp.md`.
  - **Rutina:** `sync-upstream.yml`, el día 3 de cada mes, abre un PR (fusión limpia) o un issue con los archivos en conflicto.
  - **Verificación:**
    - compila con Qt 6.10 + MLT 7.36 y `ctest` da 9/9;
    - en la app, `live_mcp_smoke.py` completo pasa (añadir, dividir, filtro, deshacer y puente stdio);
    - el MCP oficial responde con sus 4 herramientas;
    - el *Chat con IA* sale en español.

    `--fast`: **848/848 (exit 0)**. clang-format-14 limpio en todo `src`.

- **Etapa 2 del análisis: releases y botón «Actualizar» (`src/updatecheck.cpp/.h`, `tests/test_update_check.cpp`, `tests/test_stage2_update_button_verification.py`, `scripts/add_translations.py` (nuevos), `src/mainwindow.cpp/.h`, `src/settings.cpp/.h`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `packaging/windows/shotcut-ai.iss`, `.github/workflows/build-windows-shotcut-ai.yml`, `translations/shotcut_es.ts`, `docs/guia-principiante.md`, `tests/test_windows_translations_verification.py`):** [COMPLETADO — PROBADO EN LA APP REAL CON UN GITHUB SIMULADO]
  - **Pedido por Fox:** «que cuando yo actualice la app desde el repositorio, en las apps ya bajadas me aparezca actualizar».
  - **Releases:**
    - cada build de `master` publica la release `v<aa>.<m>.<d>.<run>` con el instalador, el zip y las notas del PR fusionado (`gh release create --latest`);
    - la versión lleva el número de run porque dos builds del mismo día salían con la misma versión.
  - **Comprobación** (`src/updatecheck.cpp`, solo Qt Core; QtTest `update_check` con 7 casos):
    - consulta `api.github.com/repos/Foxlith/Shotcut-AI/releases/latest` (o `SHOTCUT_AI_UPDATE_URL` en las pruebas);
    - solo acepta direcciones https de GitHub;
    - descarta borradores y versiones mal formadas;
    - compara con `QVersionNumber`; una copia de desarrollo (`adhoc`) nunca pide actualizar;
    - es una copia instalada si hay `unins000.exe` junto a `bin/`.
  - **App:**
    - se comprueba 5 s después de abrir, como mucho una vez cada 20 h, si `update/check` está activado (lo está por defecto). Los menús son *Ayuda > Buscar actualizaciones* y *Ajustes > Buscar actualizaciones al iniciar*;
    - el botón naranja **Actualizar** va junto a *Tareas* y se compacta como los demás (*Exportar* sigue sin ocultarse);
    - el diálogo muestra la versión nueva y la actual, las notas en «Mostrar detalles» y los botones *Actualizar ahora* y *Más tarde*;
    - una copia instalada:
      1. descarga el instalador con barra de progreso;
      2. comprueba su tamaño y su SHA-256 (el `digest` que publica GitHub);
      3. guarda la sesión con `keepSessionForRestart("update")`, la parte que comparte con el cambio de idioma;
      4. ejecuta el instalador con `/SILENT /SUPPRESSMSGBOXES /NORESTART /CLOSEAPPLICATIONS /UPDATE=1` y se cierra;
    - el instalador, con `[Run] … Check: IsUpdate`, vuelve a abrir Shotcut AI, que restaura el proyecto y avisa «Shotcut AI se actualizó a la versión …»;
    - una copia portable abre la página de la release.
  - **Probado en la app real con `mock_releases.py`,** un servidor local que imita a GitHub:
    - aparece *Actualizar* a 1366 px con *Exportar* visible;
    - el diálogo sale en español;
    - la descarga se comprueba y, como el «instalador» de prueba no es ejecutable en Linux, la app avisa y cancela el reinicio sin tocar el proyecto;
    - con un SHA-256 distinto avisa «La actualización descargada no coincide con la publicada; no se instaló» y borra el archivo.
  - **Traducciones:** `scripts/add_translations.py` añade mensajes nuevos al `.ts` sin reordenarlo (24 textos).
  - `--fast`: **858/858 (exit 0)**. `ctest` 10/10. clang-format-14 limpio.

- **Etapa 3 del análisis / Entrega 2 del roadmap: la IA termina el vídeo (`src/ai/aitools.cpp`, `tests/test_stage3_finishing_tools_verification.py` (nuevo), `tests/test_phase8_ai_mcp_verification.py`, `tests/live_mcp_smoke.py`, `docs/ai-mcp.md`, `docs/ROADMAP_SHOTCUT_AI.md`, `translations/shotcut_es.ts`):** [COMPLETADO — PROBADO EN LA APP REAL]
  - **8 herramientas nuevas (41 en total):**
    - `export_video`: como *Exportar*, con `MLT.saveXML` del multipista, `autoclose`, un `consumer` avformat (libx264 por CRF, AAC, `+faststart`, `yuv420p`) y un `EncodeJob` en `JOBS`. Tiene los perfiles `youtube_1080p` (CRF 20), `youtube_4k` (CRF 18) y `draft` (360p, `veryfast`); el lado largo se adapta a la forma del proyecto. Por defecto escribe en Vídeos/<proyecto> (<perfil>).mp4; no sobrescribe sin `overwrite`, ni escribe encima de un archivo del proyecto, ni lanza dos exportaciones al mismo archivo;
    - `get_jobs`: el estado sale de la señal `finished` (`followJob`), porque `isFinished()` es verdadero antes de arrancar. Si falla, devuelve el final del registro;
    - `add_transition`: `addTransitionValid` y `Timeline::AddTransitionCommand` con *ripple*, el mismo fundido que al solapar clips;
    - `add_title`: un clip `color:#00000000` en la pista «Títulos» (que crea si falta) con *Texto: simple* (`dynamicText`), arriba, en el centro o abajo, con fondo opcional;
    - `set_volume` (`audioGain`, `level` en dB) y `normalize_audio` (`dynamic_loudness`, −14 LUFS): cambian el filtro que ya tenga el clip en vez de añadir otro;
    - `add_marker` y `list_markers`, con `MarkersModel::append`, que se puede deshacer.
  - **Para la IA:** las instrucciones explican cómo terminar un vídeo, y la receta *Prepara mi vídeo para YouTube* ya exporta con `export_video`.
  - **Verificación en la app real:**
    - fundido de 1 s: 6 + 4 s quedan en 9 s;
    - dos títulos visibles en `get_frame`;
    - −6 dB y luego −3 dB sobre el mismo filtro;
    - normalización a −14 LUFS;
    - un marcador «clímax»;
    - borrador MP4 de 640×360 H.264/AAC de 10 s (`ffprobe`), seguido de *running* a *done*.

    El chroot necesitó enlazar `melt-7` junto a `shotcut`; el zip de Windows ya trae `melt.exe`. `live_mcp_smoke.py` añade fundido, título, volumen, marcador y `get_jobs`, y lo deshace todo.
  - **Pendiente para la Etapa 6:** justo después de `seek`, `get_frame` puede devolver el fotograma anterior (ya pasaba antes).
  - `--fast`: **868/868 (exit 0)**. clang-format-14 limpio.

- **Arreglo de Windows tras la Etapa 2 (`src/CMakeLists.txt`, `packaging/windows/shotcut.rc.in`, `tests/test_stage2_update_button_verification.py`):** [COMPLETADO]
  - El número de *build* hacía la versión `26.12.6.28` y el `.rc` añadía `,0`: `windres` rechazaba cinco números y el build de Windows fallaba en 354de5d. Ahora `PRODUCT_VERSION` son siempre cuatro números (mayor, menor, parche y *build*, 0 si no hay).

- **Etapa 4 del análisis / Entrega 3 del roadmap: EditPlan v1 (`src/ai/editplan.h/.cpp` (nuevos), `src/ai/aitools.cpp/.h`, `tests/test_edit_plan.cpp` (nuevo), `tests/test_stage4_edit_plan_verification.py` (nuevo), `ai/evals/*.json` (5, nuevos), `scripts/run_edit_plan_evals.py` (nuevo), `tests/live_mcp_smoke.py`, `.github/workflows/check-linux-build.yml`, tests de fases 8 y 9 y de la Etapa 3, `docs/ai-mcp.md`, `docs/analisis-y-rutas-2026-12.md`, `docs/ROADMAP_SHOTCUT_AI.md`, `translations/shotcut_es.ts`):** [COMPLETADO — PROBADO EN LA APP REAL]
  - **Formato y validador (4.1):** `EditPlan::parse()` (solo Qt Core) revisa el plan entero y calcula dónde va cada cosa en fotogramas:
    - pistas `video`, `audio` y `text`, en modo `replace` (V1, V2…, A1… en el orden del plan) o `add` (continúa pistas existentes con `"track": "V1"`; un fundido cruzado puede empezar sobre su último clip);
    - clips con `media` (clave de la tabla `media`, id `m1` o ruta), `in`/`out`/`duration`, `start`, `transition_in` (`crossfade`/`cut`), `fade_in`/`fade_out`, `volume_db`, `loudness_lufs` y `filters`;
    - textos con `start`, `end`/`duration`, `position`, `color` y `background`; marcadores; `export` opcional; `project` solo avisa si no coincide.
    - Los errores dicen el sitio y cómo arreglarlo, todos a la vez (hasta 20): «tracks[0].items[0].out: the clip would end at 9 s but a.mp4 is 6 s long: use out 6 or less». Lo que el borrador del roadmap tenía y v1 no (subtítulos, velocidad, *ducking*, estilos) se rechaza con un mensaje claro.
    - El esquema que ve el servidor MCP deja los valores permitidos en la descripción (`inputSchema()`), para que no rechace el plan por el primer fallo y la IA reciba la lista completa.
  - **`apply_edit_plan` (4.2) y `dry_run` (4.4):** revisa, y aplica con el mismo código de la interfaz (`overwrite`, `AddTransitionCommand`, `fadeIn/Out`, `addClipFilter`, `placeTitle`, `MarkersModel`) dentro de **un solo paso** «IA: Aplicar plan de edición». En `replace` vacía la línea de tiempo y deja exactamente las pistas del plan. Si algo falla a mitad, `edit(…, rollbackOnError)` deshace el paso (Qt borra un comando obsoleto *sin* deshacerlo, así que primero se llama a `undo()`). `dry_run` responde qué haría sin tocar nada. La exportación del plan arranca después del paso.
  - **`export_edit_plan` (4.3):** lee el proyecto como plan (fundidos cruzados devueltos a `in`/`out`, títulos, volumen, normalización, filtros por `metadataForService`, marcadores). Ida y vuelta comprobada: exportar → aplicar → exportar da el mismo plan.
  - **Arreglos de fallos que ya existían (afectaban a `add_filter`, `set_filter_param`, `add_title`, `set_volume`…):**
    - tras un fundido, la fila que devuelve `AttachedFiltersModel::add` estaba desfasada y los valores iban al filtro de fundido: `addClipFilter` busca el filtro realmente nuevo y `add_filter` lo usa;
    - *rehacer* volvía a los valores por defecto: dentro del paso de la IA, `QmlFilter::updateUndoCommand` no encuentra su comando (mira el último del nivel superior, que es el paso), así que `setFilterParameters` lo actualiza; además `Filter::AddCommand` rehace el filtro con la marca de «nuevo» y el panel le ponía los valores por defecto: `ClearNewFilterMarksCommand`, al final de cada paso, quita esa marca al rehacer;
    - `selectFilter()` y `loadClipFilters()` recargan el filtro y el clip tras deshacer/rehacer.
  - **Evals (4.5):** 5 encargos en `ai/evals/` (unir con fundido y título, música de fondo, quedarse con tres tramos, títulos y marcador, borrador exportado), cada uno con plan de referencia, versión clip a clip y comprobaciones. `scripts/run_edit_plan_evals.py` los ejecuta en la app abierta y deshace lo hecho; `--grade plan.json --task id` revisa un plan escrito por una IA. Resultado: **plan 5/5 con 5 llamadas y 5 pasos de deshacer; clip a clip 5/5 con 30 llamadas y 29 pasos**. El CI de Linux los ejecuta tras la prueba de humo (instala `melt` y lo enlaza como `melt-7`).
  - **Verificación en la app real (chroot, Xvfb):** plan de 3 pistas con fundido cruzado, fundidos, brillo, dos títulos, música a −8 dB y 2 marcadores; modo `add` con fundido sobre el clip existente, música, título y exportación borrador (H.264 640×360, 11 s, `ffprobe`); plan erróneo con 8 errores a la vez; fallo a mitad que no deja nada; deshacer/rehacer que conserva los valores. `live_mcp_smoke.py` añade estas comprobaciones (43 herramientas).
  - `ctest` 11/11 (incluye `test_edit_plan`, 12 casos). `--fast`: **879/879 (exit 0)**. clang-format-14 limpio.

- **Etapa 5 del análisis: el chat dentro de la app edita el vídeo (`src/coproducer/anthropicprovider.h/.cpp` y `stdiomcpclient.h/.cpp` (nuevos), `src/coproducer/chatprovider.h`, `src/docks/coproducerdock.*`, `src/dialogs/coproducersettingsdialog.*`, `src/docks/aiassistantdock.*`, `src/mainwindow.cpp`, `src/settings.*`, `src/windowstools.*`, `src/qml/views/coproducer/coproducer.qml`, `tests/test_anthropic_provider.cpp` y `tests/test_stage5_in_app_chat_verification.py` (nuevos), `docs/ai-mcp.md`, `docs/guia-principiante.md`, `docs/analisis-y-rutas-2026-12.md`, `translations/shotcut_es.ts`):** [COMPLETADO — PROBADO EN LA APP REAL CON UNA API SIMULADA]
  - **Decisión 2:** los dos proveedores, y Claude por defecto (`coproducer/provider` = `claude`).
  - **Proveedor Claude (`AnthropicProvider`):** usa HTTP directo, porque C++ no tiene SDK oficial. Lo hice siguiendo la skill `claude-api`.
    - `POST /v1/messages` con `anthropic-version: 2026-10-21`, modelo `claude-opus-5-5` (también Sonnet 5.5 y Haiku 5.5), *streaming* SSE y `max_tokens` 16000. Sin `temperature` ni `thinking` (en Opus 5.5 el razonamiento siempre está activo).
    - **Caché de prompts:** un punto en el *system*, que cubre las herramientas y las instrucciones, más la caché automática de nivel superior para la conversación.
    - `eager_input_streaming` en cada herramienta, y `ClaudeStream` analiza el JSON de forma estricta: una entrada rota vuelve como `{"INVALID_JSON": …}` y la herramienta la rechaza.
    - Con `max_tokens` o `refusal` no ejecuta nada. Con `tool_choice: none` se fuerza la respuesta al llegar al límite de rondas (nunca `any`/`tool`, que Opus 5.5 rechaza).
    - Los bloques de razonamiento (con su firma) se devuelven tal cual en el bucle.
    - Da errores claros para 401, 403, 404, 429 y 5xx/529, y para el tiempo agotado.
  - **Herramientas en el chat:**
    - el panel tiene su propio `AiTools` + `Mcp::Server` y ejecuta las 43 herramientas dentro de la app (`QTimer::singleShot` para salir de la señal de red), sin necesidad de activar el servidor MCP;
    - cada paso sale en el chat («✓ IA: …») y en *Lo que cambió la IA* (`AiAssistantDock::watchTools`), y las imágenes de `get_frame` van a Claude;
    - con Claude arranca también `shotcut-analysis` por stdio (`StdioMcpClient`) y suma sus 11 herramientas (`get_jobs` → `analysis_get_jobs`);
    - el modelo local u OpenAI compatible recibe 15 herramientas básicas;
    - el límite sube a 40 rondas.
  - **Clave:** se guarda en `coproducer/claudeApiKey`, cifrada con DPAPI en Windows (`WindowsTools::protectSecret`, `crypt32`); si no hay, se usa `ANTHROPIC_API_KEY`.
  - **Diálogo de ajustes:** opción «Claude (Anthropic)» con su modelo y su clave (cada proveedor guarda la suya) y el botón *Probar*. **Arreglo de seguridad:** el refresco automático de modelos de OpenAI ya no se lanza mientras el campo tiene la clave de Claude.
  - **Pruebas:**
    - `test_anthropic_provider` (6 casos): *stream* grabado partido en trozos, razonamiento con firma, JSON roto, evento de error y forma de la petición;
    - en la app real, con `SHOTCUT_AI_CLAUDE_URL` apuntando a una API simulada (solo localhost), «quita los silencios y exporta» → `get_state`, `analyze_audio` (resultado real por stdio), `apply_edit_plan` con exportación → borrador H.264 640×360 de 7 s. Un *deshacer* lo quita todo y *rehacer* lo devuelve. La petición lleva 58 herramientas, la caché y el razonamiento firmado;
    - la vía OpenAI/local, con otra API simulada, recibió 19 herramientas y ejecutó `append_clip` y `add_title`.
  - **Pendiente (Fox):** probar con una clave real de Claude y con un modelo local descargado.
  - `ctest` 12/12. `--fast`: **887/887 (exit 0)**. clang-format-14 limpio.

- **Etapa 6 del análisis: revisión, estilos y calidad (`src/ai/aitools.cpp`, `src/ai/editplan.*`, `src/videowidget.*`, `src/models/subtitlesmodel.*`, `ai/plugin/**` y `.claude-plugin/marketplace.json` (nuevos), `ai/evals/06–15*.json` y `ai/evals/RUBRICA.md` (nuevos), `scripts/run_ai_evals.py` (nuevo), `scripts/run_edit_plan_evals.py`, `tests/live_mcp_smoke.py`, `tests/test_stage6_review_style_verification.py` (nuevo), tests de fases 8 y Etapa 4, `docs/*`, `translations/shotcut_es.ts`):** [COMPLETADO — PROBADO EN LA APP REAL]
  - **Bucle de revisión:**
    - `render_preview`: hoja de contactos con N fotogramas de todo el montaje, cada uno con su tiempo, en una sola imagen;
    - `review_timeline`:
      - errores: tramos en negro;
      - avisos: cortes de menos de 0,4 s, textos cortos para leerse (≥ 1,5 s y unas 3 palabras/s), sonido tras la imagen, pistas silenciadas u ocultas con clips, ganancia de más de +6 dB;
      - informes: textos a la vez, música que acaba antes, final sin fundido;
      - además, la lista de comprobación final;
    - `get_frame` justo tras `seek` ya da el fotograma pedido: espera al visor (`VideoWidget::imagePosition()`) o lo renderiza en la posición del productor.
  - **Estilos de texto** `classic`, `bold`, `boxed` y `minimal`, compartidos por `add_title` (`style`), los textos del EditPlan (`style`, que se exporta gracias a `shotcut:aiStyle`) y los subtítulos. Un `color` o un `background` indicados mandan sobre el estilo.
  - **`add_subtitles`:** una pista de subtítulos nueva (`importSubtitlesToNewTrack`, que se deshace) y el filtro *Quemar subtítulos* en la salida (`addOutputFilter`).
    - Acepta los segmentos de `transcribe`; `words_per_item` los parte en trozos al estilo de los *reels*.
    - Arreglo: el modelo escribía en el filtro `subtitle_feed` con 500 ms de retraso, así que una exportación o una vista inmediata salía sin subtítulos. `SubtitlesModel::commitPendingChanges()` vuelca lo pendiente antes de renderizar y de exportar.
  - **`reframe_vertical`:** copia 9:16 del proyecto **guardado**, en su misma carpeta, y la abre; el original no se toca.
    - Cada clip lleva *Tamaño, posición y rotación* con un rectángulo calculado a partir de `meta.media.width/height`.
    - El modo «rellenar» no sirve aquí porque el clip llega ya encajado al cuadro, como comprobé en la app.
    - Verificado: exportación de 360×640 que llena el cuadro.
  - **Skill y estilos (`ai/plugin`):**
    - `skills/editor-video/SKILL.md`: flujo encargo → análisis → plan en 3–5 puntos → EditPlan con `dry_run` → `review_timeline` + `render_preview` → exportar, con las reglas de oficio del roadmap §7;
    - `brief.md`;
    - 6 estilos JSON: `reel_dinamico`, `vlog`, `tutorial`, `entrevista`, `trailer` y `corporativo`;
    - plugin de Claude Code (`.claude-plugin/plugin.json`, `.mcp.json`) y `marketplace.json` en la raíz.
  - **Evals:**
    - 15 encargos (10 nuevos: música con fundidos, título de *reel*, fundidos de entrada y salida, tres clips con fundidos, capítulos, brillo, sonoridad, recortar bordes, sin negros, foto de portada);
    - comprobaciones nuevas (filtros, sonoridad, estilo del texto, herramienta de solo lectura) y `--save-dir`;
    - `RUBRICA.md` (6 criterios de 0 a 2);
    - `scripts/run_ai_evals.py`: Claude (SDK oficial, `claude-opus-5-5`, *streaming*, caché, la Skill como instrucciones) ejecuta los encargos solo por MCP; `--without-plan` compara editando clip a clip. Probado con un Claude simulado: 15/15, y `--without-plan` puntúa el fallo.
    - Con los planes de referencia: **15/15**.
  - **Pruebas:** `live_mcp_smoke.py` añade revisión, hoja de contactos, subtítulos y el rechazo de `reframe_vertical` sin guardar (47 herramientas).
  - **Pendiente:** seguir al sujeto en el 9:16; velocidad (3.6), color (3.8), asignación de escenas (5.4) y generar recursos (5.5); 6.4 con otras IAs; ejecutar `run_ai_evals.py` con una clave real (Fox).
  - **Visto una vez y no reproducible:** al cancelar el diálogo «Hay archivos perdidos» mientras `open_project` de la IA esperaba, la app se cerró (en un estado enredado de mis pruebas). En una prueba controlada (proyecto con archivos perdidos → *Cancel*) la app sigue abierta y `open_project` responde «Shotcut could not open …».
  - `ctest` 12/12. `--fast`: **896/896 (exit 0)**. clang-format-14 limpio.
- **Etapa 7: velocidad (3.6) y color (3.8) (`src/ai/aitools.cpp`, `src/ai/editplan.*`, `src/commands/timelinecommands.h`, `src/docks/coproducerdock.cpp`, `ai/evals/16_camara_lenta_y_color.json` (nuevo), `scripts/run_edit_plan_evals.py`, `ai/plugin/skills/editor-video/SKILL.md`, `tests/live_mcp_smoke.py`, `tests/test_edit_plan.cpp`, `tests/test_stage7_speed_color_verification.py` (nuevo), `tests/run_e2e_tests.py`, tests de fases 8 y 9 y Etapas 4 y 5, `docs/*`, `translations/shotcut_es.ts`):** [COMPLETADO — PROBADO EN LA APP REAL]
  - **`set_clip_speed`** (0,1x–20x): lo mismo que el campo *Velocidad* de *Propiedades* (`AvformatProducerWidget::recreateProducer` + `TimelineDock::onProducerChanged`):
    - productor `timewarp:<velocidad>:<archivo>` (o `Mlt::Chain` a 1x);
    - el mismo trozo del archivo, con los filtros copiados y movidos (`adjustClipFilters`);
    - `Timeline::UpdateCommand` con `setRipple()` nuevo, para hacer *ripple* solo en esa pista;
    - `keep_pitch` (`warp_pitch`, rubberband) activado por defecto;
    - helpers `speedProducer()` y `changeClipSpeed()`.
  - **`speed_ramp`:** parte el clip (`timeline()->split`) en tramos y da a cada uno su velocidad (de 2 a 8 tramos por cambio gradual, redondeados a 2 decimales).
    - Descarté *Time Remap* por dos motivos:
      - no admite archivos con B-frames (casi todos los de móvil) y abre un diálogo modal de conversión, que con la IA acabó en cierre;
      - en la MLT de la jaula (7.36) sus tiempos no son relativos a la entrada del clip, como sí lo son en MLT reciente.
    - Verificado con un vídeo contador: 96 a los 5 s y 144 a los 10,2 s, como se calculó.
  - **`adjust_color`:** brillo, contraste, saturación, temperatura (K) y LUT 3D en un clip o en la salida (`whole_video`).
    - Usa los filtros de Shotcut `brightness`, `contrast`, `frei0r.saturat0r`, `frei0r.colgate` y `avfilter.lut3d`, con los factores de sus paneles QML. `EditPlan::colorFilters()` comparte la conversión.
    - Si el filtro ya está, lo cambia; `lut: ""` lo quita.
    - Medido: menos Kelvin calienta la imagen (3000 K, R−B de −8 a +95).
  - **EditPlan:** los clips aceptan `speed`, `keep_pitch` y `grade` (`color` ya era el de los textos).
    - `in` y `out` siguen siendo del archivo: el clip dura `(out − in) / speed`.
    - `export_edit_plan` devuelve la velocidad: pasa los `in`/`out` de fotogramas a la velocidad del clip a tiempos del archivo, y los fundidos cruzados también.
    - Ida y vuelta idéntica.
  - **Arreglos de paso:**
    - `clipResource()`: un clip con velocidad tiene como recurso «2:/ruta», así que la tabla `media` y `export_edit_plan` lo daban por no-archivo;
    - `setFilterValues`: `QmlFilter::set(int)` compara con `get_int()`, y poner 0 donde había 0,125 no cambiaba nada (saturación −100 fallaba);
    - `loadOutputFilters()` y `loadedFilterRow()` extraídos.
  - **Chat:** el modelo local u OpenAI compatible recibe también `set_clip_speed` y `adjust_color` (17 básicas). Las instrucciones del servidor y la Skill (reglas de velocidad y color) las mencionan.
  - **Evals:** encargo 16, «cámara lenta en blanco y negro», con la comprobación nueva `speed`, y `placed_items` tiene en cuenta la velocidad. Con el plan, **16/16**. `run_ai_evals.py` con el Claude simulado: 16/16.
  - **Pruebas:**
    - `live_mcp_smoke.py`, sobre las 50 herramientas: plan con velocidad, `set_clip_speed` con *ripple*, exportar la velocidad, rampa, color en un clip y en todo el vídeo, y todo se deshace;
    - `test_edit_plan.cpp`, 2 casos nuevos;
    - `test_stage7_speed_color_verification.py`, 12 casos.
  - **Pendiente:**
    - seguir al sujeto en el 9:16;
    - asignación de escenas (5.4) y generación de recursos (5.5);
    - 6.4 con otras IAs;
    - `run_ai_evals.py` con una clave real (Fox).
  - `ctest` 12/12. `--fast`: **908/908 (exit 0)**. clang-format-14 limpio.
- **Etapa 8: seguir al sujeto en 9:16 (3.7) y asignar escenas (5.4) (`src/ai/framing.*` (nuevo), `src/ai/aitools.cpp`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`, `tests/test_framing.cpp` (nuevo), `scripts/shotcut_analysis.py`, `tests/live_analysis_smoke.py`, `tests/test_stage8_follow_match_verification.py` (nuevo), `tests/run_e2e_tests.py`, test de la fase 9, `ai/plugin/skills/editor-video/SKILL.md`, `docs/*`):** [COMPLETADO — PROBADO EN LA EXPORTACIÓN REAL]
  - **`Framing`** (solo Qt Gui):
    - interés por columna: movimiento ×3, piel ×2 (caja YCbCr) y detalle ×1, cada uno normalizado;
    - la ventana que más interés contiene, con un leve sesgo al centro, y luego centrada en su centro de masa;
    - un corte cuando el gris medio cambia más de 38;
    - trayectoria: mediana de 3 dentro de cada plano, zona muerta del 6 %, paneo máximo del 22 % del ancho por segundo y salto en los cortes.
  - **`reframe_vertical` con `follow`:**
    - toma imágenes de 192×108 dos veces por segundo (como mucho 200 por tramo) de cada tramo que usa la línea de tiempo;
    - busca por bisección el fotograma exacto de cada corte (`|=` antes, para saltar sin barrido);
    - el filtro lleva `in`/`out` del clip y fotogramas clave relativos;
    - unos 0,5 s para un clip de 7 s.
  - **Arreglo de la Etapa 6 (importante):**
    - lo de que «el modo rellenar no sirve» y «exportación que llena el cuadro» era falso: lo miré en la vista previa (`get_frame`), que dibuja distinto;
    - en la exportación real, `fill=0` dejaba la imagen a su tamaño original (640×360 dentro de 1080×1920);
    - ahora `fill=1`, `distort=0` y un rectángulo del tamaño de la imagen que cubre el cuadro, cuya `x` elige lo que se ve;
    - lección: comprobar siempre en la **exportación** (o con `melt`) y no solo con `get_frame`.
  - **`match_script`:**
    - tomas por escena a partir de frases de las transcripciones en caché (las cortas se unen hasta 10 s), del nombre del archivo y la carpeta, y de `descriptions`;
    - raíces aproximadas para español e inglés, quitando acentos y palabras vacías, con peso IDF;
    - la mejor toma de cada escena no se repite;
    - las escenas sin material salen en `unmatched`, con qué hacer;
    - `speech` transcribe lo que falte.
  - **`ken_burns` y `picture_in_picture`** (completan 3.7; 52 herramientas):
    - `setClipFrame()` pone el rectángulo de *Tamaño, posición y rotación* en porcentajes, como Shotcut (`0=…;-1=…`), con `fill=1`;
    - Ken Burns: `zoom_in`, `zoom_out`, `pan_left` y `pan_right`, con `amount` y un punto de foco, sin dejar bordes;
    - imagen dentro de imagen: esquina, tamaño y margen; avisa si no hay nada debajo;
    - verificados en la exportación;
    - traducidos ("Efecto Ken Burns", "Imagen dentro de imagen").
  - **`shotcut-generate` (5.5; `scripts/shotcut_generate.py`, nuevo):**
    - servidor MCP aparte y sustituible, solo con la biblioteca estándar;
    - `voice_over`: voces del ordenador (SAPI con PowerShell en Windows, con el texto y la voz por variables de entorno y no dentro del script; `say` en macOS; `espeak-ng` en Linux; `SHOTCUT_TTS` para otro motor);
    - `background_music`: `calm`, `upbeat` o `tense`, sintetizada en Python (un bucle de 4 compases repetido, con fundidos). 30 s tardan 0,7 s. `analyze_audio` mide la animada a 112,1 BPM con confianza 1,0;
    - `list_voices` y `check_setup`; nunca sobrescribe;
    - se instala en `share/shotcut/mcp`, va en las configuraciones de los 4 clientes (`Mcp::generatorsPath`) y *Conectar con Claude* lo añade;
    - `tests/live_generate_smoke.py`: en el CI de Windows con la voz real (`--require-voice`) y en Linux con `tests/media/fake_tts.py`;
    - el chat de la app lo arranca con el análisis (solo con Claude): herramientas `generate_*` (para no chocar con `check_setup`), su propio `StdioMcpClient` y `finishServerTool()` común. Probado con el Claude simulado: «pon música animada debajo» → `generate_background_music` → plan con esa música en A1.
  - **6.4, herramienta:** `run_ai_evals.py --provider openai` (`--base-url` y `--api-key-env`).
    - Usa *chat completions* con `tools`, sin SDK.
    - No ejecuta nada si el turno se corta (`length` o `content_filter`).
    - Si los argumentos no son JSON, responde `INVALID_JSON` como resultado de la herramienta.
    - Las imágenes se describen con palabras.
    - Con una API simulada: 16/16. Con el Claude simulado sigue en 16/16.
  - **Pruebas:**
    - `test_framing.cpp`, 5 casos;
    - `test_stage8_follow_match_verification.py`, 6 casos, con `match_script` real sobre transcripciones en caché;
    - `live_analysis_smoke.py` con `match_script`.
    - Verificado exportando: con `follow`, el sujeto va del 0,50 al 0,62 del ancho y sigue centrado tras el corte; la versión estática lo pierde.
  - **Pendiente:**
    - 6.4 con otras IAs;
    - `run_ai_evals.py` con una clave real (Fox).
  - `ctest` 13/13. `--fast`: **921/921 (exit 0)**. clang-format-14 limpio.

---

## 🚀 Próxima Etapa: Hoja de ruta del editor de vídeo por IA
- **Guía de trabajo:** `docs/ROADMAP_SHOTCUT_AI.md` (el roadmap de Fox), que se hace por entregas con PR:
  - **Entrega 1** (Fase 0 + Fase 1): ✅ es la Fase 9 de `plan.md`.
  - **Entrega UX** (para quien no sabe editar): ✅ es la Fase 10 de `plan.md`.
  - **Entrega 2:**
    - exportar con perfiles YouTube 1080p/4K y borrador, con un método público en `EncodeDock` sobre su `encode()` privado y el progreso con `get_jobs`;
    - transiciones (`AddTransitionCommand`);
    - títulos (clip transparente + filtro de texto);
    - volumen y normalización;
    - marcadores (comandos de `markercommands.h`).
  - **Entrega 3:** ✅ EditPlan v1, con `apply_edit_plan` en C++ como un solo paso de deshacer (Etapa 4).
  - **Entrega 4:** ✅ revisión, subtítulos, reencuadre 9:16 (Etapa 6), velocidad y color (Etapa 7); falta seguir al sujeto.
  - **Entrega 5:** Skill, estilos y plugin de Claude Code.
  - **Entrega 6:** evaluación.
- **Pendiente de Fox:**
  - instalar `Shotcut-AI-Setup.exe`, pulsar *Conectar con Claude* y hacer la **prueba con alguien que no edita** (`docs/guia-principiante.md`);
  - probar el zip de la Entrega 1 en su PC y conectar `shotcut-analysis` (*Copy MCP Configuration*);
  - medir la tarea 1.5 (entrevista de 5 min en menos de 2 min) y aportar material real en `muestras/` (tarea 0.3).
- **Opcional para Windows:** distribuir las fuentes Geist / Geist Mono (OFL). Para igualar al instalador oficial, compilar MLT desde el código con OpenCV, libspatialaudio y movit, más bigsh0t y ntsc-rs, como hace `scripts/build-shotcut-msys2.sh`.

---

## 🛠️ Reglas y Directrices para Agentes de IA

1. **Invarianza de Pruebas:** Cualquier cambio debe mantener los 921 tests en verde (`python tests/run_e2e_tests.py --fast`).
2. **Consistencia Visual:** Usar siempre los tokens de diseño Grafito (Acento Naranja `#FF7A45`, fondo `#0B0C0F`, paneles `#15171C`, bordes `#22252D`).
3. **QML en Tiempo Real:** Las modificaciones en `src/qml/` deben sincronizarse si se prueban en vivo con la instalación local en `C:\Users\Fox\AppData\Local\Programs\Shotcut\share\shotcut\qml\`.
4. **CI del repositorio:** `check-code-format` (clang-format-14 sobre `src/`) y `Check Linux Build` deben quedar en verde. Formatear con `clang-format-14 -i -style=file <archivo>`; los bloques de QSS en línea van entre `// clang-format off` y `// clang-format on` (clang-format 14 no reconoce texto adicional tras `off`).
5. **Toolbars con nombre:** una `QToolBar` creada antes de recibir su `objectName` (p. ej. desde `setupUi()` o `new QToolBar` + `setObjectName()`) conserva los márgenes de la regla genérica `QToolBar`; llamar a `Util::repolish(toolbar)` tras nombrarla. Igual con cualquier widget cuyas reglas `#id` o `[propiedad]` cambien después de pulirse.
6. **Colores del timeline:** los tokens Grafito del timeline viven en las propiedades de `root` en `timeline.qml` (con el interruptor `grafito`); usarlos desde `TrackHead.qml`, `Clip.qml` y `Ruler.qml` como `root.<token>` en lugar de repetir colores.
7. **Pestañas de docks e Inspector:** los estilos de las pestañas de Medios/Inspector dependen de la propiedad `grafitoTabs` que pone `MainWindow::updateDockTabBars()`; si se añade un dock a una columna no hace falta nada más. Los cambios de parámetros de filtros desde widgets C++ deben ir por el filtro actual del `FilterController` (`setCurrentFilter()` + `QmlFilter::startUndoParameterCommand()`/`endUndoCommand()`) para que sean deshacibles y el panel Filtros se mantenga sincronizado, como hace `InspectorWidget::beginEdit()`.
8. **Pruebas con colores renderizados:** para comprobar el color de un píxel, renderizar con `render_1x(widget)` (imagen con `devicePixelRatio` 1), nunca con `widget.grab()`: en Windows con la escala de pantalla al 125 % la imagen de `grab()` no coincide con las coordenadas del widget.
9. **Color de acento:** en hojas de estilo nuevas, escribir el acento como `#FF7A45` (hover `#FF8F61`, pressed `#E66835`, translúcido `rgba(255, 122, 69, a)`): `Util::accentStyleSheet()` lo sustituye. La hoja de la app ya lo hace; una hoja propia de un widget necesita `Util::followAccentColor(widget)` justo después de `setStyleSheet()` (o, en un `DockToolBar`, pasar por `updateStyle()`). Para saber si el tema es Grafito usar `Settings.isGrafito()` (C++) o `application.grafito` (QML), nunca la luminosidad de la paleta.
10. **Herramientas de IA (MCP):** una herramienta nueva se registra en `AiTools::registerTools()` con un esquema JSON cerrado (`"additionalProperties": false`), `readOnly()` o `editing()`, y, si cambia el proyecto, dentro de `edit(tr("..."), ...)` para que sea un solo paso *AI: …*; debe usar el mismo código que la interfaz (métodos de los docks, comandos de deshacer) y nunca abrir diálogos si puede evitarlos. Añadirla a la tabla de `docs/ai-mcp.md` y a `TOOLS` en `tests/test_phase8_ai_mcp_verification.py` (la suite comprueba que coinciden). El servidor debe seguir escuchando solo en local.
11. **Servidor de análisis (`shotcut-analysis`):**
    - solo biblioteca estándar de Python (la suite lo comprueba) y los programas del zip, nunca `pip install`;
    - las herramientas nuevas van en `TOOLS` de `scripts/shotcut_analysis.py` con un esquema cerrado, en la tabla de `docs/ai-analysis.md` y en `ANALYSIS_TOOLS` de `tests/test_phase9_ai_analysis_verification.py`;
    - el trabajo que tarde más de unos segundos va en `JOBS.start()` + `wait_for()`, y sus resultados van a la caché;
    - las respuestas de las dos IA deben ser compactas: ids de medios, sin repetir rutas, listas en lugar de objetos para datos largos.
12. **Para quien no sabe editar (Fase 10):**
    - una receta nueva va en `AiTools::recipes()`, en `REQUIRED_PROMPTS` de `tests/live_mcp_smoke.py`, en `RECIPES` de `tests/test_phase10_ai_beginner_ux_verification.py` y en la tabla *Recetas* de `docs/ai-mcp.md`. La fila se escribe `| Título (`nombre`) |`, porque las filas que empiezan con un nombre entre comillas invertidas cuentan como herramientas en la Fase 8;
    - todo texto nuevo de `AiTools` o `AiAssistantDock` necesita su traducción en `translations/shotcut_es.ts` (la suite lo comprueba);
    - un botón nuevo en la barra superior debe dejar sitio a *Exportar* (ver `adjustMainToolbar()`).
13. **Respeto a la Identidad:** Fox es el creador y usuario principal del proyecto. Mantener siempre un tono colaborativo, profesional y proactivo.
