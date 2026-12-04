
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <FluxGarage_RoboEyes.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <ESP32Servo.h>

// ==================================================
// CONFIGURACION OLED
// ==================================================

#define SDA_PIN 4
#define SCL_PIN 5

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
#define OLED_ADDRESS 0x3C

Adafruit_SSD1306 display(
  SCREEN_WIDTH,
  SCREEN_HEIGHT,
  &Wire,
  OLED_RESET
);

RoboEyes<Adafruit_SSD1306> roboEyes(display);

// ==================================================
// CONFIGURACION WIFI
// ==================================================

const char* AP_SSID = "MINIBOT-ZEUS";
const char* AP_PASS = "minibot2026";

// Escribe tus datos de Wi-Fi si quieres conectarte
// a una red local. Déjalos vacíos para usar solo AP.
const char* STA_SSID = "MEGACABLE-2.4G-60A3";
const char* STA_PASS = "DEJCvhT6hh";

WebServer server(80);

// ==================================================
// CONFIGURACION SERVOMOTORES PAN / TILT
// ==================================================

#define PAN_PIN 32
#define TILT_PIN 33

Servo servoPan;
Servo servoTilt;

// Limites PAN
const int PAN_MIN = 20;
const int PAN_HOME = 90;
const int PAN_MAX = 160;

// Limites TILT
const int TILT_MIN = 35;
const int TILT_HOME = 90;
const int TILT_MAX = 145;

// Presets
const int PAN_LEFT = 40;
const int PAN_RIGHT = 140;

const int TILT_UP = 55;
const int TILT_DOWN = 125;

// Posiciones actuales
int panActual = PAN_HOME;
int tiltActual = TILT_HOME;

// Zona muerta y ganancia de error
const int ZONA_MUERTA = 5;

const float GANANCIA_X = 0.5;
const float GANANCIA_Y = 0.5;

// ==================================================
// ESTADOS DEL ROBOT
// ==================================================

enum EstadoRobot : uint8_t {
  IDLE = 1,
  BUSCANDO = 2,
  OBJETO_ENCONTRADO = 3,
  ALERTA = 4,
  ERROR_ROBOT = 5,
  ESTADO_PROPIO = 6
};

const uint8_t MIN_ESTADO = 1;
const uint8_t MAX_ESTADO = 6;

volatile uint8_t estadoActual = IDLE;
volatile bool estadoCambiado = true;

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

// ==================================================
// NOMBRES DE ESTADOS
// ==================================================

const char* nombreEstado(uint8_t e) {

  switch (e) {

    case IDLE:
      return "IDLE";

    case BUSCANDO:
      return "BUSCANDO";

    case OBJETO_ENCONTRADO:
      return "OBJETO_ENCONTRADO";

    case ALERTA:
      return "ALERTA";

    case ERROR_ROBOT:
      return "ERROR_ROBOT";

    case ESTADO_PROPIO:
      return "ESTADO_PROPIO";

    default:
      return "DESCONOCIDO";
  }
}

const char* descEstado(uint8_t e) {

  switch (e) {

    case IDLE:
      return "En espera, parpadeo suave";

    case BUSCANDO:
      return "Explorando el entorno";

    case OBJETO_ENCONTRADO:
      return "Objetivo localizado";

    case ALERTA:
      return "Advertencia activa";

    case ERROR_ROBOT:
      return "Fallo interno";

    case ESTADO_PROPIO:
      return "Vigilancia lateral";

    default:
      return "";
  }
}

// ==================================================
// CAMBIO DE ESTADO
// ==================================================

void setEstado(uint8_t nuevo) {

  if (nuevo < MIN_ESTADO || nuevo > MAX_ESTADO) {
    return;
  }

  portENTER_CRITICAL(&mux);

  if (nuevo != estadoActual) {
    estadoActual = nuevo;
    estadoCambiado = true;
  }

  portEXIT_CRITICAL(&mux);
}

// ==================================================
// CONTROL DE SERVOMOTORES
// ==================================================

