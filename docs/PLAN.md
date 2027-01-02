# Plan hasta el 14 de febrero de 2027

| Fechas | Meta |
|---|---|
| 31 dic - 10 ene | Núcleo del mapa en C++ y prueba de pantalla y táctil |
| 11 - 24 ene | Personajes, relaciones, comida y preocupaciones |
| 25 ene - 2 feb | Creador web, código de importación y nube |
| 3 - 9 feb | Sprites, tutorial y pruebas reales |
| 10 - 13 feb | Solo arreglos |

Después del 14: mando BLE, emulador y conexión con proyectos.

## Metodología
Iteraciones de una semana que terminan en algo jugable. Una rama por función y pruebas para las reglas.

## Fases siguientes

Antes de la 5 está la convivencia de la 4.3 (soltar encima, charlas por temas, mediación), pendiente de prueba manual: ver `Prompt-para-Claude.md`. De la 5 en adelante no hay nada nuevo implementado.

| Fase | Contenido |
|---|---|
| 5 | Fuente de los Deseos, tienda, progreso y recompensas |
| 6 | Más ubicaciones e interiores con LimeZu (auditar sprites antes): establecimientos, canchas, mobiliario y recreación |
| 7 | Puntos de interacción reutilizables y actividades individuales o grupales, con cupo, reserva, animación, duración y condiciones |
| 8 | Día y noche en hora peruana, iluminación, horarios, descanso, cumpleaños y eventos |
| 9 | Diálogos personalizados y contextuales, después de las fases 6 y 7 |

El resto de pendientes de este documento se mantiene. ESP32-S3 y mando físico: pendientes hasta tener el hardware.

## Cumpleaños y calendario

**Base implementada · guardado 10.** Cada vecino guarda su fecha de nacimiento, no una edad fija. El núcleo calcula los años cumplidos según el día local del dispositivo. El reloj rápido de la isla no lo envejece. Los vecinos nacidos el 29 de febrero cumplen el 1 de marzo en años no bisiestos. La galería muestra la edad y el cumpleaños; Datos permite editar la fecha y ver la edad calculada. Las partidas v9 reciben un 1 de enero provisional según la edad guardada. Las v6–8 y los códigos IB2, que no incluían la fecha, parten de 20 años. Se puede corregir desde Vecinos → Editar → Datos sin perder otras propiedades.

**Pendiente · celebración.** Añadir aviso en el diario, diálogo especial, visitas de amigos y una opción de regalo. Guardar el último año celebrado por vecino para no repetir la recompensa al recargar. Probar el 29 de febrero, cambios de año, regresos tras varios días y sincronización del reloj de la placa. No confundir días simulados con fechas reales.

## Gustos y personalización

- **Primer bocado.** El núcleo decide cuando el vecino come por primera vez ese plato, no al crearlo, cocinar, servir sin éxito ni entregar el regalo. Guarda la respuesta por vecino y plato, aunque sea neutral o haya comido sin el jugador. Cada receta nueva tiene su propia tirada, sin sumar los ingredientes. Se mantienen las reacciones ya conocidas al importar una partida anterior. No hay editor de gustos.
- **Probabilidades.** 10 % «Detesta» y 20 % «No le gusta», no cupos por persona. En las comidas base se garantiza un favorito al probarlas todas. Las recetas admiten desde «Detesta» hasta «Le encanta».
- **Vida sin cámara.** De día predominan los paseos y las salidas a lugares públicos; también descansan en su propia casa y reciben visitas. De noche vuelven a dormir. El mapa, las otras habitaciones y la recuperación de hasta 72 horas reales completas no necesitan una cámara para moverlos. Solo se pausa por interacción directa o edición.
- **Encuentro en casa (fase 4).** El anfitrión y la visita reservan un lugar libre, se miran y se turnan. Una tercera persona espera. El núcleo aplica la regla social una sola vez. Si el dueño se va o cae la noche, se cancela; cerrar la vista no interrumpe la visita. Las frases contextuales completas se dejan para el bloque final de diálogos.
- El editor usa capas de cuerpo, ojos, ropa y pelo. Con el generador de adultos completo hay 9 bases, 7 variantes de ojos y 29 cortes (26 con 7 tonos, 3 con 6). Mantener compatibles los identificadores anteriores y la ropa de cada vecino.
- Propuesta para más adelante: editor de píxeles **por capa**, empezando por una paleta que se aplique a todos los fotogramas. Para dibujos libres, guardar únicamente los píxeles modificados y usar anclajes por dirección y pose. Vista previa al caminar y opción de restaurar la capa original. Comprobar el coste de memoria y que los cambios no borren la ropa al cambiarse. Los gráficos originales permanecen en local.

## Diálogos y nombre del jugador (pendiente, después de ampliar las ubicaciones)

- **Inicio de partida.** Antes de crear a los vecinos, pedir al jugador su nombre y guardarlo con la partida. Es independiente del nombre del vecino principal. En partidas anteriores, pedirlo una sola vez si falta.
- **Al tocar a un vecino.** El vecino se dirige al jugador. Si está contento y lleva tiempo sin verlo, puede decir «¡Te extrañé, {nombre}!». Si tiene sueño en casa, «Hola, {nombre}. ¿Hablamos después de mi siesta?». Variar los saludos según su ánimo, el lugar y el tiempo desde la última charla. Evitar repetir la misma frase en cada toque.
- **Entre vecinos.** Al cruzarse mientras caminan, dos vecinos cercanos pueden saludarse y conversar sin que el jugador los toque. Elegir el tema según el lugar y el ánimo de ambos. Mostrar quién habla, alternar turnos y dejar que sigan su camino. Si siguen cerca, esperar antes de iniciar otra conversación.
- **Ejemplo en la plaza.** Un vecino animado propone: «¿Damos una vuelta por la fuente?». Otro, si está cansado, responde: «Mejor nos sentamos un rato. Desde aquí se ve el agua».
- **Al añadir ubicaciones.** Definir temas para cada sitio y frases generales de reserva. Probar que una charla espontánea no bloquee la ruta ni se superponga al diálogo con el jugador.

## Ciclo de día y noche en Perú (reloj y descanso activos; luz y eventos pendientes)

**Ya implementado:** la pantalla muestra la hora de Perú y los vecinos duermen de 23:00 a 04:00. Al recuperar tiempo sin jugar, cada hora perdida usa su hora real. El hambre, los viajes y los límites diarios siguen con las horas rápidas de la isla.

- **Reloj.** Basar los horarios en la hora real de Perú (`America/Lima`) aunque cambie la zona del navegador. No usar las horas aceleradas del simulador para decidir si el jugador ya se fue a dormir. Mantener separados calendario, tiempo de simulación y animaciones. Prever hora válida para la placa y funcionamiento sin conexión.
- **Luz.** Amanecer, día, atardecer y noche con transiciones graduales de paleta pixel art. Iluminar ventanas y faroles. No oscurecer nombres, flechas, diálogos ni controles.
- **Descanso.** Franja de sueño del jugador configurable en hora peruana. Por la noche los vecinos terminan sus actividades, vuelven a casa y descansan; por la mañana retoman rutinas distintas. Si hay una ficha, un editor o un traslado abierto, esperar a que sea seguro. No deducir que el jugador duerme por dejar la cámara quieta.
- **Eventos.** Variar horarios, visitas y actividades por momento del día y ubicación. Al reanudar o recargar, reconstruir la franja correcta sin adelantar dos veces el día ni repetir recompensas. Verificar medianoche, reloj sin conexión, cambio de zona del sistema y guardados anteriores.
