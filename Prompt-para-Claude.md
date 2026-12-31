# Isla Brisa | Guía de implementación por fases

Quiero una pequeña comunidad en movimiento, con una interfaz discreta que deje ver a los vecinos. Trabaja sobre la versión del repositorio que tengas disponible, sin asumir acceso a mi PC. Esta guía describe el objetivo, no una lista de tareas ya terminadas.

## Punto de partida para retomar con pocos créditos

**Primero confirma si se aplicó el avance.** No tienes acceso a mi PC. El trabajo se hizo en una copia aparte: un MD en GitHub no demuestra que el código se haya subido. Comprueba si existen `web/tests/selection.cjs`, `function personAt(` en `web/app.js` y el arranque de 24 × 16 en `core/src/map.cpp`. Si falta alguno, dime cuál y espera a que te comparta esa parte. No reconstruyas los cambios ni sobrescribas lo que sí está. Si están los tres, lee solo este resumen y las secciones necesarias de la siguiente tarea.

| Fase | Avance en la copia de trabajo | Lo que falta verificar o completar |
| --- | --- | --- |
| 1. Selección | Se separó la selección de la simulación y del guardado. La detección usa la posición visible y el orden de dibujo. Hay pruebas para tap, zoom, arrastre y pinza. | Prueba manual en navegador con sprites reales. No des por medida una posible pausa adicional. |
| 2. Isla | Mar, borde de playa y zoom sin botones permanentes. Nuevo plano de 24 × 16 con tres casas, tienda, plaza, bancas y árboles. Crecimiento a 30 × 20 y 40 × 30. | Comprobar el nuevo motor y la interfaz juntos. Revisar costa al crecer, árboles, puertas y posiciones con los PNG locales. |
| 3. Interfaz | Flecha, barra Guardar / Lápiz / Retrato, vecinos en horizontal, pensamientos contextuales y algunos atajos del mando. | Falta el flujo completo en pantalla: gestionar/editar vecinos, editor por categorías con vista previa, mover, accesibilidad y navegación de todas las pantallas solo con mando o táctil. |
| 4. Visitas | Ya hay lógica social y movimientos interiores en el proyecto base. | Vincular la escena a la conversación real, con turnos y reacciones, no solo cercanía o iconos. |
| 5. Progreso | Hay bases en el mapa para una plaza especial, diseños, vales, premios y reubicación. | Integrar el motor, la API WebAssembly, la interfaz y el guardado. Aún no hay ciclo completo de reclamar regalo, comprar y construir. |

**Primera tarea pendiente: validar e integrar las fases 1 y 2.** Antes de añadir funciones, revisa el contrato entre el mapa C++, `web/wasm_api.cpp` y `web/app.js`. En particular, la plaza tiene un tipo nuevo y el renderizador y la detección de toques no pueden asumir que todos los tipos ya existen en el catálogo del editor. Dibuja la plaza desde el primer nivel, sin convertirla en una casa, una tienda ni una fuente decorativa duplicable. Protege la plaza de borrado y evita que elegir un gráfico inexistente detenga el dibujo. Revisa los nombres de las propiedades del estado, el guardado y los accesos a cada casa. Si la estructura de guardado cambió, cambia la versión y evita sobrescribir automáticamente una partida incompatible. Autorizo empezar de nuevo mi partida de prueba.

- **Pruebas previas:** pasaron siete pruebas JS con entrada y pantalla simuladas. La prueba de selección de 70 pasos usó el WASM anterior; no acredita el mapa nuevo. Las cuatro suites C++ pasaron en compilación nativa. No se completó la compilación del nuevo WASM por un fallo del entorno Zig. Ninguna de esas pruebas acredita el funcionamiento real en la placa, el mando ni la apariencia de las hojas de sprites.
- **Para validar:** si puedes ejecutar comandos, prueba `node --test web/tests/selection.cjs`, las pruebas del núcleo y `python web/build.py`. No reutilices el WASM anterior como prueba de esta versión. En una partida nueva verifica que el juego abra con tres vecinos, que la plaza sea visible, que no salten al seleccionarlos y que guardar y volver a cargar conserve la partida. Si no puedes ejecutar, deja la prueba para mi PC.
- **Ahorra créditos:** completa primero la integración anterior. Después continúa por fases si puedes editar y verificar. En modo chat entrega un solo parche acotado por respuesta. No vuelvas a analizar todos los archivos ni enumeres los gráficos. No hagas commit, push ni publicación. Si recibes una copia más reciente, manda el código comprobado sobre este resumen.

