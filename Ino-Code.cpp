#include <WiFi.h>
#include <PubSubClient.h>
#include <DHT.h>

// --- Konfigurasi WiFi Wokwi ---
const char* WIFI_SSID     = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// --- Konfigurasi Broker MQTT ---
const char* MQTT_SERVER   = "broker.hivemq.com";
const int   MQTT_PORT     = 1883;

// --- Topik MQTT sesuai NIM (2410010059) ---
const char* TOPIC_SUHU  = "iot/2410010059/sensor/suhu";
const char* TOPIC_RELAY = "iot/2410010059/aktuator/relay";
const char* TOPIC_PWM   = "iot/2410010059/aktuator/pwm";

// --- Konfigurasi Pin Sesuai Rangkaian Wokwi ---
#define DHTPIN    4
#define DHTTYPE   DHT22
#define RELAY_PIN 26
#define LED_PIN   2

WiFiClient espClient;
PubSubClient mqttClient(espClient);
DHT dht(DHTPIN, DHTTYPE);

unsigned long lastSendTime = 0;
const unsigned long SEND_INTERVAL = 3000; // Interval 3 detik

// Callback saat menerima pesan MQTT dari Node-RED
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String message = "";
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  message.trim();

  String topicStr = String(topic);

  // 1. Kontrol Relay pada GPIO 26 ("ON" / "OFF")
  if (topicStr == TOPIC_RELAY) {
    if (message.equalsIgnoreCase("ON")) {
      digitalWrite(RELAY_PIN, HIGH);
      Serial.println("Perintah Relay: ON -> GPIO 26 HIGH");
    } else if (message.equalsIgnoreCase("OFF")) {
      digitalWrite(RELAY_PIN, LOW);
      Serial.println("Perintah Relay: OFF -> GPIO 26 LOW");
    }
  }
  // 2. Kontrol Kecerahan LED PWM pada GPIO 2 (0 - 255)
  else if (topicStr == TOPIC_PWM) {
    int pwmValue = message.toInt();
    pwmValue = constrain(pwmValue, 0, 255);
    analogWrite(LED_PIN, pwmValue);
    Serial.print("Perintah PWM: ");
    Serial.print(pwmValue);
    Serial.println(" -> LED GPIO 2");
  }
}

void connectWiFi() {
  if (WiFi.status() == WL_CONNECTED) return;

  Serial.print("Menghubungkan ke WiFi ");
  Serial.println(WIFI_SSID);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Terhubung! IP: " + WiFi.localIP().toString());
}

void connectMQTT() {
  while (!mqttClient.connected()) {
    Serial.print("Menghubungkan ke Broker MQTT...");
    String clientId = "ESP32-2410010059-" + String(random(0xffff), HEX);

    if (mqttClient.connect(clientId.c_str())) {
      Serial.println(" Berhasil!");
      mqttClient.subscribe(TOPIC_RELAY);
      mqttClient.subscribe(TOPIC_PWM);
    } else {
      Serial.print(" Gagal, rc=");
      Serial.print(mqttClient.state());
      Serial.println(" coba lagi dalam 2 detik...");
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);
  analogWrite(LED_PIN, 0);

  dht.begin();
  connectWiFi();

  mqttClient.setServer(MQTT_SERVER, MQTT_PORT);
  mqttClient.setCallback(mqttCallback);
}

void loop() {
  connectWiFi();
  if (!mqttClient.connected()) {
    connectMQTT();
  }
  mqttClient.loop();

  // Kirim data suhu DHT22 setiap 3 detik
  unsigned long currentMillis = millis();
  if (currentMillis - lastSendTime >= SEND_INTERVAL) {
    lastSendTime = currentMillis;

    float suhu = dht.readTemperature();
    if (isnan(suhu)) {
      Serial.println("Gagal membaca sensor DHT22!");
      return;
    }

    char suhuStr[10];
    dtostrf(suhu, 1, 2, suhuStr);

    mqttClient.publish(TOPIC_SUHU, suhuStr);
    Serial.print("Kirim Suhu [");
    Serial.print(TOPIC_SUHU);
    Serial.print("]: ");
    Serial.print(suhuStr);
    Serial.println(" °C");
  }
}