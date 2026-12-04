import time
import cv2
import torch
import requests
from ultralytics import YOLO

URL = 'http://minibot.local'
OBJETIVO = 'person'  # Cambiar por person, cell phone, etc.
modelo = YOLO('yolov8n.pt')
dispositivo = 0 if torch.cuda.is_available() else 'cpu'
camara = cv2.VideoCapture(0)
if not camara.isOpened():
    raise RuntimeError('No se pudo abrir la webcam')
sesion = requests.Session()
sesion.trust_env = False
ultimo = 0.0
try:
    while True:
        ok, frame = camara.read()
        if not ok:
            break
        r = modelo.predict(frame, imgsz=320, conf=0.50,
                           device=dispositivo, verbose=False)[0]
        candidatos = [b for b in r.boxes if modelo.names[int(b.cls.item())] == OBJETIVO]
        mejor = max(candidatos, key=lambda b: b.conf.item(), default=None)
        confianza = float(mejor.conf.item()) if mejor is not None else 0.0
        ahora = time.monotonic()
        if ahora - ultimo >= 0.4:
            ultimo = ahora
            try:
                respuesta = sesion.post(URL + '/vision', data={
                    'detected': int(mejor is not None), 'object': OBJETIVO,
                    'confidence': confianza}, timeout=0.6)
                respuesta.raise_for_status()
                print(f'ESP32 OK | {OBJETIVO}: {confianza:.1%}')
            except requests.RequestException as e:
                print('Error de comunicacion:', e)
        cv2.imshow('MINIBOT - Vision', r.plot())
        if cv2.waitKey(1) & 0xff == ord('q'):
            break
finally:
    camara.release()
    cv2.destroyAllWindows()
    sesion.close()