## Antes de tocar código

1. Trabaja en orden de la fase 1 a la 5. Lee primero estas instrucciones, el avance si existe y la fase pendiente. Confirma los hallazgos contra el código actual. No repitas una fase verificada. Si el último mensaje o archivo de progreso indica una tarea concreta, retoma desde ahí.
2. **Si puedes editar y ejecutar**, implementa los cambios, prueba cada fase y continúa con la siguiente sin esperar aprobación. Conserva los cambios ajenos. No publiques, hagas push, mezcles ramas ni hagas cambios en la cuenta por tu cuenta. Si el entorno ofrece una rama de trabajo, déjame los cambios ahí para revisión.
3. **Si solo puedes leer el código o responder por chat**, entrega los cambios concretos de una fase por respuesta en un diff unificado aplicable desde la raíz, con rutas relativas e instrucciones breves de prueba. No digas que editaste o ejecutaste algo que no hiciste. Antes de abordar la fase siguiente, espera a que te confirme que apliqué el parche para que no trabajes sobre una versión anterior. Si no ves el código, pide solo los archivos imprescindibles para el paso actual; para la fase 1 empieza con `web/app.js`.
4. Resume el progreso al cerrar cada fase: lo implementado, prueba realizada, qué falta comprobar en mi equipo y siguiente paso. Si tienes permiso de edición usa `AVANCE-CLAUDE.md` para ese resumen breve, sin copiar esta guía. Si no, entrega el resumen en el chat para retomar. Si el tiempo es limitado, termina y prueba una corrección antes de empezar otra. No hagas un rediseño masivo.
5. Mi partida de prueba antigua se puede reiniciar si cambia el mapa o el formato. No dediques tiempo a una migración compleja. No borres datos del navegador ni del repositorio: si un formato antiguo ya no se puede leer, ofrece empezar otra partida con un aviso. Mantén el guardado y la carga de nuevas partidas.

## Código y gráficos disponibles en GitHub

- Trabaja en la versión compilable: `web/app.js`, `web/template.html`, `web/art.py`, `web/wasm_api.cpp` y `core/` según corresponda. `web/index.html` es un boceto anterior. Conserva reglas y progreso en C++; la web gestiona entrada, cámara, animaciones y presentación. No edites el HTML generado.
- Los gráficos de LimeZu (Modern Exteriors e Interiors) están solo en mi PC. En Git, `assets/` contiene las instrucciones, no los PNG. No busques carpetas fuera del repositorio. No me pidas los paquetes completos, no descargues sustitutos externos ni cambies `.gitignore`. No subas gráficos ni HTML con imágenes incrustadas. Mantén los créditos.
- Conserva la carga de imágenes originales al compilar con mis archivos. Sin PNG usa el modo de gráficos simples existente para implementar y probar toda la lógica y la interfaz. La falta de arte no bloquea el movimiento, rutas, cámara, mar, diálogos, guardado ni editor. No inventes coordenadas de una hoja que no puedas ver ni afirmes que validaste los sprites reales.
- Usa las referencias de `web/art.py` y los grupos de 16 × 16 de terrenos, plaza, camping, jardines, construcciones e interiores. El árbol joven actual mide 32 × 43 píxeles visibles. Para la plaza considera la variante de Camping `Tree_97` (hoja 64 × 80), sin deformarla a 2 × 3. Si no existe en la compilación, conserva el árbol actual. La copa puede sobresalir si se ordena por la base del tronco y no tapa puertas ni vecinos. Revisa los recortes de las casas, la fachada de la tienda, la taza del café y la pieza de casa de árbol usada para el taller. No sustituyas gráficos a ciegas.
- Para los pensamientos, prioriza la frase contextual; deja el icono como complemento opcional. Para cualquier gráfico que no puedas verificar, anota el identificador, qué revisar y la prueba local que debo hacer. No dupliques miles de imágenes, no incluyas rutas privadas y conserva la cuadrícula, la transparencia y el escalado sin suavizado.