int panDestino = PAN_HOME, tiltDestino = TILT_HOME;
bool automatico = false, visionRecibida = false, detectado = false;
unsigned long ultimaVision = 0, ultimoPaso = 0, ultimoBarrido = 0;
String objeto = "";
float confianza = 0;
bool derecha = false;
void moverPanTilt(int p, int t) {
  panDestino = constrain(p, PAN_MIN, PAN_MAX);
  tiltDestino = constrain(t, TILT_MIN, TILT_MAX);
}
void actualizarServos() {
  if (millis() - ultimoPaso < 10) return;
  ultimoPaso = millis();
  if (panActual != panDestino) { panActual += panActual < panDestino ? 1 : -1; servoPan.write(panActual); }
  if (tiltActual != tiltDestino) { tiltActual += tiltActual < tiltDestino ? 1 : -1; servoTilt.write(tiltActual); }
}
void actualizarAuto() {
  if (!automatico) return;
  if (!visionRecibida || millis() - ultimaVision > 3000) {
    setEstado(ERROR_ROBOT); moverPanTilt(PAN_HOME,TILT_HOME); return;
  }
  if (detectado) {
    if (estadoActual != OBJETO_ENCONTRADO) moverPanTilt(panActual,tiltActual);
    setEstado(OBJETO_ENCONTRADO);
  } else {
    setEstado(BUSCANDO);
    if (millis() - ultimoBarrido >= 1200) {
      ultimoBarrido = millis(); derecha = !derecha;
      moverPanTilt(PAN_HOME + (derecha ? 15 : -15), TILT_HOME);
    }
  }
}
void handleVision() {
  if (!server.hasArg("detected") || (server.arg("detected") != "0" && server.arg("detected") != "1")) {
    server.send(400,"text/plain","detected debe ser 0 o 1"); return;
  }
  detectado = server.arg("detected") == "1";
  objeto = detectado ? server.arg("object") : "";
  confianza = detectado ? constrain(server.arg("confidence").toFloat(),0.0f,1.0f) : 0;
  ultimaVision = millis(); visionRecibida = true;
  server.send(200,"text/plain","OK");
}
void handleModo() {
  if (server.arg("auto") != "0" && server.arg("auto") != "1") { server.send(400,"text/plain","auto debe ser 0 o 1"); return; }
  automatico = server.arg("auto") == "1";
  if (!automatico) { setEstado(IDLE); moverPanTilt(PAN_HOME,TILT_HOME); }
  server.send(200,"text/plain","OK");
}

// ==================================================
// POSICION HOME
// ==================================================

void regresarHome() {

  Serial.println("\n[HOME]");
  Serial.println("Regresando al centro...");

  moverPanTilt(PAN_HOME, TILT_HOME);

  Serial.println("HOME solicitado.");
}

// ==================================================
// PRESETS
// ==================================================

void presetCenter() {

  Serial.println("[PRESET] CENTER");

  moverPanTilt(
    PAN_HOME,
    TILT_HOME
  );
}

void presetLeft() {

  Serial.println("[PRESET] LEFT");

  moverPanTilt(
    PAN_LEFT,
    TILT_HOME
  );
}

void presetRight() {

  Serial.println("[PRESET] RIGHT");

  moverPanTilt(
    PAN_RIGHT,
    TILT_HOME
  );
}

void presetUp() {

  Serial.println("[PRESET] UP");

  moverPanTilt(
    PAN_HOME,
    TILT_UP
  );
}

void presetDown() {

  Serial.println("[PRESET] DOWN");

  moverPanTilt(
    PAN_HOME,
    TILT_DOWN
  );
}

// ==================================================
// PRUEBA DE ERROR X/Y SIMULADO
// ==================================================

