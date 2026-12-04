
import cv2
import torch
from ultralytics import YOLO

# Configurar dispositivo
dispositivo = 0 if torch.cuda.is_available() else "cpu"

print("Dispositivo:", dispositivo)

# Cargar modelo YOLOv8 Nano
modelo = YOLO("yolov8n.pt")

# Abrir webcam
camara = cv2.VideoCapture(0)

camara.set(cv2.CAP_PROP_FRAME_WIDTH, 640)
camara.set(cv2.CAP_PROP_FRAME_HEIGHT, 480)

if not camara.isOpened():
    print("ERROR: No se pudo abrir la webcam")
    exit()

print("MINIBOT - Vision artificial iniciada")
print("Presiona Q para salir")

try:
    while True:

        ret, frame = camara.read()

        if not ret:
            print("Error al capturar imagen")
            break

        # Ejecutar inferencia
        resultados = modelo.predict(
            frame,
            imgsz=320,
            conf=0.50,
            device=dispositivo,
            verbose=False
        )

        resultado = resultados[0]

        # Mostrar detecciones
        imagen = resultado.plot()

        # Obtener informacion de los objetos
        for caja in resultado.boxes:

            clase = int(caja.cls.item())
            confianza = float(caja.conf.item())

            nombre = modelo.names[clase]

            x1, y1, x2, y2 = caja.xyxy[0].tolist()

            centro_x = (x1 + x2) / 2
            centro_y = (y1 + y2) / 2

            print(
                f"Objeto: {nombre} | "
                f"Confianza: {confianza:.2%} | "
                f"Centro: ({centro_x:.0f}, {centro_y:.0f})"
            )

        cv2.imshow("MINIBOT - Edge AI", imagen)

        if cv2.waitKey(1) & 0xFF == ord("q"):
            break

finally:
    camara.release()
    cv2.destroyAllWindows()
