# core

Reglas del juego en C++17, sin pantalla ni red. Cubre mapa, construcción, rutas, deshacer, experiencia, niveles, personajes, comida, preocupaciones, amistades, parejas, peleas, noticias, viajes, platos nuevos, códigos de personajes, tiempo sin jugar y guardado.

```sh
cmake -S core -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

`Game` une `Map` y `Town`: mueve a los personajes, los hace conversar, suma la experiencia y guarda o carga la partida como texto. 60 `tick()` son una hora de juego.

Pendiente: compilación con ESP-IDF.
