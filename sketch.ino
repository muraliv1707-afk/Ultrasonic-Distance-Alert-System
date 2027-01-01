
#include <WiFi.h>
#include <PubSubClient.h>
const char* ssid = "Wokwi-GUEST";
const char* password = "";
const char* mqttServer = "broker.hivemq.com";
const int mqttPort = 1883;

const char* topic = "level3/ultrasonic/readings/esp32-demo-01";

#define TRIG_PIN 5
#define ECHO_PIN 18
#define BUZZER_PIN 19
#define LED_PIN 21

WiFiClient espClient;
PubSubClient mqtt(espClient);

float distance = -1;

unsigned long previousRead = 0;
const unsigned long READ_INTERVAL = 200;

unsigned long triggerTime = 0;
unsigned long echoWaitTime = 0;

int sensorState = 0;

volatile unsigned long echoStart = 0;
volatile unsigned long echoDuration = 0;
volatile bool echoReceived = false;

struct Reading {
  float distance;
  unsigned long time;
};

const int BUFFER_SIZE = 30;

Reading buffer[BUFFER_SIZE];

int head = 0;
int tail = 0;
int count = 0;

// Network timing
unsigned long lastWiFiAttempt = 0;
unsigned long lastMQTTAttempt = 0;

// Alert timing
unsigned long lastBeepChange = 0;
unsigned long lastLEDChange = 0;

bool buzzerOn = false;
bool ledOn = false;

int previousMode = -1;


// Echo interrupt
void echoInterrupt() {

  if (digitalRead(ECHO_PIN) == HIGH) {
    echoStart = micros();
  }
  else {
    echoDuration = micros() - echoStart;
    echoReceived = true;
  }
}


// Store reading
void addReading(float value) {

  if (count == BUFFER_SIZE) {
    // Remove oldest reading when full
    head = (head + 1) % BUFFER_SIZE;
    count--;
  }

  buffer[tail].distance = value;
  buffer[tail].time = millis();

  tail = (tail + 1) % BUFFER_SIZE;
  count++;
}


// Send stored readings
void sendReadings() {

  if (!mqtt.connected() || count == 0) {
    return;
  }

  Reading r = buffer[head];

  char message[100];

  snprintf(message, sizeof(message),
           "{\"distance\":%.2f,\"time\":%lu}",
           r.distance, r.time);

  if (mqtt.publish(topic, message)) {

    head = (head + 1) % BUFFER_SIZE;
    count--;
  }
}


// WiFi connection
void connectWiFi(unsigned long now) {

  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  if (now - lastWiFiAttempt >= 5000) {

    lastWiFiAttempt = now;

    Serial.println("Connecting to WiFi...");

    WiFi.begin(ssid, password);
  }
}


// MQTT connection
void connectMQTT(unsigned long now) {

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  if (mqtt.connected()) {
    return;
  }

  if (now - lastMQTTAttempt >= 5000) {

    lastMQTTAttempt = now;

    Serial.println("Connecting to MQTT...");

    if (mqtt.connect("ESP32_Ultrasonic_01")) {
      Serial.println("MQTT Connected!");
    }
    else {
      Serial.println("MQTT Failed!");
    }
  }
}


// Ultrasonic sensor
void readSensor(unsigned long now,
                unsigned long currentMicros) {

  if (sensorState == 0 &&
      now - previousRead >= READ_INTERVAL) {

    previousRead = now;

    noInterrupts();
    echoReceived = false;
    interrupts();

    digitalWrite(TRIG_PIN, LOW);

    triggerTime = currentMicros;
    sensorState = 1;
  }

  if (sensorState == 1 &&
      currentMicros - triggerTime >= 4) {

    digitalWrite(TRIG_PIN, HIGH);

    triggerTime = currentMicros;
    sensorState = 2;
  }

  if (sensorState == 2 &&
      currentMicros - triggerTime >= 10) {

    digitalWrite(TRIG_PIN, LOW);

    echoWaitTime = currentMicros;
    sensorState = 3;
  }

  if (sensorState == 3) {

    bool received;
    unsigned long duration;

    noInterrupts();

    received = echoReceived;
    duration = echoDuration;

    if (received) {
      echoReceived = false;
    }

    interrupts();

    if (received) {

      distance = duration * 0.0343 / 2;

      if (distance > 0 && distance <= 400) {

        Serial.print("Distance: ");
        Serial.print(distance);
        Serial.println(" cm");

        // Store every valid reading
        addReading(distance);
      }

      else {
        Serial.println("Invalid reading");
      }

      sensorState = 0;
    }

    else if (currentMicros - echoWaitTime >= 30000) {

      distance = -1;

      Serial.println("No echo");

      sensorState = 0;
    }
  }
}


// LED and buzzer
void updateAlerts(unsigned long now) {

  int mode;

  if (distance < 0 || distance > 50) {
    mode = 0;
  }
  else if (distance >= 20) {
    mode = 1;
  }
  else {
    mode = 2;
  }

  if (mode != previousMode) {

    noTone(BUZZER_PIN);

    buzzerOn = false;
    ledOn = false;

    digitalWrite(LED_PIN, LOW);

    lastBeepChange = now;
    lastLEDChange = now;

    previousMode = mode;
  }

  // Far: everything OFF
  if (mode == 0) {

    noTone(BUZZER_PIN);
    digitalWrite(LED_PIN, LOW);

  }

  // Medium: intermittent buzzer and blinking LED
  else if (mode == 1) {

    if (buzzerOn &&
        now - lastBeepChange >= 120) {

      noTone(BUZZER_PIN);
      buzzerOn = false;
      lastBeepChange = now;
    }

    else if (!buzzerOn &&
             now - lastBeepChange >= 380) {

      tone(BUZZER_PIN, 1000);
      buzzerOn = true;
      lastBeepChange = now;
    }

    if (now - lastLEDChange >= 250) {

      ledOn = !ledOn;

      digitalWrite(LED_PIN, ledOn);

      lastLEDChange = now;
    }
  }

  // Near: continuous buzzer and LED ON
  else {

    if (!buzzerOn) {
      tone(BUZZER_PIN, 1000);
      buzzerOn = true;
    }

    digitalWrite(LED_PIN, HIGH);
  }
}


// Setup
void setup() {

  Serial.begin(115200);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  digitalWrite(TRIG_PIN, LOW);

  attachInterrupt(
    digitalPinToInterrupt(ECHO_PIN),
    echoInterrupt,
    CHANGE
  );

  mqtt.setServer(mqttServer, mqttPort);

  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);

  Serial.println("ESP32 Ultrasonic IoT System");
}

void loop() {

  unsigned long now = millis();
  unsigned long currentMicros = micros();
  connectWiFi(now);

  connectMQTT(now);

  if (mqtt.connected()) {
    mqtt.loop();
  }
  readSensor(now, currentMicros);
  updateAlerts(now);
  sendReadings();
}
