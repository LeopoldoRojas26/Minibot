# MINIBOT Edge AI

**Proyecto final — Computación en Frontera (V0750)**  
Universidad de Guadalajara

## 1. Descripción

MINIBOT Edge AI es un robot interactivo que integra expresiones faciales, control web, movimiento Pan/Tilt y visión artificial. Su arquitectura distribuye el procesamiento entre un ESP32 convencional y una computadora con webcam, sin requerir servicios de inferencia en la nube.

El objetivo es demostrar la integración de los módulos desarrollados durante el semestre y agregar un comportamiento autónomo basado en la detección de objetos.

## 2. Prácticas integradas

| Práctica | Implementación |
|---|---|
| 1. RoboEyes | Expresiones y máquina de seis estados en una pantalla OLED. |
| 2. Desktop Companion | Control y monitoreo mediante dashboard web y Wi-Fi. |
| 3. Pan/Tilt | Dos servomotores, posiciones preestablecidas, límites y HOME. |
| 4. Visión artificial | Prueba local previa con FOMO e imagen estática; integración final con YOLOv8 y webcam en PC. |

## 3. Funcionalidad adicional

**Búsqueda automática y reacción autónoma ante objetos.**

- Entrada: captura de imágenes mediante la webcam.
- Procesamiento: YOLOv8 identifica el objeto objetivo (una botella por defecto).
- Decisión: el ESP32 interpreta el resultado recibido mediante HTTP.
- Respuesta: si no hay detección, realiza un barrido horizontal entre 75° y 105°; si encuentra el objeto, detiene el movimiento y muestra una expresión HAPPY. Si pierde el objeto, reinicia la búsqueda.
- Seguridad operativa: en modo automático, si no recibe información durante más de tres segundos, cambia al estado ERROR y ordena regresar a HOME.

## 4. Arquitectura

```mermaid
flowchart TD
    A[Webcam] --> B[PC: Python + OpenCV + YOLOv8]
    B -->|Wi-Fi / HTTP POST /vision| C[ESP32: máquina de estados]
    C --> D[OLED / RoboEyes]
    C --> E[Servomotores Pan/Tilt]
    F[Navegador web] <-->|HTTP| C
```

La computadora ejecuta la inferencia en tiempo real. El ESP32 aloja el servidor web, toma decisiones y controla los actuadores. El procesamiento es local y distribuido; no se envían imágenes a la nube. La descarga inicial de dependencias y pesos del modelo sí puede requerir Internet.

## 5. Materiales

- ESP32 convencional (no ESP32-S3).
- Pantalla OLED SSD1306 I2C de 128 × 64 píxeles.
- Dos servomotores SG90.
- Estructura Pan/Tilt, cables y protoboard.
- Fuente de 5 V adecuada para los servomotores.
- Computadora con webcam y conexión Wi-Fi.
- Cable USB de datos para el ESP32.

### Conexiones

| Componente | Terminal | Conexión |
|---|---|---|
| OLED | SDA | GPIO 4 |
| OLED | SCL | GPIO 5 |
| OLED | VCC | 3.3 V, si es compatible con el módulo |
| OLED | GND | GND |
| Servo PAN | Señal | GPIO 32 |
| Servo TILT | Señal | GPIO 33 |
| Ambos servos | VCC | Fuente externa de 5 V |
| Ambos servos | GND | GND común con ESP32 |

Dirección I2C: `0x3C`. Frecuencia de servos: 50 Hz. No alimentar los servos desde el pin 3V3. Verificar polaridad y capacidad de la fuente antes de conectar.

| Eje | Mínimo configurado | HOME | Máximo configurado |
|---|---:|---:|---:|
| PAN | 20° | 90° | 160° |
| TILT | 35° | 90° | 145° |

Estos límites corresponden al firmware; deben verificarse según el montaje físico para evitar esfuerzos mecánicos.

## 6. Estructura del proyecto

```text
MINIBOT-Edge-AI/
├── MINIBOT/
│   └── MINIBOT.ino
├── vision_integrada.py
└── README.md
```

