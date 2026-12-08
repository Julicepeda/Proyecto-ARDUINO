# AquaAlerta · Guía de simulación y registro

Dos estaciones ESP32 intercambian eventos de nivel de agua por Wi-Fi y MQTT. El potenciómetro representa el nivel de un tanque. El LED rojo muestra el estado del último evento procesado por el receptor. El LED verde indica que el receptor confirmó el último evento del emisor dentro de su plazo.

## 1. Cargar los dos proyectos

1. Extrae `AquaAlerta.zip`. Abre dos proyectos nuevos de [ESP32 en Wokwi](https://wokwi.com/projects/new/esp32) en pestañas independientes. Identifícalos como **AquaAlerta — Emisor** y **AquaAlerta — Receptor**.
2. Copia el contenido de `01 Emisor/sketch.ino` y `01 Emisor/diagram.json` en las pestañas del mismo nombre del primer proyecto. Repite con `02_Receptor` en el segundo. El diagrama agrega todas las piezas y conexiones.
3. En ambos proyectos abre **Library Manager** → **+** y agrega **PubSubClient** de Nick O’Leary. Wokwi crea `libraries.txt`. Sustituye su contenido por el archivo incluido, que fija la versión 2.8. WiFi viene con el núcleo de ESP32. [Bibliotecas en Wokwi](https://docs.wokwi.com/guides/libraries)
4. Los sketches traen un mismo `GRUPO` generado para este paquete. Si lo compartes con otro equipo, cambia el valor en ambos proyectos por el mismo código breve y único de menos de 20 caracteres, con letras, números y guiones.
5. Inicia primero el receptor. Espera `IP local` y `Escuchando` en el monitor serie. Inicia el emisor y espera esos avisos y `Nivel inicial`. Mantén las dos simulaciones en marcha, preferiblemente en ventanas visibles lado a lado. Ambos monitores usan 115200 baudios.

## 2. Circuito y conexión

| Estación | Conexión |
| --- | --- |
| Emisor | Potenciómetro SIG → GPIO34, VCC → 3V3 y GND → GND |
| Emisor | GPIO25 → resistencia 330 Ω → ánodo del LED verde. Cátodo a GND |
| Receptor | GPIO26 → resistencia 330 Ω → ánodo del LED rojo. Cátodo a GND |

- **Wi-Fi** — `Wokwi-GUEST`, red abierta en canal 6. Cada proyecto muestra la IP de su interfaz simulada. El intercambio pasa por un intermediario externo. [Wi-Fi ESP32 en Wokwi](https://docs.wokwi.com/guides/esp32-wifi)
- **Intermediario** — `broker.hivemq.com:1883` vía TCP sin cifrado. Usa este servicio compartido solo con datos de la práctica. [Intermediario público de HiveMQ](https://www.hivemq.com/mqtt/public-mqtt-broker/)
- **Temas** — `poligran/s7/<GRUPO>/nivel` para eventos y `poligran/s7/<GRUPO>/recibos` para confirmaciones.
- **Evento** — `sesión|secuencia|porcentaje|estado`. La sesión cambia al reiniciar el emisor y la secuencia comienza en 1. El ADC de 12 bits se convierte a un porcentaje entero por truncamiento. El estado es `CRITICO` desde 75 % y `NORMAL` por debajo.
- **Publicación** — El emisor toma el nivel inicial como referencia. Publica al cruzar el umbral en cualquiera de los sentidos y sostener el nuevo estado por 250 ms. Un giro dentro del mismo estado deja la secuencia sin cambios.
- **Confirmación** — El receptor procesa el evento, actualiza su LED y publica la carga recibida íntegra en el tema de recibos. Durante los 5 s siguientes a TX, el emisor compara tema, longitud y todos los bytes. Al coincidir enciende el LED verde. Un nuevo evento lo apaga y reemplaza la espera anterior. Tras vencer el plazo, cualquier ACK de ese evento se descarta. El tiempo se mide con el reloj del ESP32 simulado.
- **Recuperación** — Las publicaciones se envían con QoS 0, sin retención y sin reenvío automático. El reinicio del receptor empieza con su LED rojo apagado. El próximo cruce del umbral produce un nuevo evento. [MQTT, QoS y retención en español](https://docs.aws.amazon.com/es_es/iot/latest/developerguide/mqtt.html) · [API de PubSubClient](https://pubsubclient.knolleary.net/api)

## 3. Pruebas A–D

Trabaja en orden, con el nivel inicial por debajo de 75 %. Gira el potenciómetro en un solo movimiento y suéltalo cerca del nivel objetivo. Los porcentajes de la tabla son metas aproximadas. Registra el porcentaje real de la línea `TX`. Espera el resultado antes de volver a mover el control.

| Prueba | Acción | Comportamiento esperado |
| --- | --- | --- |
| A | Con ambos proyectos activos, sube hacia 85 %. | `TX` y `RX` del mismo evento `CRITICO`. Rojo encendido. `ACK enviado` y `CONFIRMADO por receptor` con la misma cadena. Verde encendido. |
| B | Baja hacia 40 %. | Nueva secuencia con `NORMAL`. Rojo apagado. El verde vuelve a encenderse cuando llega el ACK exacto. |
| C | Detén solo el receptor. Sube hacia 85 % y deja correr el emisor por al menos 5 s de simulación. | `TX` de un nuevo evento `CRITICO`, verde apagado y `Sin confirmacion a los 5 s` para la misma cadena. |
| D | Reinicia el receptor y espera `Escuchando`. Baja hacia 40 %. | Nueva secuencia con `NORMAL`, recibida y confirmada. Rojo apagado y verde encendido tras el ACK. |

Para D, si también quieres demostrar visualmente la salida roja después de recuperar el enlace, vuelve a subir por encima de 75 % una vez confirmada la transición a `NORMAL` y registra ese evento adicional.

### Registro para el artículo

Conserva una captura de cada monitor y de los LED. Para A, B y D, busca la cadena completa que sigue a `TX` en `RX`, `ACK enviado` y `CONFIRMADO por receptor`. Para C, captura el receptor detenido y la línea de tiempo de espera del emisor. Si el emisor muestra `Sin publicacion MQTT`, registra el intento como fallo de publicación y repite C con el emisor conectado al broker.

| Prueba | Condición inicial y acción | Evento TX completo | Observación en emisor y receptor | Tiempo del ACK, si llegó | Captura y conclusión |
| --- | --- | --- | --- | --- | --- |
| A | | | | | |
| B | | | | | |
| C | | | | | |
| D | | | | | |

Si falta `IP local`, revisa internet y la placa ESP32. Si aparece IP pero falta `Escuchando`, espera el reintento de MQTT. Si hay TX sin RX con ambos activos, comprueba el grupo, el host y el tema del receptor. Si hay RX sin confirmación, revisa si el receptor registró `ACK enviado` y si el emisor seguía dentro del plazo. Si el potenciómetro se mueve sin producir TX, revisa que haya cruzado 75 % desde el lado opuesto.

## 4. Alcance para la entrega IEEE

Los archivos implementan la variante de simulación con Wi-Fi integrado en **dos ESP32**. La consigna pide **Arduino UNO + ESP8266 externo**, donde el UNO se comunica por UART con el módulo. El ESP8266 queda fuera del catálogo oficial de microcontroladores de Wokwi. Identifica en la metodología la plataforma usada para obtener cada evidencia. [Hardware compatible con Wokwi](https://docs.wokwi.com/getting-started/supported-hardware)

Dibuja el recorrido del dato desde el potenciómetro hasta el LED rojo y el regreso de la confirmación. Distingue en la discusión lo que demuestra la IP local, la publicación y el ACK de aplicación. Usa el registro para llenar el artículo en la plantilla del curso con las observaciones efectivas.
