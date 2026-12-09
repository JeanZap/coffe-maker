// Firmware da cafeteira: ESP32 + Alexa (Espalexa, emula uma lâmpada Hue na rede local).
//
// Sequência ao receber "Alexa, ligar cafeteira":
//   1. pulsa o botão de LIGAR
//   2. espera N minutos (configurável) para a máquina aquecer
//   3. pulsa o botão de CAFÉ
//   4. informa à Alexa que o dispositivo voltou a "desligado", pronto para a próxima vez
//
// "Alexa, desligar cafeteira" durante a espera cancela a sequência e pulsa o botão
// de ligar outra vez (para desligar a máquina que acabou de ser ligada).

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <Espalexa.h>

#include "config.h"
#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "Crie include/secrets.h a partir de include/secrets.example.h"
#endif

// ---------------------------------------------------------------------------
// Estado
// ---------------------------------------------------------------------------

enum class State { Idle, Warming, Brewing };

static State state = State::Idle;
static uint32_t stateStartedAt = 0;

static uint16_t warmupMinutes = DEFAULT_WARMUP_MINUTES;
static uint16_t pulseMs = DEFAULT_PULSE_MS;

// Pulso não bloqueante: um pino fica ativo até pulseEndsAt.
static int pulsePin = -1;
static uint32_t pulseEndsAt = 0;

static WebServer server(80);
static Espalexa espalexa;
static EspalexaDevice *alexaDevice = nullptr;
static Preferences prefs;

static const char *stateName(State s) {
  switch (s) {
    case State::Idle:    return "parada";
    case State::Warming: return "aquecendo";
    case State::Brewing: return "fazendo café";
  }
  return "?";
}

static void setButton(int pin, bool pressed) {
  digitalWrite(pin, pressed ? BUTTON_ACTIVE_LEVEL : !BUTTON_ACTIVE_LEVEL);
}

static void releaseAll() {
  setButton(PIN_POWER_BUTTON, false);
  setButton(PIN_COFFEE_BUTTON, false);
  pulsePin = -1;
}

// Inicia um pulso. Nunca aperta os dois botões ao mesmo tempo.
static void startPulse(int pin) {
  releaseAll();
  setButton(pin, true);
  pulsePin = pin;
  pulseEndsAt = millis() + pulseMs;
  Serial.printf("[pulso] GPIO %d por %u ms\n", pin, pulseMs);
}

static void servicePulse() {
  if (pulsePin >= 0 && (int32_t)(millis() - pulseEndsAt) >= 0) {
    setButton(pulsePin, false);
    pulsePin = -1;
  }
}

static void reportToAlexa(bool on) {
  if (alexaDevice) alexaDevice->setValue(on ? 255 : 0);
}

static void enterState(State s) {
  state = s;
  stateStartedAt = millis();
  digitalWrite(PIN_STATUS_LED, s == State::Idle ? LOW : HIGH);
  Serial.printf("[estado] %s\n", stateName(s));
}

// ---------------------------------------------------------------------------
// Sequência
// ---------------------------------------------------------------------------

static void startSequence() {
  if (state != State::Idle) {
    Serial.println("[seq] já em andamento, ignorando");
    return;
  }
  startPulse(PIN_POWER_BUTTON);
  enterState(State::Warming);
}

static void cancelSequence(bool turnMachineOff) {
  if (state == State::Idle) return;
  bool wasWarming = state == State::Warming;
  enterState(State::Idle);
  if (turnMachineOff && wasWarming) {
    startPulse(PIN_POWER_BUTTON);
  } else {
    releaseAll();
  }
  Serial.println("[seq] cancelada");
}

static void serviceSequence() {
  uint32_t elapsed = millis() - stateStartedAt;
  switch (state) {
    case State::Idle:
      break;
    case State::Warming:
      if (elapsed >= (uint32_t)warmupMinutes * 60000UL) {
        startPulse(PIN_COFFEE_BUTTON);
        enterState(State::Brewing);
      }
      break;
    case State::Brewing:
      // Espera o pulso do café terminar e volta ao repouso.
      if (pulsePin < 0) {
        enterState(State::Idle);
        reportToAlexa(false);
      }
      break;
  }
}

static uint32_t secondsRemaining() {
  if (state != State::Warming) return 0;
  uint32_t total = (uint32_t)warmupMinutes * 60UL;
  uint32_t elapsed = (millis() - stateStartedAt) / 1000UL;
  return elapsed >= total ? 0 : total - elapsed;
}

// ---------------------------------------------------------------------------
// Alexa
// ---------------------------------------------------------------------------

static void onAlexa(EspalexaDevice *device) {
  bool on = device->getState();
  Serial.printf("[alexa] %s\n", on ? "ligar" : "desligar");
  if (on) {
    startSequence();
  } else {
    cancelSequence(true);
  }
}

// ---------------------------------------------------------------------------
// Página web: status, configuração e testes
// ---------------------------------------------------------------------------

static void loadSettings() {
  prefs.begin("cafeteira", true);
  warmupMinutes = prefs.getUShort("warmup", DEFAULT_WARMUP_MINUTES);
  pulseMs = prefs.getUShort("pulse", DEFAULT_PULSE_MS);
  prefs.end();
}

static void saveSettings() {
  prefs.begin("cafeteira", false);
  prefs.putUShort("warmup", warmupMinutes);
  prefs.putUShort("pulse", pulseMs);
  prefs.end();
}