void esperarMovimiento() {
  while (panActual != panDestino || tiltActual != tiltDestino) { actualizarServos(); roboEyes.update(); delay(1); }
}
void pruebaErrorXY(float errorX, float errorY) {

  Serial.println("\n================================");
  Serial.println("       PRUEBA ERROR X/Y");
  Serial.println("================================");

  // Cada prueba inicia desde HOME
  regresarHome(); esperarMovimiento();

  Serial.printf(
    "Error X: %.2f\n",
    errorX
  );

  Serial.printf(
    "Error Y: %.2f\n",
    errorY
  );

  // Comprobar zona muerta
  if (
    fabs(errorX) <= ZONA_MUERTA &&
    fabs(errorY) <= ZONA_MUERTA
  ) {

    Serial.println(
      "Dentro de la zona muerta."
    );

    Serial.println(
      "No se requiere movimiento."
    );

    regresarHome();

    return;
  }

  // Convertir error a movimiento angular
  int nuevoPan =
    PAN_HOME + (int)(errorX * GANANCIA_X);

  int nuevoTilt =
    TILT_HOME + (int)(errorY * GANANCIA_Y);

  Serial.println(
    "Aplicando correccion..."
  );

  moverPanTilt(
    nuevoPan,
    nuevoTilt
  );

  esperarMovimiento();
  Serial.println(
    "Correccion realizada."
  );

  unsigned long inicio = millis();
  while (millis()-inicio < 1500) { roboEyes.update(); delay(1); }

  regresarHome();

  Serial.println(
    "Prueba X/Y terminada."
  );
}

// ==================================================
// MOVIMIENTO MANUAL
// ==================================================

void moverPanManual(int angulo) {

  Serial.printf(
    "[MANUAL] PAN solicitado: %d\n",
    angulo
  );

  moverPanTilt(
    angulo,
    tiltActual
  );
}

void moverTiltManual(int angulo) {

  Serial.printf(
    "[MANUAL] TILT solicitado: %d\n",
    angulo
  );

  moverPanTilt(
    panActual,
    angulo
  );
}

// ==================================================
// CONTROL DE ROBOEYES
// ==================================================

void limpiarEfectos() {

  roboEyes.setAutoblinker(OFF, 0, 0);
  roboEyes.setIdleMode(OFF, 2, 2);
  roboEyes.setHFlicker(OFF, 0);
  roboEyes.setVFlicker(OFF, 0);

  roboEyes.setCuriosity(OFF);
  roboEyes.setMood(DEFAULT);
  roboEyes.setPosition(DEFAULT);

  roboEyes.open();
}

void mostrarEstado(uint8_t estado) {

  limpiarEfectos();

  switch (estado) {

    case IDLE:

      roboEyes.setMood(DEFAULT);
      roboEyes.setAutoblinker(ON, 3, 2);
      roboEyes.setIdleMode(ON, 2, 2);

      break;

    case BUSCANDO:

      roboEyes.setMood(DEFAULT);
      roboEyes.setCuriosity(ON);
      roboEyes.setIdleMode(ON, 1, 1);

      break;

    case OBJETO_ENCONTRADO:

      roboEyes.setMood(HAPPY);
      roboEyes.setPosition(DEFAULT);
      roboEyes.anim_laugh();

      break;

    case ALERTA:

      roboEyes.setMood(ANGRY);
      roboEyes.setHFlicker(ON, 2);

      break;

    case ERROR_ROBOT:

      roboEyes.setMood(TIRED);
      roboEyes.anim_confused();

      break;

    case ESTADO_PROPIO:

      roboEyes.setMood(DEFAULT);
      roboEyes.setPosition(NE);
      roboEyes.setVFlicker(ON, 1);

      break;
  }

  Serial.printf(
    "[ESTADO] -> %s\n",
    nombreEstado(estado)
  );
}

// ==================================================
// DASHBOARD WEB
// ==================================================

const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="es">

<head>

<meta charset="utf-8">

<meta name="viewport"
content="width=device-width,initial-scale=1">

<title>MINIBOT Dashboard</title>

<style>

:root {
  --bg:#0b0e14;
  --card:#151a24;
  --line:#232b3a;
  --txt:#e6edf7;
  --dim:#8b97ab;
  --acc:#4cc2ff;
}

* {
  box-sizing:border-box;
}

