# Isla Brisa (nombre provisional)

Juego original de vida en una isla, para una placa Waveshare ESP32-S3-Touch-LCD-3.5B y para web.

## Probar el prototipo
`python web/build.py` genera `web/dist/isla.html`, que usa el núcleo en WebAssembly (requiere `pip install ziglang pillow`; los sprites de LimeZu, que no están en el repo, van en `assets/`). Ábrelo en un navegador. Usa gráficos de relleno.

`web/index.html` es el primer boceto del mapa, solo en JavaScript.

## Cómo probar esta fase

- Todos empiezan con el conjunto Inicial. En la visita, **Regalar → Vestimenta** entrega una prenda sin ponérsela. **Acciones → Vestimenta** permite cambiar entre las que ya son suyas. La ropa que se quita vuelve a su armario, no a la despensa ni a otro vecino.
- **Regalar → Comida** transfiere una porción a la reserva del vecino (hasta tres). Comerá la más antigua al tener hambre, o puedes servírsela antes en **Acciones → Comida**. Ese menú también permite darle de comer directamente desde la despensa de la isla. Se respeta el límite diario en ambos casos.
- **Menú → Vecinos → Editar** abre la galería a pantalla completa. Elige al vecino y cambia nombre, fecha de nacimiento, género, piel, ojos, pelo, personalidad y preferencias románticas. Guardar aplica todo junto; Cancelar descarta el borrador. No se modifican ropa ni vínculos. Usa Q/E o L1/R1 para pasar de página o pestaña y las flechas para ajustar valores.
- Toca a un vecino en la isla o dentro de una casa. La visita pausa el mundo y encuadra su entorno. **Acciones** abre Comida, Vestimenta y Objeto. Las preocupaciones, peleas y confesiones se atienden al tocar el aviso «te necesita». Esc / B vuelve un paso; en interiores también se sale tocando el tapete.
- El estómago muestra la saciedad (100 % = lleno). Cada vecino descubre sus propios favoritos al probar platos que le gustan. Sus tres relaciones más cercanas aparecen por orden de amistad; no se rellenan con desconocidos.
- El guardado 11 lee los formatos 6 a 10. Conserva los platos ya probados, incluidas recetas, y el turno de una visita en curso. La edad se calcula con la fecha local del dispositivo. Como antes no se conocía el cumpleaños, se toma el 1 de enero del año correspondiente a la edad guardada en v9 (20 años en v6–8). Corrige la fecha provisional en **Vecinos → Editar → Datos**. Haz una copia antes de actualizar: las versiones anteriores no leen este formato.
- Los códigos de creación IB3 incluyen la fecha de nacimiento. Los IB2 siguen siendo válidos, sin fecha. Comparte el código solo si quieres compartir también estos datos.
- Cada vecino decide si le gusta un plato al **comerlo por primera vez**. Cocinarlo o regalarlo no adelanta la respuesta. Las recetas tienen un sabor propio. En la lista de comida aparece el resultado ya descubierto; «Neutral» no significa «sin probar». No cambia al editar al vecino ni al recargar.
- Los vecinos siguen su rutina aunque estés en el mapa o en otra habitación. De día pasan más tiempo fuera que en casa. De noche vuelven a dormir. Al reabrir se simulan hasta 72 horas reales completas, incluidas caminatas y visitas. Observar una casa no inicia ni reinicia el saludo.
- En **Apariencia**, el paquete completo de adultos permite elegir entre 9 bases, 7 variantes de ojos y 29 peinados con 6 o 7 tonos según el corte. La ropa se cambia desde la ficha del vecino.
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