El archivo `yolov8n.pt` se descarga al iniciar el modelo si no está disponible. Se recomienda conservarlo junto al programa Python para ejecuciones sin Internet. El código de la prueba FOMO previa no forma parte de esta estructura final.

## 7. Instalación y configuración

### 7.1 Arduino IDE

1. Instalar Arduino IDE y el paquete de placas ESP32 de Espressif Systems desde el gestor de placas.
2. Instalar las siguientes librerías desde el gestor de bibliotecas:
   - Adafruit GFX Library
   - Adafruit SSD1306
   - FluxGarage RoboEyes
   - ESP32Servo
3. Abrir `MINIBOT/MINIBOT.ino`.
4. Seleccionar la placa ESP32 correspondiente al hardware (no seleccionar ESP32-S3) y el puerto COM correcto.
5. Compilar y cargar el programa.
6. Abrir el monitor serial a `115200` baudios.

Las librerías `Wire`, `WiFi`, `WebServer` y `ESPmDNS` se proporcionan con el entorno Arduino para ESP32.

### 7.2 Conexión Wi-Fi

El firmware permite utilizar el punto de acceso del robot o configurar una red local mediante `STA_SSID` y `STA_PASS`.

Configuración predeterminada del punto de acceso:

- Red: `MINIBOT-ZEUS`
- Contraseña de demostración: `minibot2026`
- Dashboard utilizado en la prueba final: <http://minibot.local>
- Dirección alternativa en modo AP: <http://192.168.4.1>

Conectar la computadora a la red correspondiente y comprobar que el dashboard abre. Cambiar la contraseña predeterminada si se utiliza fuera de un entorno de demostración. No publicar credenciales de una red personal en GitHub.

### 7.3 Entorno Python (Windows)

Instalar Python (se recomienda 3.10 o 3.11) y abrir CMD en la carpeta del proyecto:

```cmd
python -m venv venv
venv\Scripts\activate
python -m pip install --upgrade pip
pip install ultralytics opencv-python requests
```

Ultralytics instala PyTorch como dependencia. El programa utiliza GPU CUDA si está disponible; de lo contrario utiliza CPU. No es obligatorio disponer de GPU.

### 7.4 Configuración de la visión

En `vision_integrada.py`, comprobar que la dirección coincida con la del robot. La configuración que funcionó en la integración final fue:

```python
URL = 'http://minibot.local'
OBJETIVO = 'bottle'
```

En la llamada `sesion.post(...)`, utilizar `timeout=2.0` si se necesita mayor tolerancia de espera. El modelo es `yolov8n.pt`, con tamaño de inferencia de 320 píxeles y umbral de confianza de 0.50. Para seleccionar otra clase compatible con el modelo, cambiar `OBJETIVO` por ejemplo a `person` o `cell phone`.

## 8. Ejecución

1. Encender el ESP32 y comprobar la alimentación de los componentes.
2. Conectar la computadora a la red del robot o a la red local compartida.
3. Abrir <http://minibot.local>.
4. Activar el entorno virtual y ejecutar:

   ```cmd
   python vision_integrada.py
   ```

5. Comprobar que aparece la ventana de la webcam y mensajes `ESP32 OK` en la consola.
6. Activar el modo automático desde el dashboard.
7. Colocar y retirar una botella frente a la webcam para observar las reacciones.
8. Presionar `q` en la ventana de visión para cerrar el programa. En modo automático, el robot debe entrar en ERROR al vencer el tiempo de comunicación.
9. Seleccionar el modo manual para volver a IDLE y HOME.

## 9. Máquina de estados

| ID | Estado | Comportamiento |
|---:|---|---|
| 1 | IDLE | Expresión normal y parpadeo. |
| 2 | BUSCANDO | Expresión de búsqueda; barrido horizontal en modo automático. |
| 3 | OBJETO_ENCONTRADO | Expresión HAPPY y animación de alegría. |
| 4 | ALERTA | Expresión ANGRY y efecto de movimiento. |
| 5 | ERROR_ROBOT | Expresión TIRED; retorno a HOME ante pérdida de comunicación en modo automático. |
| 6 | ESTADO_PROPIO | Expresión personalizada. |

