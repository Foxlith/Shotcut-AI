# Cómo va Shotcut AI y hacia dónde llevarlo (diciembre 2026)

Análisis del 06/12/2026, pedido por Fox: *«analiza cómo va nuestro programa y planifica mejoras y rutas que podríamos agarrar para mejorarlo a futuro»*. Se basa en:
- el código de `master` (`77bc9aa`, tras el PR #10);
- la app compilada y ejecutada en Linux;
- el historial de CI;
- una comparación con el Shotcut oficial de hoy.

---

## 1. Resumen en una página

**Dónde estamos.** Shotcut AI ya es un Shotcut con otra cara y una IA que edita de verdad:
- **Aspecto:** tema Grafito, línea de tiempo al estilo CapCut, español completo.
- **IA:** 33 herramientas MCP dentro de la app, cada una un paso con nombre que se puede deshacer, más 11 herramientas de análisis de medios (escenas, transcripción, audio, miniaturas).
- **Para quien no edita:** panel *Asistente IA* con *Conectar con Claude* en un clic.
- **Distribución:** instalador de Windows.

En tres meses (sep–nov 2026) se cerraron 11 fases y 10 PR. Hay 821 pruebas automáticas en verde y CI de Linux, formato y Windows.

**Lo que falta para la promesa del proyecto** (*«describe el vídeo y la IA lo edita y lo entrega»*):
1. **La IA no puede exportar.** No hay herramienta de render, así que nunca entrega un vídeo terminado.
2. **No hay plan de edición (EditPlan).** La IA edita clip a clip: lento, caro en contexto y sin un *deshacer* para todo el plan.
3. **No hay bucle de revisión.** La IA no mira su borrador antes de decir «terminado».

**Tres hallazgos nuevos de este análisis:**
- **El Shotcut oficial se movió.** Desde el fork lleva **143 commits más**, entre ellos su propio asistente de IA (*Coproducer*: chat dentro de la app con modelos locales u OpenAI) y un servidor MCP con 4 herramientas de solo lectura. Traer esos cambios hoy cuesta 13 archivos en conflicto (unos 24 bloques). Cada mes que pasa cuesta más.
- **Fallo visible para principiantes.** En español, con un proyecto abierto, **«Exportar» desaparece** con la ventana a 1280 px, y el chip **«IA» ya desaparece a 1366 px**, el ancho de portátil más común. Lo comprobé en la app real.
- **Nada se ha probado aún con una persona real ni en un Windows de verdad.** Todo está verificado en el CI y en Linux. Siguen pendientes la prueba de `docs/guia-principiante.md` (desde el 27/11) y la medición de Whisper en el PC de Fox.

**Recomendación:**
1. Una entrega corta de **arreglos y mantenimiento**: Exportar siempre visible, sincronizar con el Shotcut oficial y publicar una versión por cada fusión, con un botón **«Actualizar»** en las apps instaladas.
2. Seguir el roadmap por la **Entrega 2**, empezando por **exportar** desde la IA.
3. Después, el **EditPlan**.

El chat dentro de la app (sin Claude Desktop) es la gran ruta de producto. Conviene decidirla después de sincronizar, porque el *Coproducer* oficial puede ahorrar la mitad del trabajo.

---

## 2. Estado actual

### 2.1 Lo que está hecho

| Área | Qué hay | Dónde |
|---|---|---|
| Interfaz Grafito | Tema, iconos Lucide, barra superior, visor, línea de tiempo, Medios e Inspector, acentos en vivo (Fases 1–7) | `plan.md` |
| IA en vivo (MCP) | 33 herramientas, un puerto local (127.0.0.1:9999), pasos «AI: …» deshacibles, 7 recetas, WebSocket | `docs/ai-mcp.md` |
| Percepción | `shotcut-analysis`: escenas al fotograma, silencios, LUFS, tempo, Whisper, hojas de miniaturas, caché | `docs/ai-analysis.md` |
| Principiantes | Panel *Asistente IA*, *Conectar con Claude* en un clic, *Lo que cambió la IA* con deshacer por paso | `docs/guia-principiante.md` |
| Línea de tiempo tipo CapCut | Ctrl+B, Q/W, vista previa al pasar el ratón, guía del imán, duración en el clip | `docs/estudio-capcut-linea-de-tiempo.md` |
| Windows | `Shotcut AI.exe` con icono, Python incluido, instalador con acceso directo, idioma que carga y cambia sin molestias | `docs/build-windows.md` |

### 2.2 Números

| Medida | Valor |
|---|---|
| Commits propios desde el fork | 87 (72 en sep, 15 en nov) |
| Código nuevo de IA | `src/ai` 3.600 líneas, panel 530, `scripts/` 3.400 |
| Pruebas | 821 en `run_e2e_tests.py --fast` (26 suites, 12.500 líneas) y 153 comprobaciones QtTest del protocolo MCP |
| CI | Formato, build de Linux con `ctest` y build de Windows con humo en vivo (app, MCP, análisis, lanzador e instalador) |
| Publicación | Repo público, GPL-3.0. **0 releases**: las descargas son artefactos del CI que caducan a los 90 días y piden cuenta de GitHub |
| Uso real | 0 issues abiertos. Sin datos de uso ni pruebas con usuarios |

### 2.3 Salud técnica

- **Bien:** cada fase deja pruebas, documentación y trazabilidad (`plan.md`, `agent.md`), los PR se fusionan con el CI en verde y la invarianza (no perder funciones de Shotcut) se vigila.
- **Mejorable:**
  - **Pruebas que miran el código, no el comportamiento.** La mayoría de las 821 comprueban el texto del código fuente (patrones, nombres, colores). Prueban de verdad el comportamiento el QtTest del protocolo, el puente contra un servidor simulado y el humo en vivo del CI de Windows. Un cambio puede pasar todas las pruebas y aun así romper la app, como el fallo de «Exportar».
  - **Build incremental:** tras cambiar un `.ui`, ninja a veces no recompila el `.cpp` (AUTOUIC). Ya está anotado en `agent.md`.
  - **Documentos desactualizados:** el roadmap aún dice «Entrega 1: PR en revisión» y su sección 2 habla de la versión 26.9.28.

---

## 3. Hallazgos en detalle

### H1. El Shotcut oficial avanza y ya tiene su propia IA

El fork se hizo sobre `ce58962` (21/09/2026). Desde entonces, `mltframework/shotcut` lleva **143 commits** (último: 05/12/2026). Los más relevantes:

| Tema | Commits oficiales | Qué significa para Shotcut AI |
|---|---|---|
| **Coproducer** (03/10 → 31/10) | Panel de chat con IA dentro de la app (QML). Proveedores: servidor local `llama.cpp` (con GPU) o cualquier API compatible con OpenAI. Busca en el foro y en la guía | Un chat dentro de la app sin instalar nada más. Es justo lo que falta a nuestro *Asistente IA*, que depende de Claude Desktop |
| **MCP propio** (18/10) | Servidor *Streamable HTTP* con un puerto por instancia y 4 herramientas: `shotcut_project_inspect`, `shotcut_timeline_summary`, `shotcut_forum_search` y `shotcut_documentation_search` | **Solo lee; no edita.** Nuestras 33 herramientas de edición siguen siendo la ventaja. Puede convivir con nuestro servidor (otro puerto) |
| Correcciones | Supr/Retroceso que borraban en la línea de tiempo sin querer, fotogramas clave, proxies por GPU, codificadores por hardware, capítulos de marcadores, `whisper.cpp` desde MSYS2 | Arreglos que nuestros usuarios no tienen |

**Coste de sincronizar hoy** (fusión de prueba con `git merge-tree`, sin tocar nada):
- 13 archivos en conflicto, con unos 24 bloques;
- los bloques: `mainwindow.cpp/.h` (6), `TrackHead.qml` (4), `Clip.qml` (3), `Track.qml`, `timeline.qml`, `scrubbar.cpp`, `.ts` (2 cada uno), `player.cpp`, `tests/CMakeLists.txt` y `.gitignore` (1 cada uno);
- además, 2 iconos binarios.

Son las zonas que tocaron las Fases 3–11.

**Riesgo de no hacerlo:** cada mes se acumulan más conflictos, y nuestros usuarios se quedan sin los arreglos oficiales.

### H2. «Exportar» e «IA» desaparecen en pantallas comunes

Medido en la app real (español, tema Grafito, con un clip en la línea de tiempo):

| Ancho de la ventana | Chip «IA» | «Exportar» |
|---|---|---|
| 1600 px | ✅ | ✅ |
| 1366 px | ❌ oculto | ✅ |
| 1280 px | ❌ oculto | ❌ **oculto** |

Con el proyecto vacío, a 1280 px se ven los dos. Lo que lo rompe es el texto bajo el título, más largo con un proyecto abierto («1920×1080 · 25 fps · Estéreo · Modificado»).

La Fase 10 prometía un botón IA que nunca dejara fuera a *Exportar*. **En español no se cumple.** Para un principiante, que *Exportar* desaparezca es como quedarse sin terminar el vídeo.

Otros detalles del mismo tipo:
- la pestaña «Lista de reproducción» sale cortada («.ista de reproducció»);
- el menú *Idioma* muestra los nombres en inglés («Spanish»);
- el aviso «Idioma: Español» se corta en ventanas estrechas.

### H3. La IA no puede cerrar el trabajo

- No hay herramienta para **exportar o renderizar**, ni para **títulos**, **transiciones**, **volumen** o **marcadores**.
- Para un encargo como *«haz un reel de 30 s»*, la IA hoy puede montar los clips, pero **no** puede ponerles título ni música bien mezclada, ni entregar el `.mp4`.

Es la Entrega 2 del roadmap, todavía pendiente.

### H4. Falta validar con el mundo real

| Pendiente | Desde | Bloquea |
|---|---|---|
| Prueba con alguien que no edita (`guia-principiante.md`) | 27/11 | Saber si la Entrega UX funciona para su público |
| Medir Whisper con una entrevista de 5 min en el PC de Fox (tarea 1.5) | 28/09 | Cerrar la Fase 1 |
| Material real en `muestras/` (tarea 0.3) | 28/09 | Los *evals* de la Fase 6 |
| Probar en un Windows real lo arreglado en el PR #10 (idioma) | 27/11 | — |

### H5. Distribución

- **Sin releases:** los enlaces caducan (los actuales, el 25/02/2027), piden cuenta de GitHub y no tienen versión clara.
- **Instalador sin firma:** Windows SmartScreen avisará de «editor desconocido».
- **Sin actualizaciones:** se compila con `SHOTCUT_NOUPGRADE`, así que nadie se entera de que hay versión nueva. Fox lo pidió el 06/12: que al actualizar el repositorio, las apps instaladas muestren «Actualizar». Es la Etapa 2.

### H6. La IA depende de instalar otra app

Hoy, para usar la IA, hay que instalar Claude Desktop (o Claude Code) y conectarlo. El *Coproducer* oficial demuestra que el chat puede ir **dentro** de la app.

---

## 4. Rutas posibles

| Ruta | Qué es | A favor | En contra |
|---|---|---|---|
| **A. Editor por IA** (roadmap actual) | Entregas 2–6: exportar, títulos, audio → EditPlan → revisión → Skill y estilos → *evals* | Es la promesa y la diferencia del proyecto; lo oficial no edita con IA | Trabajo largo; sin *evals* cuesta saber si mejora |
| **B. Al día con el Shotcut oficial** | Fusionar upstream ahora y luego cada mes | Arreglos gratis; el *Coproducer* y el MCP oficiales a mano | 1–2 días ahora; vigilar la invarianza |
| **C. Chat dentro de la app** | Un panel de chat que usa nuestras 33 herramientas sin Claude Desktop: con Claude por la API o con un modelo local (`llama.cpp`, como el *Coproducer*) | El mayor salto para quien no edita: abrir la app y escribir | Con Claude hace falta clave de API y cuesta dinero por uso; un modelo local es gratis pero edita peor |
| **D. Producto distribuible** | Releases con versión, instalador firmado, aviso de actualizaciones, página de descarga | Que otros lo usen; enlaces que no caducan | La firma de código cuesta dinero (certificado); poco valor hasta tener usuarios |

**Orden recomendado:** **0 → B → D mínima (releases y botón «Actualizar») → A (Entregas 2 y 3) → C → A (Entregas 4–6).**
- El botón «Actualizar» va pronto porque, una vez instalado, cada mejora llega sola a las apps ya instaladas.
- B va primero porque abarata C y evita que crezcan los conflictos.
- La Entrega 2 va antes que C porque un chat que no puede exportar no termina el trabajo.

### 4.1 Notas técnicas para la ruta C (chat con Claude dentro de la app)

Consultado en la referencia actual de la API de Claude:
- **El conector MCP de la API no sirve aquí.** Solo llega a servidores accesibles desde internet, y el nuestro escucha en `127.0.0.1`. Hay que pasar nuestras herramientas como **herramientas propias** (*tool use*) de la API de Messages y ejecutarlas en la app. Es fácil: ya tienen nombre, descripción y esquema JSON en `src/ai/aitools.cpp`, y se reutiliza la misma función que usa MCP.
- **C++ no tiene SDK oficial.** La app llamaría a `POST /v1/messages` por HTTP (`QNetworkAccessManager`), con el bucle «pedir → ejecutar herramientas → devolver resultados» escrito en la app. Sería más sencillo, y mejor para el usuario, **reutilizar el panel *Coproducer*** (tras la ruta B) y añadirle un proveedor de Claude junto a los de `llama.cpp` y OpenAI.
- **Caché de prompts:** las definiciones de herramientas y las instrucciones (`AITools::instructions()`) van al principio y no cambian. Con la caché, cada turno solo paga completo lo nuevo. Hay que mantener fijos el orden de las herramientas y el texto del sistema; nada de horas ni identificadores en él.
- **Modelos y precios** (referencia de noviembre de 2026; confirmar al implementar):

  | Modelo | Precio (entrada / salida por millón de tokens) | Uso |
  |---|---|---|
  | `claude-opus-5-5` | 4 $ / 20 $ | El recomendado por defecto |
  | `claude-sonnet-5-5` | 2 $ / 10 $ | Más barato |
  | `claude-haiku-5-5` | 0,10 $ / 0,50 $ | Tareas simples |

- **Coste orientativo, sin medir:** cada turno de edición reenvía la conversación (barato si está en caché) y los resultados de las herramientas. Los fotogramas (`get_frame`) son lo más caro. Calculo céntimos por paso y del orden de un dólar o menos por encargo sencillo con Opus. **Hay que medirlo** con los *evals* de la Fase 6 antes de prometer nada.
- **Clave de API:** la escribe el usuario, guardada en el almacén seguro del sistema y nunca en texto plano. Alternativa gratuita: un modelo local con `llama.cpp`, como el *Coproducer*.

---

## 5. Plan propuesto

Cada etapa es una entrega con PR, como hasta ahora. Esfuerzo: **S** (1–2 sesiones), **M** (3–5) o **L** (más de 5).

### Etapa 0 — Arreglos rápidos (S)

- [x] **0.1** *Exportar* nunca se oculta, en ningún idioma ni ancho (≥ 1024 px). Si falta sitio, se acortan primero el subtítulo del proyecto y los textos de *Deshacer/Rehacer*, y el chip IA pasa a ser solo un punto de color.
  - *Acepta si:* una prueba con la app real a 1024, 1280 y 1366 px en español e inglés, con un proyecto abierto, encuentra *Exportar* visible.
  - ✅ Por pasos: se oculta la línea del proyecto; después Deshacer, Rehacer, Tareas y el chip IA se quedan en icono y el selector de espacios se estrecha; al final se oculta el chip IA. Comprobado en español con un clip: a 1600 px se ve todo; a 1366 y 1280, todo menos la línea del proyecto; a 1100, IA como punto; a 1024, *Exportar* sigue ahí.
- [x] **0.2** La pestaña «Lista de reproducción» no se corta. ✅ En español el panel se llama «Medios», como en CapCut; los menús mantienen «Lista de reproducción».
- [x] **0.3** El menú *Idioma* muestra cada idioma en su propia lengua («Español», «Deutsch»). ✅ Con una lista fija, porque `QLocale` añade variantes como «Español de España».
- [x] **0.4** Actualizar el roadmap: estado de las entregas y de la sección 2, y enlace a este análisis.
- [x] **0.5** Una prueba de comportamiento en el CI de Linux: abrir la app bajo Xvfb y pasar `tests/live_mcp_smoke.py`, como ya hace Windows.

### Etapa 1 — Al día con el Shotcut oficial (M), ruta B

- [x] **1.1** Fusionar `mltframework/shotcut` en una rama y resolver los ~24 bloques, conservando todo lo de Grafito (invarianza). ✅ Fusionado hasta `5364ad6` (05/12/2026). Detalle en `agent.md`.
  - *Acepta si:* las 821 pruebas y el CI siguen en verde y se ven en la app las funciones nuevas oficiales (*Coproducer*, MCP de solo lectura, arreglos).
- [x] **1.2** Decidir cómo conviven los dos servidores MCP. Propuesta: el nuestro sigue en el 9999 con las herramientas de edición, y el oficial queda para el *Coproducer*. Documentarlo en `docs/ai-mcp.md`.
- [x] **1.3** Rutina mensual: fusionar el oficial cada mes en una rama `sync/upstream-AAAA-MM`. ✅ `.github/workflows/sync-upstream.yml`, el día 3 de cada mes: abre un PR si la fusión no tiene conflictos, o un issue con los archivos si los tiene.

### Etapa 2 — Releases y botón «Actualizar» (M), ruta D mínima

Pedido por Fox el 06/12/2026: *«que cuando yo actualice la app desde el repositorio, en las apps ya bajadas al escritorio me aparezca actualizar»*.

Shotcut ya trae un comprobador de versiones:
- `showUpgradePrompt()` y `onUpgradeCheckFinished()` en `src/mainwindow.cpp`;
- los ajustes `checkUpgradeAutomatic` y `askUpgradeAutomatic`.

Hoy está desactivado (`-DSHOTCUT_NOUPGRADE`) porque consulta `check.shotcut.org`, la web del Shotcut oficial. El plan es que consulte nuestro repositorio:

- [x] **2.1 Una release por cada fusión en `master`.**
  - El workflow de Windows, al compilar `master`, crea una *GitHub Release* `vAA.MM.DD.N` (N = número de run) con `Shotcut-AI-Setup.exe` y el zip.
  - Las notas salen del PR fusionado.
  - La versión lleva un cuarto número porque hoy dos builds del mismo día salen con la misma versión (`26.12.6`).
  - Los enlaces son fijos y públicos, sin cuenta de GitHub y sin caducidad.
- [x] **2.2 La app pregunta a GitHub si hay versión nueva.**
  - Consulta `https://api.github.com/repos/Foxlith/Shotcut-AI/releases/latest` al arrancar (como mucho una vez al día) y compara `tag_name` con la versión instalada (`QVersionNumber`).
  - Solo hace esa petición: no envía datos del usuario.
  - Se puede apagar en *Ajustes*. Se reutiliza el código de Shotcut cambiando la URL y la lectura del JSON.
- [x] **2.3 Botón naranja «Actualizar» en la barra superior** cuando hay versión nueva, junto a *Exportar* (respetando la 0.1). Al pulsarlo, un diálogo muestra la versión y las novedades y ofrece **Actualizar ahora**:
  - descarga `Shotcut-AI-Setup.exe` de la release con barra de progreso;
  - comprueba su SHA-256 con el `digest` que publica GitHub;
  - guarda los cambios sin guardar como en el cambio de idioma (`restartForLanguage()`, autoguardado sin preguntas);
  - lanza el instalador en modo silencioso y cierra la app. El instalador ya tiene `AppMutex` y `CloseApplications`, y el mismo `AppId` actualiza encima sin desinstalar;
  - al terminar, el instalador vuelve a abrir Shotcut AI.

  Con la versión portable (zip), el botón abre la página de la release.
- [x] **2.4 Pruebas.**
  - En el CI: instalar la versión N, publicar una N+1 de prueba y comprobar que la app la detecta. La consulta a GitHub se simula con un servidor local.
  - En el PC de Fox: el botón aparece tras una fusión y la actualización conserva el proyecto.

*Acepta si:* Fox fusiona un PR, y una app instalada antes muestra «Actualizar» al abrirse; tras pulsarlo, vuelve abierta, en la versión nueva y con su proyecto.

✅ Hecho:
- `src/updatecheck.cpp`, con 7 casos QtTest;
- botón, menús y descarga en `mainwindow.cpp`;
- `[Run]` con `Check: IsUpdate` en `shotcut-ai.iss`;
- paso *Publish the release* en el workflow.

Probado en la app real con un servidor local que imita a GitHub:
- aparece *Actualizar*;
- el diálogo, en español, explica qué pasará;
- la descarga se comprueba y una alterada se rechaza («no coincide con la publicada»);
- si el instalador no se puede abrir, el proyecto sigue intacto.

La primera release se publicará al fusionar este trabajo en `master`. Desde esa versión, las copias instaladas avisarán de las siguientes; la que Fox tiene hoy no sabe buscar actualizaciones.

### Etapa 3 — La IA termina el trabajo (L), Entrega 2

- [x] **3.1** `export_video` con perfiles `youtube_1080p`, `youtube_4k` y `borrador_rapido`. Usa los trabajos de exportación de Shotcut, informa del progreso y devuelve la ruta del archivo.
- [x] **3.2** Transiciones (fundido cruzado y corte).
- [x] **3.3** Títulos con estilo (filtro de texto).
- [x] **3.4** Volumen y normalización (−14 LUFS).
- [x] **3.5** Marcadores.
- *Acepta si:* con `sc.py`, la IA monta 3 clips con un título, un fundido y música normalizada, y exporta un `.mp4` que se reproduce bien.
- ✅ 8 herramientas nuevas (41 en total): `export_video`, `get_jobs`, `add_transition`, `add_title`, `set_volume`, `normalize_audio`, `add_marker` y `list_markers`. Comprobado en la app real:
  - un fundido de 1 s entre dos clips: 6 + 4 s quedan en 9 s;
  - los títulos «Verano 2026» (centro, con fondo) y «Sígueme para más» (abajo) se ven en el vídeo;
  - volumen −6 dB, normalización a −14 LUFS y un marcador;
  - un borrador MP4 de 640×360 con H.264/AAC de 10 s, que `get_jobs` siguió de *running* a *done*.

  La prueba en vivo del CI hace fundido, título, volumen y marcador, y los deshace.

### Etapa 4 — EditPlan (L), Entrega 3

- [x] **4.1** Esquema EditPlan v1 y validador con errores que la IA sepa corregir.
- [x] **4.2** `apply_edit_plan` como **un solo** paso deshacible.
- [x] **4.3** `export_edit_plan`.
- [x] **4.4** `dry_run`.
- [x] **4.5** Mínimo de 5 *evals* (adelantar parte de la Fase 6) para medir si el plan edita mejor que clip a clip.

### Etapa 5 — Chat dentro de la app (M–L), ruta C

- [x] **5.1** Decidir el proveedor (ver §6, decisión 2).
- [x] **5.2** Proveedor de Claude en el panel de chat (*Coproducer* fusionado o panel propio): bucle de herramientas con las 33 de la app y las de análisis, caché de prompts, clave guardada de forma segura y cada paso en *Lo que cambió la IA*.
- [x] **5.3** Modo local con `llama.cpp` para quien no quiera pagar ni conectarse.
- *Acepta si:* una persona sin Claude Desktop pide en el chat *«quita los silencios y exporta»* y obtiene el vídeo, con cada paso deshacible.
- **Hecho (dic. 2026):** decisión 2 = los dos, Claude por defecto. El panel *Coproducer* tiene el proveedor Claude (API de Mensajes, *streaming*, caché de prompts, clave cifrada en Windows) con las 43 herramientas de edición ejecutadas en la app, y el modelo local o OpenAI compatible con 15 básicas. Probado en la app real con una API simulada: «quita los silencios y exporta» → `get_state`, `apply_edit_plan` con exportación, borrador MP4 de 7 s y un solo *deshacer*. Falta la prueba con una clave real (Fox).

### Etapa 6 — Revisión, estilos y calidad (L), Entregas 4–6

- [x] Bucle de revisión (`render_preview`, `review_timeline`, lista de comprobación). Además, `get_frame` justo después de `seek` ya da el fotograma nuevo.
- [x] Subtítulos con estilos (`add_subtitles`; estilos `classic`, `bold`, `boxed` y `minimal`, compartidos con `add_title` y el EditPlan).
- [x] Reencuadre a 9:16 (`reframe_vertical`: copia vertical centrada; seguir al sujeto queda pendiente).
- [x] Skill `editor-video` y estilos (`ai/plugin`: Skill, *brief*, 6 estilos y plugin de Claude Code).
- [x] Conjunto completo de *evals* con rúbrica (15 encargos, `ai/evals/RUBRICA.md` y `scripts/run_ai_evals.py`, que hace que Claude los ejecute solo).
- **Falta (Fox):** ejecutar `run_ai_evals.py` con una clave real, con y sin `--without-plan`, para medir si el plan edita mejor con un modelo de verdad.

### Etapa 7 — Velocidad y color (M)

Los puntos 3.6 y 3.8 de la hoja de ruta.

- [x] `set_clip_speed`: cámara lenta y acelerado como el campo *Velocidad* de las *Propiedades*. Usa el mismo trozo del archivo, conserva los filtros y hace *ripple*.
- [x] `speed_ramp`: rampa de velocidad en tramos cortos. Funciona con cualquier archivo; *Time Remap* rechaza los que tienen B-frames, que son la mayoría de los de móvil, y en ese caso abre un diálogo.
- [x] `adjust_color`: brillo, contraste, saturación, temperatura y LUT 3D, en un clip o en todo el vídeo.
- [x] Encargo de evaluación 16, «cámara lenta en blanco y negro»: con el plan, 16/16.
- [x] EditPlan: `speed`, `keep_pitch` y `grade` en los clips. `export_edit_plan` devuelve la velocidad.
- ✅ Comprobado en la app real con un vídeo contador de fotogramas:
  - la rampa muestra los fotogramas previstos (96 a los 5 s, 144 a los 10,2 s);
  - −100 de saturación da blanco y negro;
  - 3000 K calienta la imagen (R−B de −8 a +95);
  - la LUT de prueba invierte los colores y se quita.

  La prueba en vivo del CI lo comprueba y lo deshace. Arreglado de paso: poner un entero donde un filtro tenía una fracción (0 sobre 0,125) no cambiaba nada.

### Etapa 8 — Seguir al sujeto y asignar escenas (M)

- [x] `reframe_vertical` con `follow`: el encuadre 9:16 de cada clip sigue a su sujeto.
  - Sin modelo de visión: se fija en lo que se mueve, el tono de piel y el detalle (`src/ai/framing.*`, con 7 pruebas unitarias).
  - Se mueve como lo haría un cámara: con zona muerta, paneo limitado y salto solo en los cortes, cuyo fotograma busca por bisección.
  - Escribe fotogramas clave en el *Tamaño, posición y rotación* de cada clip, que se pueden retocar.
- [x] **Arreglo importante:** desde la Etapa 6, la copia vertical **exportada** no llenaba el cuadro. Con `fill=0`, MLT deja la imagen en su tamaño original; la vista previa no lo mostraba, que fue con lo que lo comprobé entonces. Ahora el rectángulo cubre el cuadro con `fill=1`.
- [x] `match_script` (5.4) en `shotcut-analysis`: qué toma va en cada escena del guion, con su razón.
- [x] `ken_burns`: zoom o paneo lento, sobre todo en fotos.
- [x] `picture_in_picture`: un clip pequeño en una esquina sobre el de debajo.
- Las dos completan el punto 3.7 y son 52 herramientas en total.
- [x] `shotcut-generate` (5.5): un servidor MCP aparte y sustituible.
  - `voice_over` usa las voces del ordenador, sin Internet.
  - `background_music` crea música libre de derechos.
  - Se instala y se configura con los demás.
  - El CI de Windows lo comprueba con la voz real de Windows.
- [x] 6.4, herramienta: `run_ai_evals.py --provider openai` ejecuta los 16 encargos con cualquier API compatible con OpenAI.
  - Usa solo la biblioteca estándar.
  - Con una API simulada da 16/16 y responde bien a argumentos que no son JSON.
  - Falta ejecutarlo con claves reales (Fox).
- ✅ Verificado en la exportación real:
  - con un vídeo de prueba (una persona que cruza el plano y un corte a otro plano), la versión estática pierde al sujeto y la que sigue lo mantiene en el centro (0,50–0,62 del ancho), también tras el corte;
  - `match_script` acierta en un guion de 5 escenas (frase dicha, nombre de archivo, descripción) y señala la que no tiene material;
  - en la exportación, la imagen dentro de imagen sale en la esquina y el Ken Burns acerca la foto ×1,4 hacia el punto pedido.

### Siempre, en paralelo

- **Fox:**
  - la prueba con alguien que no edita;
  - medir Whisper;
  - material en `muestras/`;
  - probar cada instalador nuevo en su PC.
- **Cada entrega:**
  - pruebas que ejecuten la app, no solo leer el código;
  - captura de la app real en el PR.

---

## 6. Decisiones que necesita Fox

1. **¿Sincronizamos con el Shotcut oficial (Etapa 1)?** Recomendado: sí, antes de que crezcan los conflictos.
2. **El chat dentro de la app: ¿con Claude por la API (de pago, edita mejor), con un modelo local (gratis, más limitado) o con los dos?** Recomendado: los dos, Claude por defecto si hay clave.
3. **¿Publicamos una release pública por cada fusión en `master` (Etapa 2)?** Es lo que hace posible el botón «Actualizar». El repo ya es público y GPL-3.0.
4. **¿Firmamos el instalador?** Cuesta un certificado de pago; se puede dejar para cuando haya usuarios.
5. **¿Nombre e imagen propios?** Hoy se llama «Shotcut AI». Antes de difundirlo, conviene comprobar con Meltytech las condiciones de uso del nombre Shotcut y cumplir la GPL-3.0 al distribuir (el código ya es público).

---

## 7. Cómo sabremos si mejora

| Medida | Hoy | Meta |
|---|---|---|
| Encargos de prueba que la IA completa con vídeo exportado | 0 (no puede exportar) | ≥ 4 de 5 tras la Etapa 4 |
| Tiempo de un principiante para su primer vídeo con la IA (guía) | Sin medir | < 10 min |
| *Exportar* visible a 1024–1920 px, en español e inglés | No (falla a 1280 px) | Siempre |
| Commits oficiales sin traer | 143 | < 30 (sincronizar cada mes) |
| Descargas con enlace fijo | 0 releases | 1 release por entrega |
| Pruebas que ejecutan la app | Solo humo en Windows | Humo en Linux y Windows, y *evals* |
