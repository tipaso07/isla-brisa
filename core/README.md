# core

Reglas del juego en C++17, sin pantalla ni red. Hoy cubre mapa, construcción, rutas, deshacer, experiencia, niveles, personajes, comida, preocupaciones, amistades, parejas, peleas, noticias y tiempo sin jugar.

```sh
cmake -S core -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

`Map` y `Town` aún son independientes: quien los use avisa cuando dos personajes están juntos (`chat`) y suma `takeXp()` al mapa.

Una hora de `Town` equivale a una hora de juego.

Pendiente: unir ambos, guardado y compilación a WebAssembly y ESP-IDF.