## 1. Corregir el movimiento y la selección antes de cambiar el diseño

En la versión revisada, tap() llama a save() y refresh() incluso al seleccionar. refresh() ejecuta track() aunque no haya ocurrido otro tick. La segunda lectura de la misma posición pisa el origen de la animación de todos los vecinos. Además, tap() compara la posición final de la cuadrícula, no el cuerpo que se está viendo.

1. Separa actualización de la simulación, lectura de estado, interpolación, dibujo, selección y guardado. Solo un nuevo paso real debe iniciar un tramo de movimiento. Inicializa bien al cargar y al entrar/salir. No consultes isla_state() para operaciones de interfaz: además consume noticias. No escribas en almacenamiento solo por mirar, abrir o cerrar paneles, hacer zoom o cambiar el foco.
2. Haz que dibujar y detectar toques usen la misma posición interpolada y el rectángulo del sprite, con cámara y zoom aplicados una sola vez. Incluye cabeza y pies, respeta el orden visual cuando dos se cruzan. Tocar a uno no debe mover al resto. Mantén la cámara quieta al tocar en el mapa. Si se elige «Localizar» desde la lista, desplaza la cámara suavemente o entra al interior correspondiente; nunca cambies la posición del vecino para enfocarlo.
3. Un toque en la interfaz no puede caer también en el mapa. Arrastrar, cerrar un menú o terminar un pellizco no selecciona, construye ni borra. Si detectas una pausa real además del salto, mide cuánto cuestan el guardado, la lectura de estado y reconstruir los botones. No escondas el problema pausando el reloj o acelerando las animaciones.

Prueba de regresión: dos vecinos caminan de x=5 a 6 y de x=9 a 8. A los 350 ms de un paso de 700 ms, sus X de dibujo, con casilla de 32 y antes de cámara y zoom, son 176 y 272. Toca al primero y vuelve a medir en ese mismo instante. Deben seguir en 176 y 272, no en 192 y 256. Repite a 100 y 600 ms, en ambas direcciones, al seleccionar por el carrusel y al abrir la ficha. Comprueba por separado la selección sobre el sprite visible, aunque todavía no haya llegado al destino.

## 2. Pantalla, cámara e isla inicial

Primero prueba la cámara sin cambiar los datos de la isla y después introduce la nueva distribución.

- Usa 480 × 320 en horizontal como configuración objetivo de la pantalla 3.5B, ajustable si mi montaje final es distinto. La previsualización web debe representar exactamente ese rectángulo, sin deformar píxeles. Nada necesario para jugar puede quedar debajo o fuera, ni requerir scroll de la página. Incluye creación, fichas, avisos, interiores y confirmaciones. No encojas la página actual entera.
- El zoom afecta al mapa y a sus personajes, no a la interfaz, el área de juego ni los interiores. Quita los botones +/− en pantalla. Conserva rueda en PC y gesto de pinza si el táctil lo admite. Para un solo dedo ofrece doble toque sobre suelo libre para alternar escalas en exploración; no lo confundas con colocar o borrar. Mantén el punto de interés al cambiar de zoom. Limita la cámara para que no se pierda la isla.
- Al alejar, pinta mar con olas discretas, espuma, orilla y esquinas alrededor de la tierra, hasta el último píxel de la pantalla. El océano exterior no es editable ni transitable, no da XP ni modifica el mapa. No uses un rectángulo azul, no estires la tierra ni bloquees el zoom para esconderlo.
- Ya hay 3 casas, tienda, árbol y caminos en Game::Game. Mejora esa distribución; no los dupliques. Propongo 24 × 16 para partidas nuevas, luego 30 × 20 a 200 XP y 40 × 30 a 600 XP. No hace falta migrar partidas viejas. La ampliación no debe desplazar ni borrar nada. No olvides las pruebas que hoy suponen ancho 20.
- La primera vista debe mostrar una calle con tres casas diferentes, una por cada vecino, tienda, plaza con pileta, bancas, árboles y espacio para construir. Dale vida con visitas y paseos hacia la plaza, no solo llenando huecos. Alinea cada puerta con su camino. El reparto inicial no regala XP ni aparece en Deshacer.
- Prueba recortes y escala con imágenes de prueba o marcadores si faltan los PNG. Separa la verificación real en mi PC: comparar persona, árbol, banca, tres casas, tienda, fuente, café y taller en la misma cuadrícula. Comprobar bases, puertas, transparencias, colisiones y orden de dibujo. No bloquees esta fase por no poder abrir mis gráficos.

