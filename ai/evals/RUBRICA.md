# Rúbrica de los encargos de prueba

Cada encargo de `ai/evals/*.json` es una petición en palabras normales con comprobaciones automáticas. Esta rúbrica dice cómo se puntúa un resultado. Sirve para tres cosas:
- los planes de referencia (`scripts/run_edit_plan_evals.py`);
- un plan escrito por una IA (`--grade`);
- una IA que edita sola (`scripts/run_ai_evals.py`).

## Puntuación (0–2 por criterio, 12 en total)

| Criterio | 2 | 1 | 0 | Comprobación automática |
|---|---|---|---|---|
| **Duración** | Dentro del margen pedido | Se pasa o se queda corta hasta un 10 % | Más de un 10 % fuera | `duration` |
| **Respeta el encargo** | Los clips, tramos y textos pedidos, en orden | Falta o sobra un elemento | Otro montaje | `clips`, `segments`, `text`, `markers` |
| **Cortes limpios** | Sin negros, sin cortes de menos de 0,4 s, fundidos donde se piden | Un aviso de `review_timeline` | Un error de `review_timeline` (negro) | `crossfades`, `fades`, `tool: review_timeline` |
| **Audio correcto** | Volumen y sonoridad pedidos; la música termina con el vídeo y con fundido | Un valor fuera de margen | Música encima de la voz o cortada de golpe | `music`, `loudness` |
| **Subtítulos y textos** | Legibles (≥ 1,5 s, ~3 palabras/s), en su sitio y con el estilo pedido | Uno corto o fuera de sitio | Ilegibles o tapan lo importante | `text` (con `style`), revisión con `render_preview` |
| **Estética del estilo** | Ritmo, transiciones y textos del estilo (`ai/plugin/skills/editor-video/estilos`) | Mezcla estilos | Ignora el estilo | Manual o con un juez (ver abajo) |

- **Aprobado:** todas las comprobaciones automáticas en verde y al menos 9 de 12.
- **Eficiencia** (no puntúa, se informa): llamadas a herramientas, pasos de deshacer, tokens y tiempo. Con el plan de referencia son 16 llamadas para los 16 encargos; clip a clip, 30 para los 5 que tienen esa versión.

## Cómo revisar lo que no es automático

1. `python scripts/run_edit_plan_evals.py --media-dir DIR --save-dir resultados` guarda, por encargo, el plan (`.plan.json`) y una hoja de contactos (`.jpg`).
2. Mira la hoja de contactos con la tabla de arriba (estilo y textos).
3. Para usar un juez automático, dale a Claude el encargo, la hoja de contactos y el plan, y pídele la puntuación de esta tabla con una línea de motivo por criterio.

## Otras IAs (6.4)

- Cualquier IA que hable MCP (Claude Desktop, Claude Code, OpenCode, Antigravity…) puede hacer los encargos.
- `run_edit_plan_evals.py --grade plan.json --task id` puntúa el plan que escriba.
- `run_ai_evals.py` lo hace solo con Claude; `--without-plan` compara el mismo modelo editando clip a clip.
