#include <WiFi.h>
#include <PubSubClient.h>

const char* ssid = "Wokwi-GUEST";
const char* password = "";

const char* mqtt_server = "broker.hivemq.com";
const char* mqtt_topic = "upstart/pankaj/sensor_data";

WiFiClient espClient;
PubSubClient client(espClient);

const int BUFFER_SIZE = 20;
String dataBuffer[BUFFER_SIZE];
int bufferCount = 0;

unsigned long lastMsgTime = 0;
int readingCounter = 0;

bool simulateOffline = false;

void setup() {
  Serial.begin(115200);
  setupWiFi();
  client.setServer(mqtt_server, 1883);
}

void setupWiFi() {
  Serial.print("Connecting to WiFi");
  WiFi.begin(ssid, password);
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi Connected! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nWiFi Connection Failed! Running in offline mode.");
  }
}

void reconnectMQTT() {
  if (WiFi.status() != WL_CONNECTED) {
    setupWiFi();
  }
  if (WiFi.status() == WL_CONNECTED && !client.connected()) {
    Serial.print("Attempting MQTT connection...");
    String clientId = "ESP32Client-" + String(random(0xffff), HEX);
    if (client.connect(clientId.c_str())) {
      Serial.println("Connected to MQTT Broker!");
    } else {
      Serial.print("Failed, rc=");
      Serial.println(client.state());
    }
  }
}

void addToBuffer(String payload) {
  if (bufferCount < BUFFER_SIZE) {
    dataBuffer[bufferCount] = payload;
    bufferCount++;
    Serial.println("[OFFLINE BUFFERED] Saved (" + String(bufferCount) + "/" + String(BUFFER_SIZE) + "): " + payload);
  } else {
    for (int i = 0; i < BUFFER_SIZE - 1; i++) {
      dataBuffer[i] = dataBuffer[i + 1];
    }
    dataBuffer[BUFFER_SIZE - 1] = payload;
    Serial.println("[BUFFER FULL] Overwriting oldest data with: " + payload);
  }
}

void flushBuffer() {
  if (bufferCount > 0) {
    Serial.println("--- Network Restored! Flushing " + String(bufferCount) + " buffered readings ---");
    for (int i = 0; i < bufferCount; i++) {
      if (client.publish(mqtt_topic, dataBuffer[i].c_str())) {
        Serial.println("[SENT FROM BUFFER] " + dataBuffer[i]);
        delay(200);
      } else {
        Serial.println("[ERROR] Failed to flush buffer completely.");
        return;
      }
    }
    bufferCount = 0; 
    Serial.println("--- Buffer Cleared! ---");
  }
}

void loop() {
  unsigned long now = millis();

  if (now - lastMsgTime >= 3000) {
    lastMsgTime = now;
    readingCounter++;

    if (readingCounter >= 4 && readingCounter <= 7) {
      simulateOffline = true;
    } else {
      simulateOffline = false;
    }

    int sensorValue = random(20, 35); 
    String payload = "{\"id\":" + String(readingCounter) + ", \"temp\":" + String(sensorValue) + "}";

    if (!simulateOffline) {
      if (WiFi.status() != WL_CONNECTED || !client.connected()) {
        reconnectMQTT();
      }
    }

    if (!simulateOffline && WiFi.status() == WL_CONNECTED && client.connected()) {
      flushBuffer();
      if (client.publish(mqtt_topic, payload.c_str())) {
        Serial.println("[PUBLISHED LIVE] " + payload);
      } else {
        addToBuffer(payload);
      }
    } else {
     
      Serial.println("[NETWORK UNREACHABLE]");
      addToBuffer(payload);
    }
  }

  if (client.connected() && !simulateOffline) {
    client.loop();
  }
}
