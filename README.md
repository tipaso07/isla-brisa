# Isla Brisa (nombre provisional)

Juego original de vida en una isla, para una placa Waveshare ESP32-S3-Touch-LCD-3.5B y para web.

## Probar el prototipo
`python web/build.py` genera `web/dist/isla.html`, que usa el núcleo en WebAssembly (requiere `pip install ziglang pillow`; los sprites de LimeZu, que no están en el repo, van en `assets/`). Ábrelo en un navegador. Usa gráficos de relleno.

`web/index.html` es el primer boceto del mapa, solo en JavaScript.

## Cómo probar esta fase

- Al crear al vecino eliges nombre y apariencia, no ropa. Todos empiezan con el mismo conjunto. En la visita, **Regalar** añade una prenda solo al armario de ese vecino y **Vestimenta** permite ponérsela. **Comida** usa la despensa compartida. Cada día de juego se repone una unidad de lo agotado hasta que se integre la tienda.
- Toca a un vecino en la isla o dentro de una casa. La visita pausa el mundo y encuadra su entorno. **Acciones** abre Comida, Vestimenta y Objeto. **Regalar** ofrece ropa nueva y comida, cada una con su dibujo. El nombre y los rasgos se cambian desde **Editar** en la bandeja de vecinos. Las preocupaciones, peleas y confesiones se atienden al tocar el aviso «te necesita». Esc / B vuelve un paso; en interiores también se sale tocando el tapete.
- El estómago muestra la saciedad (100 % = lleno). Cada vecino descubre sus propios favoritos al probar platos que le gustan. Sus tres relaciones más cercanas aparecen por orden de amistad; no se rellenan con desconocidos.
- El guardado 8 importa los formatos 6 y 7. Los gustos ya probados se registran a partir de esta versión. Haz una copia de tu partida antes de volver a una versión anterior.
- Para componer los personajes por capas, coloca los paquetes originales extraídos en `resources/` junto a la carpeta del repositorio, o define `ISLA_BRISA_RESOURCES` antes de compilar. Los demás gráficos se siguen leyendo desde `assets/`. No publiques las imágenes ni el HTML compilado que las incluye.
- Doble toque en terreno libre para cambiar el zoom. En el editor, el suelo (agua, arena, tierra, camino) se pinta con cada toque; para edificios y objetos, toca el destino y confirma; al mover, primero elige el objeto. Cancelar no modifica la isla.

### Controles web

| Acción | Mando estándar del navegador | Teclado |
|---|---|---|
| Mover el cursor o el foco | Cruceta o palanca izquierda | Flechas |
| Elegir / volver un paso | A / B | Enter / Esc |
| Abrir o cerrar menú | Start | M |
| Vecinos / editor | X / Y | X / Y |
| Alternar paleta y mapa / deshacer en el editor | X / Y | X / Y |
| Cambiar vecino en su pantalla | L1 / R1 | Q / E |
| Alejar / acercar | L2 / R2 | − / + |

En edición, elige un material y pulsa X para pasar al mapa. A muestra la vista previa; A otra vez confirma. B cancela. Para escribir un nombre con el mando, selecciona el campo y pulsa A. El modelo físico y el firmware aún necesitan pruebas.

## Carpetas
| Carpeta | Contenido | Estado |
|---|---|---|
| `web/` | Versión web sobre el núcleo y primer boceto | Jugable |
| `core/` | Reglas del juego en C++ | Mapa, personajes, relaciones y guardado |
| `firmware/` | Pantalla y controles en la placa | Pendiente |
| `cloud/` | Códigos y guardado (Cloudflare) | Pendiente |
| `assets/` | Sprites locales, no se suben | Pendiente |
| `docs/` | Plan, arquitectura y diseño | Inicial |