### Plano sugerido (para nuevas partidas)

Origen (0,0) arriba a la izquierda. Cada letra ocupa una casilla de la huella de un objeto; no coloques un objeto por letra. C casa, T tienda, F fuente, B banca, A árbol, · camino, . césped, ~ costa no transitable. El mar continúa fuera de la cuadrícula.

```text
~~....................~~
~.CCCCC..CCCCC..CCCCC..~
..CCCCC..CCCCC..CCCCCAA.
..CCCCC..CCCCC..CCCCCAA.
..CCCCC..CCCCC..CCCCCAA.
..CCCCC..CCCCC..CCCCC...
....················....
........·....·..........
.AATTTTT·..······...AA..
.AATTTTT·..·.FF.·...AA..
.AATTTTT·BB·.FF.·BB.AA..
...TTTTT·BB·.FF.·BB.AA..
...TTTTT·..·....·...AA..
....·············...AA..
~......................~
~~....................~~
```

Esquinas superiores izquierdas (x,y): casas (2,1), (9,1), (16,1); tienda (3,8); fuente (13,9); bancas (9,10) y (17,10); árboles (20,11), (21,2), (1,8), (20,8). Con las huellas actuales son transitables y están conectadas 234 de 234 casillas libres, incluidas las puertas (5,6), (12,6), (19,6) y (4,13). Revalídalo con el buscador de rutas del núcleo después de revisar el arte. La fuente normal se desbloquea en el nivel 2: separa la función de la pileta inicial de su disponibilidad en el catálogo.

**Prueba de cámara:** con el mapa de referencia de 20 × 15 y una vista de 30 × 20, la cámara centrada empieza en (−5, −2,5). Hay que dibujar mar también en las coordenadas negativas. En la propuesta de 24 × 16 sigue habiendo mar más allá de los cuatro bordes. Pinta el agua de fondo y después la costa a partir de las casillas vecinas. Al crecer, recalcula solo la franja nueva y la costa afectada; los caminos, puertas e interiores existentes conservan su posición y dueño.

## 3. Una sola interfaz para táctil y mando

En reposo, en la esquina inferior derecha solo se ve una flecha pixel art. Al tocarla o pulsar +/Menu se despliega hacia la izquierda una barra que se lee, de izquierda a derecha:

**[Guardar]  [Lápiz]  [Retrato]**

Guardar usa un icono pixel art; Lápiz abre el editor; Retrato muestra la cara real del vecino seleccionado, o la del principal si no hay selección. Usa como principal el primero creado hasta que se elija otro. No uses el emoji de grupo, el número de habitantes o botones permanentes de zoom. La misma flecha o + cierra; B retrocede un nivel; tocar fuera cierra sin activar el escenario. Si hay cambios sin aplicar, permite confirmarlos o descartarlos. Al cerrar devuelve el foco a su origen. No tapes al personaje activo con el panel.

