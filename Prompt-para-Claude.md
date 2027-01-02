# Isla Brisa | Guía de implementación por fases

Quiero una pequeña comunidad en movimiento, con una interfaz discreta que deje ver a los vecinos. Trabaja sobre la versión del repositorio que tengas disponible, sin asumir acceso a mi PC. Esta guía describe el objetivo, no una lista de tareas ya terminadas.

## Punto de partida para retomar con pocos créditos

**Punto de corte: [convivencia 4.3](#convivencia-43), con pruebas manuales pendientes en laptop.** Probarla junto a las listas de 4.2, 4.1 y los casos de la fase 4 antes de pasar a la 5. ESP32-S3 y mando físico pendientes.

Antes de proponer cambios, revisa los últimos commits de `main` y contrasta este resumen con el código actual. No reinicies las fases 1 y 2 ni rehagas funciones ya implementadas. Si tu copia no contiene la corrección de Select, avísame antes de editar.

| Fase | Implementado | Pendiente |
| --- | --- | --- |
| 1. Selección | Selección por posición visible y orden de dibujo, separada de la simulación y el guardado. Pruebas de toque, zoom, arrastre y pinza. | Verificar el movimiento con los gráficos locales. |
| 2. Isla | Isla inicial con tres casas, tienda y plaza protegida. Cámara, costa, mar animado y zoom sin botones permanentes. | Comprobar con los PNG locales la costa al crecer, las puertas y los árboles. |
| 3. Interfaz | Menú Guardar / Lápiz / Retrato, carrusel, editor de vecinos, ficha con Regalar y Acciones, editor de isla por categorías con vista previa, mover y deshacer. Teclado en pantalla y controles web. | Las dos comprobaciones de hardware de la lista siguiente. |
| 4. Visitas | Rutinas autónomas, muebles, puerta, acercamiento, miradas y saludo por turnos sin abrir la ficha. Estado social y reloj de visita en C++. | Validar con dos y tres vecinos, interrupciones y recarga. Los diálogos completos van después de ampliar las ubicaciones. |
| 4.1. Mover vecinos | Pulsación de 450 ms con barra de progreso, colocación segura y saludo por turnos en la isla y en interiores. | Confirmar en laptop que mantener el clic sobre un vecino caminando no abre la ficha. Repetir las pruebas de cámara, colisiones y F5. |
| 4.2. Conversaciones y paseos | Texto sobre quien habla; charlas por turnos según confianza, ánimo y carácter; paseos juntos; un tercero que saluda, se presenta o se suma. Reglas en C++, guardado v13. | Validación manual en laptop. Ver límites en la sección 4.2. |
| 4.3. Cámara y convivencia | Cámara de grupo, hasta cuatro participantes, soltar encima de otro, charlas por temas, paseos y mediación de peleas. Guardado v15. | Validación manual en laptop. |
| 5. Progreso | Hay bases para la plaza y el progreso de la isla. | Completar e integrar el ciclo de reclamar un premio, comprar y construir. |
| 6 a 9 | Solo planificadas: ubicaciones, actividades, día y noche, y diálogos. | Ver [fases siguientes](#fases-6-9). |

### Fase 3: estado de las tres tareas finales

1. **Resuelto en web: Select.** Desde la ficha, vuelve al mapa y centra la cámara en el vecino elegido sin cambiar el zoom. Sin selección usa al principal. Si está de viaje, avisa sin mover la cámara. Se probó con mando simulado, no físico.
2. **Pendiente hasta tener el ESP32-S3: pantalla.** Revisar todas las pantallas a 480 × 320 con los gráficos locales. Probar nombres largos y listas de varias páginas. Comprobar que los textos, botones y zonas táctiles quepan y no se superpongan.
3. **Pendiente hasta tener el ESP32-S3: controles.** Hacer un recorrido solo con la pantalla táctil y repetirlo solo con el mando físico: crear vecinos, recorrer la isla, visitar, editar un vecino, construir, guardar y volver a cargar. Probar Select tras cambiar de vecino con L1/R1, volver con B y reconectar el mando.

**Antes de aprobar las fases 4 y 4.1:** repite los cuatro casos de Skydive con el HTML recompilado desde `main`. Anota el commit y el resultado. No des por aprobada la fase 4 solo por las pruebas automáticas.

- **001.** Con Arroz ×1 sobre Sopa ×1, haz doble clic en Arroz en Regalar → Comida. Solo se entrega Arroz. Repite en Acciones → Comida con dos platos del vecino: debe servir solo el primero. Comprueba el inventario tras F5.
- **002.** Guarda a un vecino solo, caminando o quieto junto a un mueble, recarga y vuelve a entrar enseguida. Debe continuar desde el último guardado, no desde el tapete. La posición se guarda en la web, sin cambiar el formato del núcleo. Una partida antigua o una simulación que avanzó horas sin conexión no reutiliza esas posiciones.
- **003.** En Terreno → Agua, prueba clic derecho y central sobre pasto libre. El suelo debe seguir igual después de guardar y recargar; el botón izquierdo debe seguir pintando.
- **004.** A 480×320, revisa Ensalada ×2 y Pescado con una reacción conocida, y una receta de nombre largo. El gusto va debajo del nombre, sin cortar las palabras comunes ni ocultar la cantidad.

**Revisión visual de la fase 4 en la laptop:** compilar la web local y observar una visita desde el mapa y desde la casa. Entrar y salir varias veces sin abrir fichas: no debe reiniciarse la llegada ni repetirse la recompensa. Verificar con dos y tres vecinos, viaje del dueño, noche, salida por el tapete y F5 a mitad del saludo. Revisar también el primer bocado de una receta propia y que el vecino se mueva mientras se observa otra casa. No empieces la fase 5 hasta cerrar las pruebas de la 4 y la 4.1.

**Referencia antes de la 4.1:** pasaron 56 pruebas de JavaScript y las cuatro suites nativas de C++. Eso no valida el dispositivo. Si puedes ejecutar comandos, comprueba la versión actual con `node --test web/tests/selection.cjs`. No des por probados el WASM, los PNG locales, la placa ni el mando físico a partir de esas pruebas.

## Antes de tocar código

1. Retoma desde el punto de corte. Las pruebas de la fase 3 aplazadas hasta tener la placa no bloquean la fase 4.1. Lee primero estas instrucciones, el avance si existe y la fase pendiente. Confirma los hallazgos contra el código actual. No repitas una fase verificada. Si el último mensaje o archivo de progreso indica una tarea concreta, retoma desde ahí.
2. **Si puedes editar y ejecutar**, espera a que te pida implementar. Limita los cambios a la tarea acordada y verifica el resultado. Conserva los cambios ajenos. No publiques, hagas push, mezcles ramas ni hagas cambios en la cuenta por tu cuenta. Si el entorno ofrece una rama de trabajo, déjame los cambios ahí para revisión.
3. **Si solo puedes leer el código o responder por chat**, entrega los cambios concretos de una fase por respuesta en un diff unificado aplicable desde la raíz, con rutas relativas e instrucciones breves de prueba. No digas que editaste o ejecutaste algo que no hiciste. Antes de abordar la fase siguiente, espera a que te confirme que apliqué el parche para que no trabajes sobre una versión anterior. Si no ves el código, pide solo los archivos imprescindibles para el paso actual.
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
| A | Toque corto: seleccionar. Mantener sobre un vecino: levantar; soltar: colocar (4.1) | Confirmar, colocar o activar la opción enfocada |
| B | Cancelar el traslado antes de cerrar la ficha o salir de casa | Cancelar colocación o volver un nivel |
| X | Abrir vecinos | Alternar paleta y mapa durante edición |
| Y | Abrir editor | Deshacer durante edición; en ficha, ver o cerrar detalles |
| L1 / R1 | Vecino anterior/siguiente sin desplazarlo físicamente | Categoría o página anterior/siguiente donde corresponda |
| L2 / R2 | Alejar/acercar el mundo | Zoom solo sobre el mapa del editor, no dentro de listas |
| − / View (Select) | Centrar en el vecino seleccionado o principal | Ver ayuda contextual o volver a ocultarla |

- Equivalentes táctiles para cada función, incluido volver desde una casa, deshacer y guardar. Con mando deben poder completarse creación, nombres, comida, recetas, decisiones, regalos y edición sin tocar la pantalla. No diseñes acciones que exijan pasar un mouse por encima. Muestra siempre el foco en pixel art. Una pulsación, una acción; repetición solo al navegar. Evita dos movimientos si la cruceta llega como eje y como botón.
- Unifica controles mediante acciones por contexto: exploración, interior, menú, edición y diálogo. Prioridad al panel superior. Implementa entrada web con Gamepad API, táctil y teclado de prueba. Al desconectar el mando, suelta los botones lógicos y conserva el táctil y la partida; al reconectar, no repitas la última acción. Si falta algún gatillo, ofrece zoom en el menú del mapa sin añadir +/− a la pantalla permanente.
- El firmware aún está pendiente en la versión de referencia. No confundas una prueba de navegador con una prueba BLE en la placa. Separa el mapeo de acciones del navegador para poder portar la interfaz a ESP-IDF/LVGL, sin trasladar las reglas de juego a JavaScript. No implementes nube ni firmware completo en esta tanda.

## 4. Una visita que se entienda sin abrir la ficha

**Orden acordado:** la 4.2 propone mejorar el ritmo de los turnos y cómo se mueven los vecinos con frases breves. Los diálogos personalizados, el nombre del jugador y el repertorio completo por ubicaciones siguen para el bloque final de `docs/PLAN.md`.

En las visitas a viviendas, conserva la regla de que el dueño esté en casa y respeta los límites de ocupación. Ya hay decisiones de visita, conversaciones y vínculos en Game::tick() y Town::chat(). No crees un segundo sistema de amistades. El núcleo ya coordina los encuentros en casas; consulta `Game::meetings()` y el estado de la visita antes de ampliar esa lógica.

- Si Julia visita a Leo y él está despierto y disponible, quiero que se acerquen sin pisarse ni atravesar los muebles, se miren y se saluden. Por ejemplo: «¿Trajiste eso que huele tan rico?» / «Es mi primer intento. ¿Probamos?». Usa textos originales, breves y contextualizados. Alterna los turnos de los dos y acompaña con un gesto o reacción; después retoman su rutina. Si alguien duerme, viaja o se retira, adapta o interrumpe la escena.
- Conecta la escena a un evento o estado temporal compartido entre núcleo y pantalla con participantes, lugar, inicio y duración. No fuerces una charla con XP por cada saludo si la regla no la autoriza. Respeta el límite diario por pareja. No vuelvas a emitir la misma recompensa al entrar, salir o abrir repetidas veces la vivienda. La simulación continúa sin depender de si se mira la habitación.
- No hagas reaparecer a todos en la puerta al observar una visita en curso. Al refrescar la interfaz no cambies los destinos interiores. Prueba con dos vecinos, con tres, cuando se va el anfitrión y durante la noche.

<a id="fase-41"></a>
## 4.1. Levantar, mover y reunir vecinos

**4.1a, 4.1b y 4.1c implementadas, en espera de prueba jugable.** Mantén pulsado durante 450 ms con dedo, ratón, Enter o A. Suelta para colocar. Esc o B cancela. El guardado (v13 desde la 4.2) conserva los encuentros en curso y lee las versiones anteriores desde la 6; no guarda un traslado a medias.

**Avance en `main`:** `7b0b5f0` incorporó los traslados y encuentros; `34bf240` mantiene la selección del mismo vecino si camina hasta un paso durante la espera. Una barra se llena sobre su cabeza antes de levantarlo. Si ya no está al alcance, no se debe capturar al que pase detrás. Un toque corto conserva la ficha.

**Pruebas realizadas:** en el primer cambio pasaron 64 pruebas de JavaScript, cuatro suites nativas de C++ y dos pruebas de Python. El puente nativo conservó el saludo y el vínculo en 12 estados con recargas entre turnos. Tras el ajuste, pasaron 66 pruebas web. En la simulación con vecinos en movimiento, las cancelaciones bajaron de 5 de 43 a 0 de 43. Las 32 pulsaciones simuladas de un segundo levantaron al vecino sin abrir su ficha. No son pruebas con el ratón físico.

**Reporte de laptop, pendiente de confirmar con el ajuste:** al mantener el clic izquierdo un segundo sin mover el ratón sobre el cuerpo de un vecino caminando por la isla, se abre la ficha al soltar. La cancelación al caminar no explica por sí sola la apertura de la ficha. Compila con `python web/build.py`, abre el nuevo `web/dist/isla.html` y anota el commit, si se llenó la barra, si apareció la mira y qué ocurrió al soltar. Repite con un vecino quieto y otro en marcha. No des por resuelto el reporte sin esa comprobación.

**Objetivo de la fase.** Quiero poder reunir a dos vecinos sin abrir un menú. Por ejemplo, veo a Julia caminando por la plaza, la levanto, la llevo junto a Leo y la suelto. Si ambos están disponibles, se acercan, se miran, hablan por turnos y después siguen con su día. El jugador facilita el encuentro; no decide si se harán amigos.

### 4.1a. Levantar y mover sin confundir los controles

- Solo en exploración o dentro de una habitación, sin fichas, menús, diálogos ni editor abiertos. Detecta el cuerpo visible del vecino, no la casilla a la que va. Fija su ID al comenzar. Si se aleja antes de completar la pulsación, no levantes al que pase detrás.
- **Dedo o ratón:** un toque corto sigue abriendo la ficha. Al mantener unos 450 ms sobre un vecino, muestra el progreso sobre su cabeza y levántalo al completar la barra. Mantén el ID original si avanza hasta un paso durante la espera. Si el arrastre supera la tolerancia antes del umbral, cancela la pulsación larga y conserva el desplazamiento normal de la cámara. Dos dedos antes del umbral conservan la pinza; durante el traslado, cancelan sin colocar al vecino ni abrir la ficha.
- **Mando y teclado:** mantén A o Enter sobre el vecino, mueve la mira con la cruceta o las flechas y suelta A o Enter para colocarlo. B o Esc cancela sin salir de la habitación. Distingue pulsar, mantener y soltar la acción lógica `OK`; no la repitas al mantenerla. Elige un solo método de entrada por traslado.
- **Vista a 480 × 320:** el vecino queda elevado sobre una mira pixel art. La sombra indica dónde tocarán el suelo sus pies. Evita que el dedo tape el destino. Distingue un destino válido de uno bloqueado por forma y color. En exteriores, al llegar al borde, la cámara acompaña la mira sin cambiar el zoom. No muevas la interfaz ni agregues botones permanentes.

### 4.1b. Colocación segura y persistencia

- En esta versión, de exterior a exterior en la isla o dentro de la misma habitación. No cruzar puertas, cambiar de edificio ni sacar a nadie de un viaje o del sueño. Solo se interrumpe la rutina del vecino levantado y, si corresponde, su encuentro en curso. Los demás siguen su vida.
- Mantén las reglas en C++ y la entrada, animación y cámara en la web. Reutiliza la transitabilidad del mapa, la huella del personaje, las rutas interiores y los obstáculos que usa el dibujo. La vista previa y la colocación deben aplicar las mismas reglas. El vecino puede pasar elevado sobre un obstáculo, pero no aterrizar en agua, muebles, puertas, tapetes, casillas ocupadas ni puntos sin camino de salida. No bloquees accesos.
- Vuelve a validar al soltar: otro vecino puede haber ocupado el lugar. Si no es válido, cancela y vuelve al origen. Si el origen está ocupado, busca el punto libre y accesible más cercano del mismo entorno. Si el entorno dejó de ser válido, usa las reglas normales de salida del núcleo. Nunca dejes al vecino suspendido, atrapado o duplicado.
- Cancela también si se pierde el foco, se interrumpe el toque o se desconecta el mando. Si llega la noche, se va el dueño o cambia la disponibilidad del vecino, respeta la rutina que corresponda. El autoguardado y F5 deben recuperar una posición válida, nunca la mira ni un traslado a medias. Al soltar, invalida la ruta anterior y retoma la simulación desde el destino sin saltos.

### 4.1c. Encuentro al soltar

- Al confirmar una colocación válida a uno o dos pasos caminables de otro vecino disponible, inicia un acercamiento. No basta con que parezcan cerca a través de un muro. Si hay varios candidatos, elige uno alcanzable y libre; no interrumpas una conversación ajena. Si no hay ninguno, retoma la rutina normal.
- Reutiliza la fase 4 en exteriores e interiores: reservar dos posiciones libres, acercarse sin pisarse, mirarse, alternar un saludo y una respuesta breve con un gesto, separarse y seguir con la rutina. Ajusta la reacción al ánimo y al vínculo. Una pelea no se resuelve por colocar a dos vecinos juntos.
- El núcleo decide una sola vez si procede la interacción social. Respeta los límites diarios de `Town::chat()`. Evita sumar amistad o XP por moverlos repetidamente, reabrir la casa o recargar. No implementes aún los diálogos personalizados, el nombre del jugador ni la fase 5.

### Cómo comprobar la 4.1

1. Prueba toque corto, pulsación larga sobre un vecino en marcha, arrastre temprano, dos dedos, zoom mínimo y máximo, bordes del mapa, mando simulado y teclado. Una pulsación no puede levantar y abrir la ficha a la vez.
2. Intenta soltar en agua, muebles, puertas, otra persona y un lugar que se ocupa durante el arrastre. Cancela con B/Esc, pérdida de foco y desconexión. Guarda y recarga mientras está levantado y después de colocarlo.
3. Comprueba un encuentro en la calle y otro en una casa, con dos y tres vecinos. Prueba una pared de por medio, otra conversación en curso, la salida del anfitrión, la noche y varias recolocaciones de la misma pareja. Al final deben volver a su rutina sin atravesar objetos ni repetir premios.
4. Agrega pruebas de reglas y guardado en C++ y de gestos y presentación en JavaScript. Repite las pruebas de la fase 4. Registra por separado lo comprobado, lo que no pudiste ejecutar y lo pendiente en el dispositivo físico.

<a id="fase-42"></a>
## 4.2. Que se note quién habla y quién quiere quedarse

**Implementada (4.2a, 4.2b y 4.2c), pendiente de aprobación manual.** Lo que sigue describe el objetivo y los criterios; al final está lo que quedó hecho, lo probado y lo que falta.

### 4.2a. Primero, colocar el texto sobre quien habla

- **Fallo observado en la captura:** «Gracias por venir.» aparece sobre el pasto, lejos de los dos vecinos que están en el camino. Debe poder identificarse al hablante sin abrir la ficha ni mostrar nombres.
- **Hipótesis por comprobar en `web/app.js`:** `speech()` limita el centro del texto a un ancho fijo de 480. El lienzo es de 960 × 640 y la escala cambia entre la isla y la habitación. A zoom 1, un vecino de la mitad derecha puede quedar lejos de ese límite. Reproduce antes de corregir; no sustituyas 480 por otro valor fijo.
- Usa la cabeza del sprite que se acaba de dibujar para ese ID, con su posición interpolada y su gesto. Aplica cámara y escala una sola vez. Mide la frase con la fuente real y ajusta los renglones al espacio visible. Mantén la letra pixel art con contorno, sin una caja grande ni nombres. Dibuja el texto después de los personajes y edificios.
- Centra la frase sobre la cabeza. Si no cabe, prueba debajo o al costado, con una pequeña punta pixel art hacia quien habla si se desplaza. No tapes caras ni controles. Si el vecino sale de cámara, oculta su frase en vez de dejarla flotando en el borde. Al cambiar de turno, retira el texto anterior.

**Prueba de salida:** reproduce la captura con la pareja a la derecha; repite a izquierda, centro, esquinas, dentro de casa y con una frase de dos líneas. A 480 × 320, desplaza la cámara, cambia el zoom y prueba un cruce de vecinos. El texto debe seguir a la misma persona hasta que termine su turno y cambiar de cabeza al responder la otra.

### 4.2b. Conversar un rato y después caminar juntos

- Al acercarlos a mano o cuando se crucen por su cuenta, comprueba que haya una ruta corta y que ambos estén disponibles. Deja una pausa para que se miren antes del saludo. No inicies un encuentro por cada fotograma de proximidad.
- **Ritmo inicial para probar, no una duración obligatoria:** entre amigos, 3 a 5 turnos durante unos 6 a 10 segundos. Uno habla y el otro escucha, asiente o tarda en responder. Deja silencios breves. Si uno está preocupado, el otro puede quedarse a su lado sin exigirle una respuesta. Entre desconocidos puede bastar un saludo cordial y seguir de largo.
- **Después de hablar, que puedan seguirse.** Si quieren continuar, uno propone un destino cercano y el otro lo acompaña. Durante unos 8 a 15 segundos, caminan al lado si hay espacio o en fila a un paso en un camino estrecho. El de delante espera al otro en un giro; alterna quién guía entre paseos. Elige una meta común, no dos vecinos persiguiéndose entre sí. En interiores, limita el recorrido a un punto libre de la misma sala.
- Llegan, se detienen un instante y se despiden. Si alguien tiene hambre, debe irse a dormir, sale de viaje o no hay ruta, permite que se retire antes. Nadie se teletransporta, atraviesa muebles ni bloquea una puerta. Deja pasar un tiempo antes de repetir el encuentro con la misma pareja.

### 4.2c. ¿Se suma el tercero?

La regla es la misma si se acerca solo o si lo coloca el jugador. Primero comprueba que pueda llegar, que no esté ocupado y que haya un sitio libre. Valora **su relación con cada uno** y la disposición de quienes ya hablan. Decide una vez al llegar, no en cada paso hasta que lo acepten. En la 4.2 eran hasta tres; desde la 4.3 son hasta cuatro.

| Situación | Reacción propuesta |
| --- | --- |
| Conoce bien a los dos | Espera una pausa. Le hacen espacio y puede sumarse a la charla o al paseo si los tres están de ánimo. |
| Es amigo de uno y no conoce al otro | Su amigo puede presentarlo. El otro puede corresponder o limitarse a saludar. Si se queda, empieza escuchando, sin actuar como íntimo. |
| Apenas los conoce o no se han presentado | Saluda de lejos o sigue su ruta. Puede quedarse si lo invitan; estar cerca no le da confianza automática. |
| Hay una pelea, prisa o alguien necesita hablar en privado | No se mete en medio. Puede saludar y retirarse sin enfado ni penalización. |

- Si entra, los otros se giran y abren un pequeño triángulo. Espera el final de la frase actual: no reinicies el saludo ni hagas hablar a los tres a la vez. Si uno se va, los otros dos pueden continuar. Si no hay invitación, el tercero sigue con su día sin insistir ni quedarse bloqueando el camino.
- **Ejemplo:** Julia y Leo van a dar una vuelta. Llega Mara, amiga de Julia. Julia se detiene y dice «Leo, ella es Mara». Leo, si tiene tiempo, responde «¿Vienes con nosotros?». Si va apurado, puede despedirse y dejar que Julia y Mara sigan juntas. El jugador no elige la respuesta.

### Reglas y pruebas de la 4.2

- Amplía los encuentros y las visitas existentes. En C++ conserva participantes, turno, destino, decisión de ingreso y salida; en la web, posición del texto, miradas y gestos. Reutiliza los vínculos existentes y `Town::chat()`. No llames automáticamente a las tres parejas por formar un trío. Un gesto, un turno, un paseo o una recolocación no otorgan XP por sí solos.
- No mezcles habitaciones ni omitas la capacidad de una casa. Si el anfitrión sale, se aplican las reglas de visita. Si el jugador levanta a alguien, libera su lugar y deja que los demás continúen si pueden. El encuentro avanza aunque no se esté mirando; F5 no repite presentaciones, decisiones ni premios.
- Prueba cada fila de la tabla por acercamiento natural y colocación manual. Incluye un tercero que llega a mitad de frase, un camino estrecho, un muro, una salida bloqueada y la retirada de quien guiaba. Guarda y recarga durante la presentación y el paseo. Comprueba vínculo, XP y retorno a la rutina. Registra qué se observó jugando y qué se simuló.

### Estado de la 4.2

**Implementado**

- El texto se recoge al pintar y se dibuja al final, en coordenadas de pantalla 480 × 320. Se ajusta con la fuente real, evita caras y botones, pasa debajo o al lado con una punta pixel art y desaparece si el hablante sale de cámara.
- `Game` lleva el grupo (de dos a cuatro desde la 4.3), el guion de turnos y pausas, el destino del paseo, quién guía y quién se va. La web solo pone las palabras, miradas y gestos.
- Los encuentros nacen al soltar a un vecino o al cruzarse afuera. Desconocidos saludan; amigos conversan más; una preocupación da lugar a acompañar; una pelea corta la charla; con hambre se despiden antes.
- Afuera pueden pasear lado a lado o en fila, esperarse y alternar quién guía. Adentro, tras un encuentro provocado, dan unos pasos a otro punto libre de la sala que se está viendo.
- El tercero decide una vez según cuánto conoce a cada uno: se suma, lo presentan, saluda y sigue, o no se mete. Puede irse uno y seguir los otros dos.
- Entre la misma pareja hay un descanso antes de volver a pararse solos. Colocarlos repetidamente no da amistad ni XP extra el mismo día.
- Guardado v13. Lee partidas anteriores; un encuentro que estuviera a medias en una v12 se descarta sin repetir premios.

**Probado automáticamente (1 de enero de 2027)**

- 70 pruebas web, 2 de Python y las 4 suites nativas.
- En C++, sobre 60 semillas: los casos del tercero al aire libre (conoce a ambos, a uno, a ninguno, pelea, hambre, charla privada), guía levantado durante el paseo, camino de una casilla y recarga en cada paso.
- En navegador a 960 × 640 con gráficos locales: charla afuera y dentro de una casa, paseo de dos lado a lado, tercero que saluda y se va, y recarga con un encuentro en curso.

**No probado o incompleto**

- Nada de esto se validó a mano en la laptop, a 480 × 320 reales, ni en el ESP32-S3 o con el mando.
- El tercero dentro de una casa y el trío caminando no se observaron en navegador; el tercero en interiores tampoco tiene prueba propia.
- La llegada espontánea del tercero usa la misma decisión que se prueba en C++, pero su detección al cruzarse no tiene una prueba aislada.
- El saludo de visita entre anfitrión e invitado sigue como en la fase 4: no admite un tercero ni termina en paseo.
- En tienda y café los cruces espontáneos siguen siendo una charla sin escena.

**Pruebas en la laptop**

1. Soltar a un vecino junto a otro a la izquierda, al centro, a la derecha y en los bordes, con cada zoom y dentro de una casa: la frase debe quedar sobre quien habla.
2. Dejar correr la isla y observar un cruce espontáneo: pausa, turnos, paseo y despedida.
3. Colocar a un tercero junto a una pareja, varias veces y con distinta confianza.
4. Levantar a uno durante el paseo: los otros deben continuar si son dos.
5. F5 durante una presentación y durante un paseo: no debe reiniciarse ni volver a premiar.

<a id="fase-43"></a>
## 4.3. Cámara, salida con el vecino en brazos y encuentros de hasta cuatro

**Comportamiento y pruebas de aceptación en 480 × 320**

1. Agarra a un vecino dentro de una casa o tienda y mantenlo en el tapete **0,8 s sin soltar**. La barra se reinicia al apartarse. Al completarla debe aparecer la isla con el mismo vecino todavía en la mano. Mover y soltar una sola vez, probar también cancelar, obstrucción, dos dedos y F5. No duplicar ni dejar a nadie dentro de un obstáculo.
2. Con zoom, desplaza la cámara en ambas direcciones hasta que desaparezca un tejado. Su retrato tampoco se pinta ni se puede pulsar fuera de la casa.
3. Tras **12 s sin interacción**, observar la isla: la cámara cambia de vecino o grupo cada **11 s** si hay alternativas. Cuando se cierra una ficha o se termina de colocar a alguien, lo sigue **sin temporizador**. Desplazar manualmente el mapa o volver a la isla libera ese seguimiento. Nada de recorrer la isla durante una edición, un arrastre o una ficha abierta.
4. Seguir una conversación y un paseo: encuadrar a los participantes, no a todos los que estén cerca. Solo al seguir al grupo se ven arriba a la derecha retratos, nombres y líneas sin puntas (2, 3 y 4 vecinos: 1, 3 y 6 líneas). Al irse alguien se recalcula el grupo. Al quedarse solo, desaparece el diagrama. Comprobar nombres largos, bocadillos, bordes y guardado durante el encuentro.
5. Verde: conocidos; amarillo: amigos y mejores amigos; rosa: interés romántico o pareja; morado apagado: expareja; rojo: pelea. Línea punteada sin vínculo conocido. Melocotón para familia y rosa intenso para matrimonio quedan reservados hasta que el núcleo distinga esos estados. No deducirlos de convivencia o noviazgo.
6. En «Escuchar», aceptar o rechazar una petición de compañía es una respuesta al vecino. No hay botón para crear amistad o resolver una pelea. Acercarlos, presentarlos o compartir una actividad da oportunidades: la relación cambia por lo que ocurra entre ellos. Verificar también que escuchar no gaste inventario ni conceda amistad. El reposo de la ficha se anima sin avanzar el reloj.
**Ajustes posteriores:** mientras se mantiene presionado a un vecino se queda quieto hasta levantarlo o soltar. El «!» va sobre el vecino visible en la isla o en el interior y en su retrato de la lista. No ponerlo sobre las casas ni sus globos. La ficha abre la petición pendiente. Comprobar una pelea ya escuchada seguida de «Algo me preocupa…» en casa: deben verse dos respuestas del mismo diseño, sin borde negro, además de Volver. La X y la flecha comparten un botón de 20 × 20 con zona táctil de 36 × 36 a 480 × 320. Probar también con teclado y mando.

7. Futura ampliación: actividades con cupo propio, parentesco, bodas y más gestos. Ciclo de luz y descanso en hora peruana: **solo plan**, ver `docs/PLAN.md`.

<a id="pulido-43"></a>
### Pulido de la 4.3: conversaciones que continúan

**Implementado (2 de enero de 2027), pendiente de prueba manual.** Sustituye el ritmo de 3 a 5 turnos propuesto en la 4.2b.

- Los turnos se generan uno a uno. Quien llega saluda después de la frase en curso y no se borra ningún turno pendiente. Si la despedida ya empezó, solo saluda.
- Los vecinos se juntan solos, sin que el jugador los arrastre y aunque no los mire. Alternan quién toma la iniciativa.
- Duración en pasos de 700 ms, configurable con `Game::setPacing()`: charla de 21 a 50 (15 a 35 s), encuentro con paseo de 57 a 129 (40 a 90 s) y bloques de charla de 12 a 24 entre paseos. Depende de confianza, carácter y ánimo. Desconocidos, peleas y hambre acortan.
- Pueden caminar, volver a conversar y seguir. En grupos, normalmente se va primero quien tiene menos apego y los demás continúan.
- Guardado v14. Lee desde la v6; conserva los encuentros en curso de la v13.

**Probado automáticamente:** las 4 suites nativas (incluye dos, tres y cuatro vecinos, llegada a mitad de charla y en pleno paseo, soltar un tercero junto a una pareja, levantar a otro sin interrumpirla y recarga en cada paso), 82 pruebas web y 2 de Python. En navegador se observaron encuentros de dos sin intervenir y el texto sobre quien habla.

**Por comprobar en la laptop:** grupos de tres y cuatro, paseos largos, ritmo y repetición de frases, mantener alzado a un vecino junto a una charla, cámara y diagrama al entrar y salir participantes.

<a id="convivencia-43"></a>
### Convivencia 4.3: lo corregido tras jugar (2 de enero de 2027)

**Causas encontradas**

- El vecino alzado y la mira se pintaban con la escala que dejaban los textos y los «!», así que salían agrandados o fuera de pantalla.
- Reunir a dos que ya se habían visto hacía menos de 2 minutos daba solo saludo y respuesta.
- El hambre moderada cortaba la charla, y «Me voy, tengo hambre» se volvía a insertar sin que el vecino llegara a irse.

**Implementado**

- Soltar encima de otro: el de abajo se aparta un paso y conversan; si no cabe, el alzado queda al lado; si no hay sitio, se cancela. La mira muestra un globito.
- Tipos de encuentro en C++: espontáneo, cercano, encima y mediación, con distinta probabilidad de quedarse en saludo.
- Charla por temas (inicio, respuesta, opinión, reacción y pausas), 10 temas provisionales. Charla de unos 20 a 45 s, entre amigos 30 a 60 s y con paseo 45 a 90 s o algo más (`Game::Pacing`).
- Solo el hambre crítica (90 o más) o la hora de dormir interrumpen.
- Mediación: aceptar en «Escuchar» registra la promesa. Al reunirlos hablan y el resultado es reconciliación, «necesito tiempo», «no estoy listo» o fracaso. Reintento a los 3 minutos aprox.; tras 3 fallos hay que volver a escuchar.
- Guardado v15; lee desde v6.

**Medido** (600 reuniones hechas por el jugador, mismo escenario): solo saludo 55 % → 15 %, duración media 22 → 45 s, con paseo 12 % → 26 %, salida por hambre 3 % → 0 %.

**Sin cambios a propósito:** dos peleados sin mediación conservan la tregua al azar de una vez al día. El saludo de visita anfitrión e invitado sigue como en la fase 4.

**Probar en la laptop:** alzar a uno mientras otros hablan (con distintos zooms); soltar encima en la isla, dentro de casa, junto a agua, puertas y muebles; un tercero y un cuarto, también en un paseo; una mediación completa con F5 después de aceptar; ritmo y repetición de frases.

**No observado en navegador:** interiores, mediación y grupos de tres o cuatro (cubiertos solo por pruebas automáticas).

## 5. La Fuente de los Deseos, la tienda y el progreso

Quiero que construir sea una consecuencia de cuidar a los vecinos. Por ejemplo: ayudo a uno, sube el nivel de la isla, voy a la fuente, elijo un regalo, lo coloco y más tarde veo a dos vecinos usándolo. No conviertas observar en una obligación de abrir menús. No fijes una segunda barra de progreso en pantalla.

1. **Plaza desde el principio.** La fuente especial de la plaza existe en nivel 1, se puede visitar desde un borde alcanzable y no se vende, duplica ni elimina. Es distinta de las fuentes decorativas hoy disponibles en nivel 2. Reutiliza el dibujo disponible con una señal distintiva y una ilustración sencilla si falta el gráfico. La plaza del nivel inicial no exige migrar partidas antiguas.
2. **Un regalo gratuito por cada subida de nivel.** Propongo hasta tres opciones diferentes, con imagen, nombre y efecto. Solo se elige UNA y se activa en el editor o se incorpora al inventario, según su tipo. No cobres ni exijas espacio de colocación para reclamar. Si cierro la ventana, conservo tanto la elección pendiente como las mismas opciones. Si salto varios niveles, encola una elección por nivel alcanzado. No ofrezcas duplicados inútiles: completa con otra opción o un consumible que realmente se pueda usar. Si no tengo premio pendiente, muestra el progreso al próximo nivel o que alcancé el máximo.
3. **Tienda del pueblo.** La tienda ya alimenta a los vecinos. Conserva ese comportamiento y permite al jugador consultar y desbloquear artículos distintos de lo que da el nivel de forma automática. Propongo una primera versión pequeña: vales ganados por ayudar a un vecino, no por abrir una ficha o repetir un diálogo. Si ya hay una moneda funcional, reutilízala. Define y documenta el coste y la forma de ganar el primer vale. No gastes XP del nivel ni añadas pagos reales. Muestra coste y saldo antes de confirmar, evita doble cobro y no vendas un desbloqueo permanente ya obtenido.
4. **Una sola regla de disponibilidad.** Un elemento puede habilitarse por nivel, tienda O regalo. Las reglas de seguridad del mapa siguen siendo obligatorias. Diferencia diseño permanente y existencias si hay artículos de una unidad. El editor debe actualizarse en el acto sin cerrar el juego. Para que se pueda probar, usa al menos una variante decorativa nueva en la tienda y otras en la fuente, con gráficos comprobados. No añadas edificios sin función solo para completar el catálogo.
5. **Guardado de partidas nuevas.** Versiona el formato cuando corresponda. Persiste nivel, ampliaciones, premios pendientes y cobrados por nivel, opciones, saldo, desbloqueos, estado de la plaza, ediciones e identidad del vecino principal. Guarda la entrega y el consumo del premio juntos. Evita cobrar dos veces al recargar. Si una partida de prueba anterior no es compatible, ofrece iniciar otra con confirmación en vez de implementar una migración completa.

<a id="fases-6-9"></a>
## Fases 6 a 9 (solo planificadas, no implementar todavía)

- **6. Más ubicaciones.** Catálogo de exteriores e interiores: establecimientos, canchas deportivas, mobiliario, espacios recreativos y lo que permitan Modern Exteriors e Interiors de LimeZu. Auditar los sprites antes de fijar el catálogo.
- **7. Actividades según el entorno.** Sistema reutilizable de puntos de interacción ligados a objetos y ubicaciones: posiciones accesibles, capacidad, reservas, animaciones, duración y condiciones. Actividades individuales y grupales (sentarse, deporte, descanso, visitar establecimientos, observar el mar), cada una con su límite de participantes.
- **8. Día y noche.** Hora peruana, iluminación, horarios, descanso, cumpleaños y eventos. Se conservan las especificaciones de `docs/PLAN.md`.
- **9. Diálogos.** Personalizados según nombre del jugador, personalidad, relaciones, recuerdos, ánimo, ubicación y actividad. Se conservan los requisitos ya escritos. Va después de las fases 6 y 7.

Las pruebas en ESP32-S3 y con el mando físico siguen pendientes hasta tener el hardware.

## Cómo validar y qué entregarme

- Compila y prueba el núcleo siguiendo las instrucciones del repositorio. Usa un directorio de compilación aparte. Ejemplo: `cmake -S core -B build`, `cmake --build build`, `ctest --test-dir build --output-on-failure` (añade la configuración si lo requiere el generador). Genera la web con `python web/build.py`. Si algo falla, informa del comando y motivo, no digas que pasó.
- Conserva las pruebas actuales y cambia solo las suposiciones obsoletas, como el ancho inicial y el recuento de cinco objetos en game_test.cpp. No elimines la prueba: comprueba las tres viviendas diferentes, la tienda, la plaza, sus accesos y las rutas al crecer o mover un objeto.
- Incluye pruebas de selección durante el movimiento, menú que no deja pasar toques, mapa a zoom mínimo y máximo, visita en curso, cambios de nombre sin perder familia o amistades y guardado y recarga de la nueva versión. Comprueba al menos los pasos 199 → 200 y 599 → 600 XP, salto de dos niveles, elegir después de guardar y recargar, desconexión del mando y rechazo de una segunda reclamación. Prueba con una copia temporal, no con mi partida real.
- Si puedes, realiza un recorrido solo táctil y otro solo con mando o entradas simuladas: crear, recorrer, ver un pensamiento, visitar, editar un vecino, guardar, volver y colocar un regalo. Comprueba nombres largos, más de tres vecinos y menús abiertos. Si falta el navegador o equipo, deja un procedimiento manual breve. No marques como probados los gráficos reales, el mando o la placa si no están disponibles.
- Al terminar, indica archivos cambiados, pruebas que sí se ejecutaron, pruebas pendientes y próximo paso. En mi PC actualizaré la copia, compilaré con mis PNG y abriré el resultado. No uses recursos externos para sustituir los gráficos locales. Si estás en modo chat, señala qué fase cubre el parche y qué archivos debo volver a compartir tras aplicarlo.
