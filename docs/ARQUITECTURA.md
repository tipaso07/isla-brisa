# Arquitectura

- `core` (C++): mapa, personajes, relaciones y niveles; sin pantalla ni red.
- `firmware`: ESP-IDF + LVGL sobre el núcleo.
- `web`: el mismo núcleo en WebAssembly, creador de personajes y códigos.
- `cloud`: Cloudflare Workers + D1.

El prototipo actual está en JavaScript; sus reglas se pasarán a `core`.

Un jugador y un mundo. El equipo se conecta por wifi de 2.4 GHz.