- Vecinos: carrusel horizontal. El primer elemento de la secuencia es una silueta vacía para «Gestionar vecinos». Es una herramienta, no un vecino inventado. A continuación vienen las caras y los nombres sin cajas blancas ni etiquetas de ubicación. Se ven hasta tres vecinos reales a la vez, aparte de la silueta cuando está al inicio. Desplazar con el dedo o la cruceta mueve la ventana, sin perder el foco cuando el vecino cambia de lugar. Reutiliza el recorte de cara sobre las casas, también sin fondo, con contorno mínimo si hace falta. Al tocar una cara se abre su ficha; «Localizar» lleva a su posición o indica que viajó.
- Gestionar: elegir vecino, editar nombre y apariencia, previsualizar, confirmar o cancelar. Conserva ID, casa, relaciones, rasgos no modificados, necesidades, viajes, ruta y progreso. Reutiliza el creador y agrega una operación de edición validada en el núcleo y el puente WASM, no borres y recrees al vecino. Incluye teclado en pantalla para poder escribir con el mando. Como mejora opcional separada, permite incorporar más vecinos si existe vivienda disponible, respetando el límite del núcleo. No conviertas la silueta en un cuarto habitante por defecto.
- Ficha: al seleccionar quiero saber **qué está pensando**, p. ej. «Me apetece visitar a alguien» o «¿Qué habrá hoy en la tienda?». Basa la frase en su intención, destino, situación y relaciones reales. Revisa Town::want(), el destino del caminante y lo que se exporta en isla_state(). No confundas todas las preocupaciones con hambre. Conserva la frase mientras sea pertinente, sin elegir texto nuevo en cada fotograma. Muestra ya en la ficha el detalle y las acciones que corresponden: alimentar, escuchar, viajes, reconciliación, etc. Conserva la cocina y las decisiones de pareja en paneles internos.
- Guardar: el autoguardado sigue activo. «Guardar» debe persistir de verdad y mostrar confirmación breve solo si se escribió con éxito. Si falla, avisar, mantener la partida y ofrecer reintentar. Si se rechaza una partida antigua, no sobreescribirla automáticamente. Separa Reiniciar de Guardar y exige confirmación explícita.
- Editor: paleta horizontal con miniaturas reales por categoría (terreno, naturaleza, decoración, edificios). Oculta lo no disponible y las categorías vacías. Vista previa sobre el mundo con huella, puerta y señal de válido/no válido también por forma. Colocar, mover, borrar, deshacer y salir; mover conserva ID, residentes e interior. Valida al confirmar en el núcleo y no cobres ni concedas XP al cancelar, mover o duplicar una colocación mediante deshacer. No borres rutas de todos los vecinos si el cambio no las invalida. Conserva accesibles puertas, vecinos y plaza. Las dimensiones y niveles de los objetos están duplicados en C++ y JS: usa un único catálogo para que no se desincronicen.

**Acción táctil:** un toque en un objeto interactivo o edificio accesible abre sus acciones en modo explorar; en modo editor solo preselecciona. Ofrece un botón claro para volver, no dependas del navegador. Al pulsar una cara distingue resaltar, seleccionar y localizar. En modo recortado deja como mínimo una señal de que hay más caras a los lados.

### Controles propuestos para mi ShanWan Q36 (modos X/D/V)

Esta tabla propone acciones, no índices fijos. Valida la navegación con entradas simuladas si no tienes mando físico. Permite reasignar y guardar el perfil. No uses Home, encendido ni emparejamiento como acciones del juego.

| Mando | Exploración | Menús y editor |
| --- | --- | --- |
| + / Menu (Start) | Alternar la barra de tres acciones | Volver al mapa respetando cambios pendientes |
| Cruceta | Mover cursor; cámara acompaña al llegar al borde | Mover foco, recorrer listas o mover la previsualización por casillas |
| A | Tocar lo que señala el cursor | Confirmar, colocar o activar la opción enfocada |
| B | Cerrar ficha o salir de casa | Cancelar colocación o volver un nivel |
| X | Abrir vecinos | Alternar paleta y mapa durante edición |
| Y | Abrir editor | Deshacer durante edición; en ficha, ver o cerrar detalles |
| L1 / R1 | Vecino anterior/siguiente sin desplazarlo físicamente | Categoría o página anterior/siguiente donde corresponda |
| L2 / R2 | Alejar/acercar el mundo | Zoom solo sobre el mapa del editor, no dentro de listas |
| − / View (Select) | Centrar en el vecino seleccionado o principal | Ver ayuda contextual o volver a ocultarla |