body {
  margin:0;
  min-height:100vh;
  background:radial-gradient(
    circle at 20% 0%,
    #16202e,
    #0b0e14 60%
  );

  font-family:system-ui,"Segoe UI",sans-serif;
  color:var(--txt);

  display:flex;
  flex-direction:column;
  align-items:center;

  padding:28px 16px 60px;
}

h1 {
  font-size:1.5rem;
  letter-spacing:.22em;
  margin:0 0 4px;
  font-weight:600;
}

.sub {
  color:var(--dim);
  font-size:.78rem;
  letter-spacing:.12em;
  text-transform:uppercase;
  margin:0 0 26px;
}

.card {
  background:var(--card);
  border:1px solid var(--line);
  border-radius:14px;
  padding:16px;
  width:100%;
  max-width:520px;
}

.grid {
  display:grid;
  grid-template-columns:1fr 1fr;
  gap:10px;
}

button {
  font:inherit;
  color:var(--txt);
  background:#1c2432;
  border:1px solid var(--line);
  border-radius:10px;
  padding:14px 10px;
  text-align:left;
  cursor:pointer;
  transition:.15s;
}

button small {
  display:block;
  color:var(--dim);
  font-size:.7rem;
  margin-top:4px;
}

button:hover {
  border-color:var(--acc);
  transform:translateY(-1px);
}

button.on {
  background:#0d2b3d;
  border-color:var(--acc);
  box-shadow:0 0 0 1px var(--acc) inset;
}

#tele {
  margin-top:16px;
  border-top:1px solid var(--line);
  padding-top:14px;
  font-size:.82rem;
  color:var(--dim);
}

#tele b {
  color:var(--txt);
  font-weight:600;
}

.dot {
  display:inline-block;
  width:8px;
  height:8px;
  border-radius:50%;
  background:#3ddc84;
  margin-right:6px;
}

.dot.bad {
  background:#ff5c5c;
}

#log {
  margin-top:10px;
  font-family:monospace;
  font-size:.72rem;
  color:var(--dim);
  max-height:90px;
  overflow:auto;
}

</style>
</head>

<body>

<h1>MINIBOT</h1>

<p class="sub">
ESP32 · Control de estados
</p>

<div class="card">

  <div class="grid" id="grid"></div>

  <div class="grid" style="margin-top:10px"><button onclick="modo(1)">Automatico</button><button onclick="modo(0)">Manual / HOME</button></div>
  <div id="tele">

    <span class="dot" id="dot"></span>

    <b id="est">—</b>

    <br>

    <span id="meta"></span>

    <div id="log"></div>

  </div>

</div>

<script>

const ESTADOS = [

  {id:1,n:"IDLE",d:"En espera"},
  {id:2,n:"BUSCANDO",d:"Explorando"},
  {id:3,n:"ENCONTRADO",d:"Objetivo localizado"},
  {id:4,n:"ALERTA",d:"Advertencia"},
  {id:5,n:"ERROR",d:"Fallo interno"},
  {id:6,n:"VIGILANCIA",d:"Eje propio"}

];

const grid = document.getElementById("grid");

const logEl = document.getElementById("log");

let actual = 0;

function log(t) {

  const p = document.createElement("div");

  p.textContent =
    new Date().toLocaleTimeString() + "  " + t;

  logEl.prepend(p);
}

ESTADOS.forEach(e => {

  const b = document.createElement("button");

  b.innerHTML =
    `${e.id}. ${e.n}<small>${e.d}</small>`;

  b.onclick = () => enviar(e.id,e.n);

  b.dataset.id = e.id;

  grid.appendChild(b);

});

async function enviar(id,nombre) {

  try {

    const r = await fetch(
      "/estado?id=" + id,
      {cache:"no-store"}
    );

    if (!r.ok) {
      throw new Error("HTTP " + r.status);
    }

    log("Comando enviado: " + nombre);

    refrescar();

  } catch(err) {

    log("Error: " + err.message);

  }
}

