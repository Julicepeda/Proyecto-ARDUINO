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

constexpr int LED_ROJO = 26;
char ultimaSesion[20] = "";
uint32_t ultimaSecuencia = 0;
char ultimoEvento[CAPACIDAD] = "";

void recibirNivel(char* tema, byte* datos, unsigned int longitud) {
  if (strcmp(tema, TEMA_NIVEL) != 0 || longitud == 0 ||
      longitud >= CAPACIDAD || memchr(datos, '\0', longitud)) return;

  char evento[CAPACIDAD];
  memcpy(evento, datos, longitud);
  evento[longitud] = '\0';

  char sesion[20];
  char estado[8];
  unsigned long secuencia;
  int nivel;
  int consumidos = 0;
  if (sscanf(evento, "%19[^|]|%10lu|%3d|%7[A-Z]%n",
             sesion, &secuencia, &nivel, estado, &consumidos) != 4 ||
      consumidos != int(longitud) || strlen(sesion) != 19 ||
      strncmp(sesion, "TX-", 3) != 0 ||
      strspn(sesion + 3, "0123456789abcdef") != 16 ||
      secuencia == 0 || nivel < 0 || nivel > 100 ||
      strcmp(estado, nivel >= UMBRAL ? "CRITICO" : "NORMAL") != 0) {
    Serial.println("RX descartado: formato o estado invalido");
    return;
  }

  char canonico[CAPACIDAD];
  snprintf(canonico, sizeof(canonico), "%s|%lu|%d|%s", sesion, secuencia, nivel, estado);
  if (strcmp(evento, canonico) != 0) return;

  if (strcmp(sesion, ultimaSesion) == 0 && secuencia <= ultimaSecuencia) {
    // Un duplicado exacto del ultimo evento puede recibir de nuevo su ACK.
    if (strcmp(evento, ultimoEvento) != 0) return;
    Serial.printf("RX duplicado: %s\n", evento);
  } else {
    Serial.printf("RX: %s\n", evento);
    digitalWrite(LED_ROJO, nivel >= UMBRAL ? HIGH : LOW);
    strcpy(ultimaSesion, sesion);
    ultimaSecuencia = secuencia;
    strcpy(ultimoEvento, evento);
  }

  if (mqtt.publish(TEMA_ACK, evento, false)) {
    Serial.printf("ACK enviado: %s\n", evento);
  } else {
    Serial.printf("Fallo al publicar ACK: %s\n", evento);
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_ROJO, OUTPUT);
  digitalWrite(LED_ROJO, LOW);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin("Wokwi-GUEST", "", 6);
  mqtt.setServer(BROKER, 1883);
  mqtt.setSocketTimeout(1);
  snprintf(idCliente, sizeof(idCliente), "RX-%08lx%08lx",
           (unsigned long)esp_random(), (unsigned long)esp_random());
  mqtt.setCallback(recibirNivel);
}

void loop() {
  conectarMQTT(TEMA_NIVEL);
  mqtt.loop();
  delay(20);
}
