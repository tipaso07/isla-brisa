# core

Reglas del juego en C++17, sin pantalla ni red. Hoy cubre mapa, construcción, rutas, deshacer, experiencia y niveles.

```sh
cmake -S core -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Pendiente: personajes, relaciones, límites diarios, guardado y compilación a WebAssembly y ESP-IDF.
