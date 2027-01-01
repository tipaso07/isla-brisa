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

## Cumpleaños y calendario

**Base implementada · guardado 10.** Cada vecino guarda su fecha de nacimiento, no una edad fija. El núcleo calcula los años cumplidos según el día local del dispositivo. El reloj rápido de la isla no lo envejece. Los vecinos nacidos el 29 de febrero cumplen el 1 de marzo en años no bisiestos. La galería muestra la edad y el cumpleaños; Datos permite editar la fecha y ver la edad calculada. Las partidas v9 reciben un 1 de enero provisional según la edad guardada. Las v6–8 y los códigos IB2, que no incluían la fecha, parten de 20 años. Se puede corregir desde Vecinos → Editar → Datos sin perder otras propiedades.

**Pendiente · celebración.** Añadir aviso en el diario, diálogo especial, visitas de amigos y una opción de regalo. Guardar el último año celebrado por vecino para no repetir la recompensa al recargar. Probar el 29 de febrero, cambios de año, regresos tras varios días y sincronización del reloj de la placa. No confundir días simulados con fechas reales.

## Gustos y personalización

- La partida sortea los gustos una sola vez al crear al vecino. Hay al menos un favorito. Por alimento base: 20 % «No le gusta» y 10 % «Detesta». Son probabilidades, no cupos por persona. El resto se reparte entre neutral y positivo. Las recetas combinan sus ingredientes. No se editan los gustos; se descubren al comer. Se conservan los ya guardados.
- El editor usa capas de cuerpo, ojos, ropa y pelo. Con el generador de adultos completo hay 9 bases, 7 variantes de ojos y 29 cortes (26 con 7 tonos, 3 con 6). Mantener compatibles los identificadores anteriores y la ropa de cada vecino.
- Propuesta para más adelante: editor de píxeles **por capa**, empezando por una paleta que se aplique a todos los fotogramas. Para dibujos libres, guardar únicamente los píxeles modificados y usar anclajes por dirección y pose. Vista previa al caminar y opción de restaurar la capa original. Comprobar el coste de memoria y que los cambios no borren la ropa al cambiarse. Los gráficos originales permanecen en local.

## Diálogos y nombre del jugador (pendiente, después de ampliar las ubicaciones)

- **Inicio de partida.** Antes de crear a los vecinos, pedir al jugador su nombre y guardarlo con la partida. Es independiente del nombre del vecino principal. En partidas anteriores, pedirlo una sola vez si falta.
- **Al tocar a un vecino.** El vecino se dirige al jugador. Si está contento y lleva tiempo sin verlo, puede decir «¡Te extrañé, {nombre}!». Si tiene sueño en casa, «Hola, {nombre}. ¿Hablamos después de mi siesta?». Variar los saludos según su ánimo, el lugar y el tiempo desde la última charla. Evitar repetir la misma frase en cada toque.
- **Entre vecinos.** Al cruzarse mientras caminan, dos vecinos cercanos pueden saludarse y conversar sin que el jugador los toque. Elegir el tema según el lugar y el ánimo de ambos. Mostrar quién habla, alternar turnos y dejar que sigan su camino. Si siguen cerca, esperar antes de iniciar otra conversación.
- **Ejemplo en la plaza.** Un vecino animado propone: «¿Damos una vuelta por la fuente?». Otro, si está cansado, responde: «Mejor nos sentamos un rato. Desde aquí se ve el agua».
- **Al añadir ubicaciones.** Definir temas para cada sitio y frases generales de reserva. Probar que una charla espontánea no bloquee la ruta ni se superponga al diálogo con el jugador.