- Equivalentes táctiles para cada función, incluido volver desde una casa, deshacer y guardar. Con mando deben poder completarse creación, nombres, comida, recetas, decisiones, regalos y edición sin tocar la pantalla. No diseñes acciones que exijan pasar un mouse por encima. Muestra siempre el foco en pixel art. Una pulsación, una acción; repetición solo al navegar. Evita dos movimientos si la cruceta llega como eje y como botón.
- Unifica controles mediante acciones por contexto: exploración, interior, menú, edición y diálogo. Prioridad al panel superior. Implementa entrada web con Gamepad API, táctil y teclado de prueba. Al desconectar el mando, suelta los botones lógicos y conserva el táctil y la partida; al reconectar, no repitas la última acción. Si falta algún gatillo, ofrece zoom en el menú del mapa sin añadir +/− a la pantalla permanente.
- El firmware aún está pendiente en la versión de referencia. No confundas una prueba de navegador con una prueba BLE en la placa. Separa el mapeo de acciones del navegador para poder portar la interfaz a ESP-IDF/LVGL, sin trasladar las reglas de juego a JavaScript. No implementes nube ni firmware completo en esta tanda.

## 4. Una visita que se entienda sin abrir la ficha

Conserva la regla de que el dueño esté en casa y los límites de ocupación. Ya hay decisiones de visita, conversaciones y vínculos en Game::tick() y Town::chat(). No crees un segundo sistema de amistades. Hoy la representación interior elige puntos decorativos y la función mood() interpreta cercanía.

- Si Julia visita a Leo y él está despierto y disponible, quiero que se acerquen sin pisarse ni atravesar los muebles, se miren y se saluden. Por ejemplo: «¿Trajiste eso que huele tan rico?» / «Es mi primer intento. ¿Probamos?». Usa textos originales, breves y contextualizados. Alterna los turnos de los dos y acompaña con un gesto o reacción; después retoman su rutina. Si alguien duerme, viaja o se retira, adapta o interrumpe la escena.
- Conecta la escena a un evento o estado temporal compartido entre núcleo y pantalla con participantes, lugar, inicio y duración. No fuerces una charla con XP por cada saludo si la regla no la autoriza. Respeta el límite diario por pareja. No vuelvas a emitir la misma recompensa al entrar, salir o abrir repetidas veces la vivienda. La simulación continúa sin depender de si se mira la habitación.
- No hagas reaparecer a todos en la puerta al observar una visita en curso. Al refrescar la interfaz no cambies los destinos interiores. Prueba con dos vecinos, con tres, cuando se va el anfitrión y durante la noche.

## 5. La Fuente de los Deseos, la tienda y el progreso

Quiero que construir sea una consecuencia de cuidar a los vecinos. Por ejemplo: ayudo a uno, sube el nivel de la isla, voy a la fuente, elijo un regalo, lo coloco y más tarde veo a dos vecinos usándolo. No conviertas observar en una obligación de abrir menús. No fijes una segunda barra de progreso en pantalla.