Los seis estados pueden seleccionarse manualmente. El modo automático utiliza principalmente BUSCANDO, OBJETO_ENCONTRADO y ERROR_ROBOT.

## 10. Comunicación HTTP

| Método | Ruta | Función |
|---|---|---|
| GET | `/` | Dashboard web. |
| GET | `/status` | Información del robot en JSON. |
| GET | `/estado?id=1` | Selección manual de estado (1 a 6). |
| POST | `/vision` | Recepción de detecciones desde Python. |
| POST | `/modo?auto=1` | Activación del modo automático. |
| POST | `/modo?auto=0` | Desactivación del modo automático y retorno a HOME. |

Python envía aproximadamente cada 400 ms, sujeto a la velocidad de inferencia y red, los campos de formulario `detected` (0 o 1), `object` (clase objetivo) y `confidence` (valor entre 0 y 1).

Ejemplo de prueba manual desde CMD (con Python detenido):

```cmd
curl -X POST http://minibot.local/vision -d "detected=1&object=bottle&confidence=0.90"
```

Respuesta esperada: `OK`. Una solicitud aislada no mantiene activo el estado de detección indefinidamente.

## 11. Pruebas de funcionamiento

La integración general fue reportada como funcional. La siguiente matriz sirve para verificar y documentar individualmente los escenarios antes de la entrega; no representa resultados medidos de cada prueba.

| Prueba | Resultado esperado |
|---|---|
| Dashboard | Carga correctamente y permite cambiar estados. |
| Pan/Tilt | Movimiento dentro de los límites y retorno a HOME. |
| Sin objeto | Estado BUSCANDO y barrido horizontal. |
| Objeto detectado | Estado OBJETO_ENCONTRADO y detención del barrido. |
| Retirar objeto | Reinicio de la búsqueda. |
| Cerrar Python | ERROR y retorno a HOME después de superar el tiempo de espera. |
| Reiniciar Python | Recuperación de la comunicación y reacción según la detección. |

## 12. Problemas y soluciones

| Problema | Solución |
|---|---|
| Memoria insuficiente en la prueba FOMO de 96 × 96 | Reducción a 64 × 64 para la inferencia con imagen estática. |
| Ausencia de cámara en el ESP32 | Uso de webcam de PC y YOLOv8 para la integración final. |
| Error de conexión a 192.168.4.1 | Cambio de URL a `http://minibot.local`, dirección funcional en la prueba final. |
| Movimientos bloqueantes | Actualización de servos mediante `millis()` durante el funcionamiento normal. |

Si falla la comunicación, comprobar el dashboard y ejecutar `ping minibot.local`. Si el nombre no se resuelve, utilizar la IP real indicada en el monitor serial. Si la webcam no abre, cerrar otras aplicaciones que la utilicen o revisar el índice de `cv2.VideoCapture(0)`.

## 13. Limitaciones y mejoras futuras

- La inferencia YOLOv8 depende de una computadora externa y una conexión local con el ESP32.
- La webcam es fija: el barrido de la cabeza no cambia el campo de visión y no constituye seguimiento visual real.
- La prueba FOMO local fue independiente, con imagen estática; no se ejecuta simultáneamente en el firmware final.
- El dashboard y la API HTTP están destinados a una red de confianza, sin autenticación de aplicación ni cifrado TLS.
- Como mejoras futuras se propone incorporar una cámara montada sobre Pan/Tilt, seguimiento visual de lazo cerrado y modelos optimizados para inferencia embebida.

## 14. Tecnologías y referencias

- [Arduino ESP32](https://docs.espressif.com/projects/arduino-esp32/en/latest/)
- [FluxGarage RoboEyes](https://github.com/FluxGarage/RoboEyes)
- [Ultralytics YOLO](https://docs.ultralytics.com/)
- [OpenCV](https://docs.opencv.org/)

## 15. Conclusión

MINIBOT Edge AI integra visión artificial, comunicación local, control de actuadores y expresiones visuales en una arquitectura distribuida. La funcionalidad adicional demuestra un ciclo de entrada, procesamiento, decisión y respuesta autónoma, aprovechando los recursos disponibles sin depender de inferencia en la nube.
