#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <esp_system.h>
#include <cstring>

#define GRUPO "aqua-t54oxmf4"

const char BROKER[] = "broker.hivemq.com";
const char TEMA_NIVEL[] = "poligran/s7/" GRUPO "/nivel";
const char TEMA_ACK[] = "poligran/s7/" GRUPO "/recibos";
constexpr int UMBRAL = 75;
constexpr size_t CAPACIDAD = 64;

WiFiClient red;
PubSubClient mqtt(red);
char idCliente[20];
bool wifiAnunciado = false;
uint32_t proximoIntento = 0;

void conectarMQTT(const char* tema) {
  if (WiFi.status() != WL_CONNECTED) {
    wifiAnunciado = false;
    if (mqtt.connected()) red.stop();
    return;
  }
  if (!wifiAnunciado) {
    Serial.print("IP local: ");
    Serial.println(WiFi.localIP());
    wifiAnunciado = true;
    proximoIntento = millis();
  }
  if (mqtt.connected() || int32_t(millis() - proximoIntento) < 0) return;

  if (mqtt.connect(idCliente) && mqtt.subscribe(tema, 0)) {
    Serial.printf("Escuchando: %s\n", tema);
    return;
  }
  Serial.printf("MQTT sin conexion o suscripcion (estado %d). Reintento en 3 s.\n",
                mqtt.state());
  red.stop();
  proximoIntento = millis() + 3000;
}

constexpr int POT = 34;
constexpr int LED_VERDE = 25;
constexpr uint32_t PLAZO_ACK = 5000;
constexpr uint32_t ESTABILIDAD = 250;

uint32_t secuencia = 0;
uint32_t enviadoEn = 0;
char ultimoEvento[CAPACIDAD];
bool esperandoAck = false;
bool criticoEstable = false;
bool candidato = false;
uint32_t candidatoDesde = 0;
bool referenciaTomada = false;

void comprobarPlazo() {
  if (esperandoAck && millis() - enviadoEn >= PLAZO_ACK) {
    esperandoAck = false;
    digitalWrite(LED_VERDE, LOW);
    Serial.printf("Sin confirmacion a los 5 s: %s\n", ultimoEvento);
  }
}

void recibirAck(char* tema, byte* datos, unsigned int longitud) {
  comprobarPlazo();
  if (!esperandoAck || strcmp(tema, TEMA_ACK) != 0 ||
      longitud != strlen(ultimoEvento) ||
      memcmp(datos, ultimoEvento, longitud) != 0) return;

  esperandoAck = false;
  digitalWrite(LED_VERDE, HIGH);
  Serial.printf("CONFIRMADO por receptor: %s (%lu ms)\n",
                ultimoEvento, (unsigned long)(millis() - enviadoEn));
}

int leerNivel() {
  // ADC de 12 bits. El porcentaje entero se trunca.
  return analogRead(POT) * 100 / 4095;
}

void publicarNivel(int nivel, bool critico) {
  esperandoAck = false;
  digitalWrite(LED_VERDE, LOW);
  snprintf(ultimoEvento, sizeof(ultimoEvento), "%s|%lu|%d|%s", idCliente,
           (unsigned long)++secuencia, nivel, critico ? "CRITICO" : "NORMAL");

  if (!mqtt.connected() || !mqtt.publish(TEMA_NIVEL, ultimoEvento, false)) {
    Serial.printf("Sin publicacion MQTT: %s\n", ultimoEvento);
    return;
  }
  enviadoEn = millis();
  esperandoAck = true;
  Serial.printf("TX: %s\n", ultimoEvento);
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_VERDE, OUTPUT);
  digitalWrite(LED_VERDE, LOW);
  analogReadResolution(12);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin("Wokwi-GUEST", "", 6);
  mqtt.setServer(BROKER, 1883);
  mqtt.setSocketTimeout(1);
  snprintf(idCliente, sizeof(idCliente), "TX-%08lx%08lx",
           (unsigned long)esp_random(), (unsigned long)esp_random());
  mqtt.setCallback(recibirAck);
}

void loop() {
  comprobarPlazo();
  // Evita iniciar una conexion bloqueante mientras corre el plazo del ACK.
  if (!esperandoAck) conectarMQTT(TEMA_ACK);
  mqtt.loop();

  const uint32_t ahora = millis();
  const int nivel = leerNivel();
  const bool critico = nivel >= UMBRAL;

  if (!referenciaTomada && mqtt.connected()) {
    referenciaTomada = true;
    candidato = criticoEstable = critico;
    candidatoDesde = ahora;
    Serial.printf("Nivel inicial: %d%% (%s)\n", nivel, critico ? "CRITICO" : "NORMAL");
  }
  if (referenciaTomada) {
    if (critico != candidato) {
      candidato = critico;
      candidatoDesde = ahora;
    }
    if (candidato != criticoEstable && ahora - candidatoDesde >= ESTABILIDAD) {
      criticoEstable = candidato;
      publicarNivel(nivel, criticoEstable);
    }
  }
  delay(20);
}