1. **Plaza desde el principio.** La fuente especial de la plaza existe en nivel 1, se puede visitar desde un borde alcanzable y no se vende, duplica ni elimina. Es distinta de las fuentes decorativas hoy disponibles en nivel 2. Reutiliza el dibujo disponible con una señal distintiva y una ilustración sencilla si falta el gráfico. La plaza del nivel inicial no exige migrar partidas antiguas.
2. **Un regalo gratuito por cada subida de nivel.** Propongo hasta tres opciones diferentes, con imagen, nombre y efecto. Solo se elige UNA y se activa en el editor o se incorpora al inventario, según su tipo. No cobres ni exijas espacio de colocación para reclamar. Si cierro la ventana, conservo tanto la elección pendiente como las mismas opciones. Si salto varios niveles, encola una elección por nivel alcanzado. No ofrezcas duplicados inútiles: completa con otra opción o un consumible que realmente se pueda usar. Si no tengo premio pendiente, muestra el progreso al próximo nivel o que alcancé el máximo.
3. **Tienda del pueblo.** La tienda ya alimenta a los vecinos. Conserva ese comportamiento y permite al jugador consultar y desbloquear artículos distintos de lo que da el nivel de forma automática. Propongo una primera versión pequeña: vales ganados por ayudar a un vecino, no por abrir una ficha o repetir un diálogo. Si ya hay una moneda funcional, reutilízala. Define y documenta el coste y la forma de ganar el primer vale. No gastes XP del nivel ni añadas pagos reales. Muestra coste y saldo antes de confirmar, evita doble cobro y no vendas un desbloqueo permanente ya obtenido.
4. **Una sola regla de disponibilidad.** Un elemento puede habilitarse por nivel, tienda O regalo. Las reglas de seguridad del mapa siguen siendo obligatorias. Diferencia diseño permanente y existencias si hay artículos de una unidad. El editor debe actualizarse en el acto sin cerrar el juego. Para que se pueda probar, usa al menos una variante decorativa nueva en la tienda y otras en la fuente, con gráficos comprobados. No añadas edificios sin función solo para completar el catálogo.
5. **Guardado de partidas nuevas.** Versiona el formato cuando corresponda. Persiste nivel, ampliaciones, premios pendientes y cobrados por nivel, opciones, saldo, desbloqueos, estado de la plaza, ediciones e identidad del vecino principal. Guarda la entrega y el consumo del premio juntos. Evita cobrar dos veces al recargar. Si una partida de prueba anterior no es compatible, ofrece iniciar otra con confirmación en vez de implementar una migración completa.

## Cómo validar y qué entregarme

- Compila y prueba el núcleo siguiendo las instrucciones del repositorio. Usa un directorio de compilación aparte. Ejemplo: `cmake -S core -B build`, `cmake --build build`, `ctest --test-dir build --output-on-failure` (añade la configuración si lo requiere el generador). Genera la web con `python web/build.py`. Si algo falla, informa del comando y motivo, no digas que pasó.
- Conserva las pruebas actuales y cambia solo las suposiciones obsoletas, como el ancho inicial y el recuento de cinco objetos en game_test.cpp. No elimines la prueba: comprueba las tres viviendas diferentes, la tienda, la plaza, sus accesos y las rutas al crecer o mover un objeto.
- Incluye pruebas de selección durante el movimiento, menú que no deja pasar toques, mapa a zoom mínimo y máximo, visita en curso, cambios de nombre sin perder familia o amistades y guardado y recarga de la nueva versión. Comprueba al menos los pasos 199 → 200 y 599 → 600 XP, salto de dos niveles, elegir después de guardar y recargar, desconexión del mando y rechazo de una segunda reclamación. Prueba con una copia temporal, no con mi partida real.
- Si puedes, realiza un recorrido solo táctil y otro solo con mando o entradas simuladas: crear, recorrer, ver un pensamiento, visitar, editar un vecino, guardar, volver y colocar un regalo. Comprueba nombres largos, más de tres vecinos y menús abiertos. Si falta el navegador o equipo, deja un procedimiento manual breve. No marques como probados los gráficos reales, el mando o la placa si no están disponibles.
- Al terminar, indica archivos cambiados, pruebas que sí se ejecutaron, pruebas pendientes y próximo paso. En mi PC actualizaré la copia, compilaré con mis PNG y abriré el resultado. No uses recursos externos para sustituir los gráficos locales. Si estás en modo chat, señala qué fase cubre el parche y qué archivos debo volver a compartir tras aplicarlo.