async function modo(a) {
  try { const r = await fetch("/modo?auto="+a,{method:"POST"}); if(!r.ok) throw Error(r.status); refrescar(); } catch(e) { log("Error: "+e.message); }
}
async function refrescar() {

  try {

    const r = await fetch(
      "/status",
      {cache:"no-store"}
    );

    const d = await r.json();

    document.getElementById("est").textContent =
      d.nombre + " (#" + d.estado + ")";

    document.getElementById("meta").textContent =
      "Uptime " + d.uptime_s +
      "s · Heap " + d.heap_libre +
      " B · RSSI " + d.rssi +
      " dBm · IP " + d.ip + " · " + (d.auto?"AUTO":"MANUAL") + " · PAN " + d.pan + " · TILT " + d.tilt + " · Vision " + (d.detected ? (d.confidence*100).toFixed(1)+"%" : "sin deteccion reciente");

    document.getElementById("dot").className =
      "dot" + (d.wifi ? "" : " bad");

    if (d.estado !== actual) {

      actual = d.estado;

      document.querySelectorAll("#grid button")
        .forEach(b => {

          b.classList.toggle(
            "on",
            +b.dataset.id === actual
          );

        });

    }

  } catch(err) {

    document.getElementById("dot").className =
      "dot bad";

    document.getElementById("est").textContent =
      "Sin conexión";

  }
}

refrescar();

setInterval(refrescar,2000);

</script>

</body>
</html>
)rawliteral";

// ==================================================
// HANDLERS WEB
// ==================================================

void handleRoot() {

  server.send_P(
    200,
    "text/html; charset=utf-8",
    DASHBOARD_HTML
  );
}

void handleStatus() {

  uint8_t e;

  portENTER_CRITICAL(&mux);

  e = estadoActual;

  portEXIT_CRITICAL(&mux);

  String json = "{";

  json += "\"estado\":" + String(e) + ",";

  json += "\"nombre\":\"" +
          String(nombreEstado(e)) + "\",";

  json += "\"descripcion\":\"" +
          String(descEstado(e)) + "\",";

  json += "\"uptime_s\":" +
          String(millis() / 1000) + ",";

  json += "\"heap_libre\":" +
          String(ESP.getFreeHeap()) + ",";

  json += "\"rssi\":" +
          String(WiFi.RSSI()) + ",";

  json += "\"ip\":\"" +
          (WiFi.status() == WL_CONNECTED ? WiFi.localIP() : WiFi.softAPIP()).toString() + "\", ";

  json += "\"wifi\":" +
          String(
            (WiFi.status() == WL_CONNECTED || WiFi.softAPgetStationNum() > 0)
            ? "true"
            : "false"
          );

  json += ",\"auto\":" + String(automatico ? "true" : "false");
  json += ",\"pan\":" + String(panActual);
  json += ",\"tilt\":" + String(tiltActual);
  json += ",\"detected\":" + String(detectado && visionRecibida && millis()-ultimaVision <= 3000 ? "true" : "false");
  json += ",\"confidence\":" + String(confianza,3);
  json += "}";

  server.sendHeader(
    "Cache-Control",
    "no-store"
  );

  server.send(
    200,
    "application/json; charset=utf-8",
    json
  );
}

void handleSetEstado() {

  if (!server.hasArg("id")) {

    server.send(
      400,
      "application/json",
      "{\"error\":\"falta parametro id\"}"
    );

    return;
  }

  int id = server.arg("id").toInt();

  if (
    id < MIN_ESTADO ||
    id > MAX_ESTADO
  ) {

    server.send(
      422,
      "application/json",
      "{\"error\":\"id fuera de rango 1-6\"}"
    );

    return;
  }

  automatico = false;
  moverPanTilt(panActual,tiltActual);
  setEstado((uint8_t)id);

  String json = "{\"ok\":true,\"estado\":" +
                String(id) +
                ",\"nombre\":\"" +
                String(nombreEstado(id)) +
                "\"}";

  server.send(
    200,
    "application/json; charset=utf-8",
    json
  );
}

void handleNotFound() {

  server.send(
    404,
    "application/json",
    "{\"error\":\"ruta no encontrada\"}"
  );
}