static void redirectHome() {
  server.sendHeader("Location", "/");
  server.send(303);
}

static void handleRoot() {
  String html;
  html.reserve(2048);
  html += F("<!DOCTYPE html><html lang='pt-BR'><head><meta charset='utf-8'>"
            "<meta name='viewport' content='width=device-width,initial-scale=1'>"
            "<title>Cafeteira</title><style>"
            "body{font-family:sans-serif;max-width:420px;margin:2em auto;padding:0 1em}"
            "button,input{font-size:1em;padding:.4em}form{margin:.6em 0}"
            "</style></head><body><h1>Cafeteira</h1>");
  html += "<p>Estado: <b>";
  html += stateName(state);
  html += "</b>";
  if (state == State::Warming) {
    uint32_t s = secondsRemaining();
    html += " (café em " + String(s / 60) + "min " + String(s % 60) + "s)";
    html += "<meta http-equiv='refresh' content='5'>";
  }
  html += F("</p>"
            "<form method='post' action='/start'><button>Ligar e fazer café</button></form>"
            "<form method='post' action='/cancel'><button>Cancelar (e desligar)</button></form>"
            "<h2>Configuração</h2><form method='post' action='/config'>"
            "<label>Espera após ligar (min): <input type='number' name='warmup' min='0' max='");
  html += String(MAX_WARMUP_MINUTES) + "' value='" + String(warmupMinutes) + "'></label><br>";
  html += "<label>Duração do aperto (ms): <input type='number' name='pulse' min='" +
          String(MIN_PULSE_MS) + "' max='" + String(MAX_PULSE_MS) + "' value='" +
          String(pulseMs) + "'></label><br><button>Salvar</button></form>";
  html += F("<h2>Teste de hardware</h2>"
            "<form method='post' action='/press?b=power'><button>Apertar LIGAR</button></form>"
            "<form method='post' action='/press?b=coffee'><button>Apertar CAFÉ</button></form>"
            "</body></html>");
  server.send(200, "text/html; charset=utf-8", html);
}

static void handleConfig() {
  if (server.hasArg("warmup")) {
    long v = server.arg("warmup").toInt();
    warmupMinutes = (uint16_t)constrain(v, 0L, (long)MAX_WARMUP_MINUTES);
  }
  if (server.hasArg("pulse")) {
    long v = server.arg("pulse").toInt();
    pulseMs = (uint16_t)constrain(v, (long)MIN_PULSE_MS, (long)MAX_PULSE_MS);
  }
  saveSettings();
  Serial.printf("[config] espera=%u min, pulso=%u ms\n", warmupMinutes, pulseMs);
  redirectHome();
}

static void handlePress() {
  if (state != State::Idle) {
    server.send(409, "text/plain; charset=utf-8", "Sequência em andamento; cancele antes de testar.");
    return;
  }
  String b = server.arg("b");
  if (b == "power") startPulse(PIN_POWER_BUTTON);
  else if (b == "coffee") startPulse(PIN_COFFEE_BUTTON);
  redirectHome();
}

static void handleStatusJson() {
  String json = "{\"state\":\"";
  json += stateName(state);
  json += "\",\"secondsRemaining\":" + String(secondsRemaining());
  json += ",\"warmupMinutes\":" + String(warmupMinutes);
  json += ",\"pulseMs\":" + String(pulseMs) + "}";
  server.send(200, "application/json", json);
}

// ---------------------------------------------------------------------------

static void connectWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOSTNAME);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("[wifi] conectando");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print('.');
  }
  Serial.printf("\n[wifi] IP %s\n", WiFi.localIP().toString().c_str());
}

void setup() {
  // Garante os botões soltos o quanto antes no boot.
  pinMode(PIN_POWER_BUTTON, OUTPUT);
  pinMode(PIN_COFFEE_BUTTON, OUTPUT);
  pinMode(PIN_STATUS_LED, OUTPUT);
  releaseAll();
  digitalWrite(PIN_STATUS_LED, LOW);

  Serial.begin(115200);
  loadSettings();
  Serial.printf("[config] espera=%u min, pulso=%u ms\n", warmupMinutes, pulseMs);

  connectWifi();
  WiFi.setAutoReconnect(true);
  if (MDNS.begin(HOSTNAME)) Serial.printf("[mdns] http://%s.local\n", HOSTNAME);

  server.on("/", HTTP_GET, handleRoot);
  server.on("/start", HTTP_POST, [] { startSequence(); redirectHome(); });
  server.on("/cancel", HTTP_POST, [] { cancelSequence(true); reportToAlexa(false); redirectHome(); });
  server.on("/config", HTTP_POST, handleConfig);
  server.on("/press", HTTP_POST, handlePress);
  server.on("/status", HTTP_GET, handleStatusJson);
  server.onNotFound([] {
    if (!espalexa.handleAlexaApiCall(server.uri(), server.arg(0))) {
      server.send(404, "text/plain", "Not found");
    }
  });

  alexaDevice = new EspalexaDevice(ALEXA_DEVICE_NAME, onAlexa, EspalexaDeviceType::onoff);
  espalexa.addDevice(alexaDevice);
  espalexa.begin(&server);  // também chama server.begin()
}

void loop() {
  espalexa.loop();  // atende Alexa e a página web
  servicePulse();
  serviceSequence();
  delay(1);
}
