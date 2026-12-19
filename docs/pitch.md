# Guion del pitch — Guardián Tsáchila (Equipo Tux)

Duración pensada: unos 5 minutos (4 de diapositivas y demo, más preguntas). Si el tiempo es menor, recorta la diapositiva 5.

**Antes de empezar (checklist):**
- Hotspot HONOR encendido; gateway y nodo con corriente.
- Celular del panel: datos móviles APAGADOS, conectado a `Guardian-Tsachila` (clave `rio12345`), abierto `http://192.168.4.1`.
- Telegram abierto en el grupo «Guardián Tsáchila» (ahí llegan las alertas).
- Balde con poca agua (verde). Una jarra de agua a mano.
- No mover el sensor antes del pitch (cada cambio de estado gasta un aviso de la IA).
- Plan B si algo falla: `http://192.168.4.1/?sim` muestra el panel con datos simulados.

---

## 1. Presentación (20 s)
> Buenas tardes. Somos el Equipo Tux y este es **Guardián Tsáchila**: un sistema de alerta temprana que avisa a las familias **antes** de que el río se desborde.

## 2. El problema (40 s)
> Con el Fenómeno de El Niño llegan lluvias fuertes y los ríos crecen de golpe. Hoy muchas inundaciones llegan **sin previo aviso**: las familias que viven cerca del río se enteran cuando el agua ya está en la puerta. No hay tiempo para sacar a los niños, a los animales o las cosas de la casa.
>
> El problema no es solo que el río crezca: es que **nadie avisa a tiempo**.

## 3. La solución (50 s)
> Guardián Tsáchila tiene dos partes.
> - Un **nodo** junto al río: un sensor ultrasónico mide el nivel del agua cada segundo, y un sensor de lluvia nos dice si está lloviendo.
> - Un **gateway** en la comunidad, que recibe los datos y avisa.
>
> No solo mide: calcula **a qué velocidad sube el agua y cuántos minutos faltan** para el nivel peligroso. Con eso muestra un semáforo: **verde** tranquilo, **amarillo** atención, **rojo** peligro, con luces y una alarma sonora.
>
> Además manda un aviso al celular por **Telegram**, escrito por inteligencia artificial en lenguaje sencillo, y tiene un **panel web** que funciona **aunque se caiga el internet**.

## ➜ Diapositiva del QR (15 s) — antes de la demo
> Escaneen este código y únanse al grupo de Telegram: las alertas que van a ver ahora les llegarán a ustedes en vivo, al mismo tiempo que a la comunidad.

(Dejar unos segundos para que escaneen; las alertas van al grupo «Guardián Tsáchila».)

## ➜ DEMO (1 min 30 s) — con la diapositiva del QR en pantalla
1. **Verde:** «Ahora el río está tranquilo: luz verde, panel en verde.» (enseñar el panel).
2. **Echar agua despacio** en el balde: «El agua sube… el sistema calcula el tiempo que queda… pasa a **amarillo**.» Enseñar el mensaje de Telegram que llega: «Este mensaje lo redactó la IA con los datos del sensor.»
3. **Seguir echando agua:** pasa a **rojo**, suena la alarma.
4. **Mantener el pulsador 1 segundo** (internet apagado): «Ahora simulamos que se cae el internet, como pasa en una emergencia. El panel, las luces y la alarma **siguen funcionando**: la comunidad sigue avisada.»
5. (Si sobra tiempo) mojar el sensor de lluvia: el panel muestra «Lloviendo».

## 4. Verificación: herramientas y uso de IA (50 s)
> Usamos dos **ESP32**, un sensor ultrasónico **HC-SR04** y un sensor de lluvia. Las placas hablan entre sí con **ESP-NOW**, que no necesita router ni internet.
>
> Usamos IA de dos formas, y queremos ser claros:
> - **Claude Code** nos ayudó a programar el firmware, el panel y la documentación. Nosotros armamos el hardware, probamos cada parte y decidimos qué hacer.
> - **Groq** (modelo gpt-oss-120b, y otro de respaldo) redacta el aviso. Si la IA falla o no hay internet, sale un **mensaje fijo**: **el aviso nunca se pierde**. Hoy nos pasó de verdad: se acabó el cupo gratuito y el respaldo funcionó.
>
> Usamos la **API de Telegram** para los avisos. Todo el código está en GitHub, con las pruebas que hicimos anotadas, incluidas las que fallaron.
>
> Lo único que trajimos hecho de antes fue crear el bot de Telegram y nuestras notas; todo lo demás lo construimos hoy.

## 5. Próximas mejoras (30 s)
> Para llevarlo a un río de verdad:
> - **Paneles solares y batería**, porque junto al río no hay enchufe.
> - **Varios nodos** a lo largo del río, para avisar aún antes.
> - **LoRa**, una radio de largo alcance para zonas rurales sin señal.
> - **Sirenas comunitarias y avisos por voz.**
> - Datos de **clima y lluvia** para predecir antes de que el río empiece a subir.

## 6. Cierre (15 s)
> Una alerta a tiempo puede ser la diferencia entre perderlo todo y ponerse a salvo. Somos el Equipo Tux, esto es **Guardián Tsáchila**. ¡Gracias! ¿Preguntas?

---

## Preguntas probables (respuestas cortas)
- **¿Y si se va la luz?** Ahora necesita corriente; la mejora es panel solar y batería. El nodo consume poco.
- **¿Y si no hay internet?** Las placas hablan por ESP-NOW sin internet; panel, luces y alarma siguen. Solo Telegram necesita internet.
- **¿Qué alcance tiene?** ESP-NOW llega a decenas de metros (más en campo abierto); para kilómetros usaríamos LoRa. No lo medimos hoy.
- **¿Cómo calcula el tiempo que queda?** Con la pendiente de las últimas 15 lecturas (cuántos cm sube por minuto) y la distancia hasta el nivel crítico.
- **¿Por qué no salta directo a rojo?** El estado sube de un escalón en uno para evitar falsas alarmas; el rojo lo da el nivel alto del agua.
- **¿Cuánto cuesta?** Dos ESP32 y dos sensores: componentes económicos (dar el precio real si lo conocen; no inventarlo).
- **¿Qué hizo la IA y qué hicieron ustedes?** Ver diapositiva 4: la IA programó con nosotros; nosotros cableamos, probamos y decidimos. Está anotado en `docs/uso-de-ia.md`.