// ==================================================
// CONEXION WIFI
// ==================================================

void conectarRed() {

  if (strlen(STA_SSID) > 0) {

    Serial.printf(
      "Conectando a %s",
      STA_SSID
    );

    WiFi.mode(WIFI_AP_STA);

    WiFi.begin(
      STA_SSID,
      STA_PASS
    );

    uint8_t intentos = 0;

    while (
      WiFi.status() != WL_CONNECTED &&
      intentos < 20
    ) {

      delay(500);

      Serial.print(".");

      intentos++;
    }

    Serial.println();

    if (WiFi.status() == WL_CONNECTED) {

      Serial.print("Wi-Fi OK, IP: ");

      Serial.println(WiFi.localIP());

    }
    else {

      Serial.println(
        "No se pudo conectar a la red local"
      );
    }

  }
  else {

    WiFi.mode(WIFI_AP);
  }

  WiFi.softAP(
    AP_SSID,
    AP_PASS
  );

  Serial.println();

  Serial.print("AP activo: ");

  Serial.println(AP_SSID);

  Serial.print("Dashboard: http://");

  Serial.println(WiFi.softAPIP());

  if (MDNS.begin("minibot")) {

    MDNS.addService(
      "http",
      "tcp",
      80
    );
  }
}

// ==================================================
// INFORMACION EN OLED
// ==================================================

void mostrarIPEnPantalla() {

  display.clearDisplay();

  display.setTextColor(SSD1306_WHITE);

  display.setTextSize(1);

  display.setCursor(0, 8);

  display.println("MINIBOT listo");

  display.println();

  display.println("AP: " + String(AP_SSID));

  display.println(
    "http://" + WiFi.softAPIP().toString()
  );

  if (WiFi.status() == WL_CONNECTED) {

    display.println();

    display.println(
      "LAN: " + WiFi.localIP().toString()
    );
  }

  display.display();

  delay(3000);
}

// ==================================================
// COMANDOS SERIAL
// ==================================================

void mostrarAyuda() {

  Serial.println("\n====== COMANDOS MINIBOT ======");

  Serial.println("1-6       Estados RoboEyes");

  Serial.println("H         HOME");

  Serial.println("C         CENTER");

  Serial.println("L         LEFT");

  Serial.println("R         RIGHT");

  Serial.println("U         UP");

  Serial.println("D         DOWN");

  Serial.println("P120      PAN a 120 grados");

  Serial.println("T110      TILT a 110 grados");

  Serial.println("E 20 -15  Error simulado X/Y");

  Serial.println("E 3 2     Prueba zona muerta");

  Serial.println("HELP      Mostrar ayuda");

  Serial.println("==============================\n");
}

void leerComandoSerial() {

  if (!Serial.available()) {
    return;
  }

  String comando =
    Serial.readStringUntil('\n');

  comando.trim();

  comando.toUpperCase();

  if (comando.length() == 0) {
    return;
  }

  automatico = false;
  moverPanTilt(panActual,tiltActual);
  // Estados originales RoboEyes
  if (comando.length() == 1) {

    char c = comando.charAt(0);

    if (c >= '1' && c <= '6') {

      setEstado((uint8_t)(c - '0'));

      return;
    }
  }

  // HOME
  if (
    comando == "H" ||
    comando == "HOME"
  ) {

    regresarHome();
  }

  // CENTER
  else if (
    comando == "C" ||
    comando == "CENTER"
  ) {

    presetCenter();
  }

  // LEFT
  else if (
    comando == "L" ||
    comando == "LEFT"
  ) {

    presetLeft();
  }

  // RIGHT
  else if (
    comando == "R" ||
    comando == "RIGHT"
  ) {

    presetRight();
  }

  // UP
  else if (
    comando == "U" ||
    comando == "UP"
  ) {

    presetUp();
  }

  // DOWN
  else if (
    comando == "D" ||
    comando == "DOWN"
  ) {

    presetDown();
  }

  // PAN MANUAL
  else if (comando.startsWith("P")) {

    String valor = comando.substring(1);

    if (valor.length() > 0) {

      moverPanManual(valor.toInt());

    }
    else {

      Serial.println("Formato: P120");
    }
  }

  // TILT MANUAL
  else if (comando.startsWith("T")) {

    String valor = comando.substring(1);

    if (valor.length() > 0) {

      moverTiltManual(valor.toInt());

    }
    else {

      Serial.println("Formato: T110");
    }
  }

  // ERROR X/Y
  else if (comando.startsWith("E ")) {

    float x, y;

    if (
      sscanf(
        comando.c_str(),
        "E %f %f",
        &x,
        &y
      ) == 2
    ) {

      pruebaErrorXY(x, y);

    }
    else {

      Serial.println(
        "Formato correcto: E X Y"
      );
    }
  }

  // AYUDA
  else if (
    comando == "HELP" ||
    comando == "AYUDA"
  ) {

    mostrarAyuda();
  }

  else {

    Serial.println(
      "Comando no reconocido. Escribe HELP."
    );
  }
}

