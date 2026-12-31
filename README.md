# Isla Brisa (nombre provisional)

Juego original de vida en una isla, para una placa Waveshare ESP32-S3-Touch-LCD-3.5B y para web.

## Probar el prototipo
`python web/build.py` genera `web/dist/isla.html`, que usa el núcleo en WebAssembly (requiere `pip install ziglang pillow`; los sprites de LimeZu, que no están en el repo, van en `assets/`). Ábrelo en un navegador. Usa gráficos de relleno.

`web/index.html` es el primer boceto del mapa, solo en JavaScript.

## Carpetas
| Carpeta | Contenido | Estado |
|---|---|---|
| `web/` | Versión web sobre el núcleo y primer boceto | Jugable |
| `core/` | Reglas del juego en C++ | Mapa, personajes, relaciones y guardado |
| `firmware/` | Pantalla y controles en la placa | Pendiente |
| `cloud/` | Códigos y guardado (Cloudflare) | Pendiente |
| `assets/` | Sprites locales, no se suben | Pendiente |
| `docs/` | Plan, arquitectura y diseño | Inicial |
