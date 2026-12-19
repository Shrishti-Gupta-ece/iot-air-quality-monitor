#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "DHT.h"

// ---------- Pins ----------
#define DHTPIN 4
#define GAS_PIN 34
#define PM25_PIN 35
#define PM10_PIN 32
#define LED_PIN 26
#define BUZZER_PIN 27

// ---------- WiFi / MQTT ----------
const char* WIFI_SSID = "Wokwi-GUEST";   // Wokwi ka free virtual WiFi
const char* WIFI_PASS = "";
const char* MQTT_SERVER = "broker.hivemq.com";
const int   MQTT_PORT = 1883;
// Public broker hai, isliye topic unique rakho (chahe to "shrishti" badal do)
const char* TOPIC_DATA  = "airquality/shrishti/node1/data";
const char* TOPIC_ALERT = "airquality/shrishti/node1/alert";

DHT dht(DHTPIN, DHT22);
WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastPublish = 0;
const unsigned long PUBLISH_INTERVAL = 5000;

// ---------- AQI (CPCB India, PM2.5) ----------
int pm25ToAqi(float c) {
  struct BP { float cLo, cHi; int iLo, iHi; };
  static const BP bp[] = {
    {0, 30, 0, 50}, {30, 60, 51, 100}, {60, 90, 101, 200},
    {90, 120, 201, 300}, {120, 250, 301, 400}, {250, 500, 401, 500}
  };
  if (c > 500) c = 500;
  for (const BP& b : bp) {
    if (c <= b.cHi) {
      return (int)((b.iHi - b.iLo) * (c - b.cLo) / (b.cHi - b.cLo) + b.iLo);
    }
  }
  return 500;
}

const char* aqiCategory(int aqi) {
  if (aqi <= 50)  return "Good";
  if (aqi <= 100) return "Satisfactory";
  if (aqi <= 200) return "Moderate";
  if (aqi <= 300) return "Poor";
  if (aqi <= 400) return "Very Poor";
  return "Severe";
}

// ---------- Connectivity ----------
void connectWiFi() {
  Serial.print("WiFi connecting");
  WiFi.begin(WIFI_SSID, WIFI_PASS, 6);
  while (WiFi.status() != WL_CONNECTED) {
    delay(250);
    Serial.print(".");
  }
  Serial.println("\nWiFi connected");
}

void connectMqtt() {
  while (!client.connected()) {
    String id = "AirNode1-" + String((uint32_t)esp_random(), HEX);
    Serial.print("MQTT connecting... ");
    if (client.connect(id.c_str())) {
      Serial.println("connected");
    } else {
      Serial.printf("failed, rc=%d, retry in 2s\n", client.state());
      delay(2000);
    }
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  dht.begin();
  connectWiFi();
  client.setServer(MQTT_SERVER, MQTT_PORT);
  client.setBufferSize(512);
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) connectWiFi();
  if (!client.connected()) connectMqtt();
  client.loop();

  unsigned long now = millis();
  if (now - lastPublish < PUBLISH_INTERVAL) return;
  lastPublish = now;

  float t = dht.readTemperature();
  float h = dht.readHumidity();
  if (isnan(t)) t = 0;
  if (isnan(h)) h = 0;
  int gas = analogRead(GAS_PIN);
  float pm25 = analogRead(PM25_PIN) * 500.0 / 4095;
  float pm10 = analogRead(PM10_PIN) * 600.0 / 4095;

  int aqi = pm25ToAqi(pm25);
  const char* category = aqiCategory(aqi);
  bool alert = pm25 > 100 || gas > 2500;

  digitalWrite(LED_PIN, alert);
  digitalWrite(BUZZER_PIN, alert);

  JsonDocument doc;
  doc["temp"] = round(t * 10) / 10.0;
  doc["hum"] = round(h * 10) / 10.0;
  doc["gas"] = gas;
  doc["pm25"] = (int)pm25;
  doc["pm10"] = (int)pm10;
  doc["aqi"] = aqi;
  doc["category"] = category;
  doc["alert"] = alert;

  char payload[256];
  serializeJson(doc, payload, sizeof(payload));

  bool ok = client.publish(TOPIC_DATA, payload);
  Serial.printf("[%s] %s\n", ok ? "PUBLISHED" : "FAILED", payload);

  if (alert) {
    client.publish(TOPIC_ALERT, "Air Quality Alert: Pollution Level High");
  }
}