// ==================================================
// SETUP
// ==================================================

void setup() {

  Serial.begin(115200);

  Serial.setTimeout(100);

  delay(500);

  Serial.println();

  Serial.println("==============================");

  Serial.println("     MINIBOT ESP32");

  Serial.println("  ROBOEYES + PAN/TILT + WEB");

  Serial.println("==============================");

  // Inicializar I2C
  Wire.begin(
    SDA_PIN,
    SCL_PIN
  );

  // Inicializar OLED
  if (
    !display.begin(
      SSD1306_SWITCHCAPVCC,
      OLED_ADDRESS
    )
  ) {

    Serial.println(
      "Error al iniciar pantalla OLED"
    );

    while (true) {
      delay(100);
    }
  }

  Serial.println("OLED iniciada correctamente");

  // Inicializar servomotores
  servoPan.setPeriodHertz(50);

  servoTilt.setPeriodHertz(50);

  servoPan.attach(
    PAN_PIN,
    500,
    2400
  );

  servoTilt.attach(
    TILT_PIN,
    500,
    2400
  );

  // Posicion inicial
  servoPan.write(PAN_HOME);

  servoTilt.write(TILT_HOME);

  panActual = PAN_HOME;

  tiltActual = TILT_HOME;

  Serial.println("Servomotores inicializados");

  Serial.printf(
    "PAN GPIO: %d | TILT GPIO: %d\n",
    PAN_PIN,
    TILT_PIN
  );

  Serial.println("HOME establecido");

  // Conectar Wi-Fi
  conectarRed();

  // Mostrar IP en pantalla
  mostrarIPEnPantalla();

  // Rutas web
  server.on(
    "/",
    handleRoot
  );

  server.on(
    "/status",
    handleStatus
  );

  server.on(
    "/estado",
    handleSetEstado
  );

  server.onNotFound(
    handleNotFound
  );

  server.on("/vision", HTTP_POST, handleVision);
  server.on("/modo", HTTP_POST, handleModo);
  server.begin();

  Serial.println("Servidor web iniciado");

  // Iniciar RoboEyes
  roboEyes.begin(
    SCREEN_WIDTH,
    SCREEN_HEIGHT,
    60
  );

  mostrarEstado(estadoActual);

  // Mostrar comandos
  mostrarAyuda();

  Serial.println("MINIBOT listo para funcionar");
}

// ==================================================
// LOOP PRINCIPAL
// ==================================================

void loop() {

  // Atender solicitudes web
  server.handleClient();

  // Revisar cambios de estado
  if (estadoCambiado) {

    uint8_t e;

    portENTER_CRITICAL(&mux);

    e = estadoActual;

    estadoCambiado = false;

    portEXIT_CRITICAL(&mux);

    mostrarEstado(e);
  }

  // Leer comandos del Monitor Serial
  leerComandoSerial();

  actualizarAuto();
  actualizarServos();
  // Actualizar animaciones de ojos
  roboEyes.update();
}
