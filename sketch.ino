
#define TRIG_PIN 9
#define ECHO_PIN 2
#define BUZZER_PIN 6
#define LED_PIN 7

float distance = -1;

const unsigned long READ_INTERVAL = 200;

unsigned long previousRead = 0;
unsigned long lastBeepChange = 0;
unsigned long lastLEDChange = 0;

bool buzzerOn = false;
bool ledOn = false;

int previousMode = -1;

volatile unsigned long echoStart = 0;
volatile unsigned long echoDuration = 0;
volatile bool echoReceived = false;


int sensorState = 0;
unsigned long triggerTime = 0;
unsigned long echoWaitTime = 0;


void echoInterrupt() {

  if (digitalRead(ECHO_PIN) == HIGH) {
    echoStart = micros();
  }
  else {
    echoDuration = micros() - echoStart;
    echoReceived = true;
  }
}


void setup() {

  Serial.begin(9600);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(LED_PIN, OUTPUT);

  digitalWrite(TRIG_PIN, LOW);

  attachInterrupt(digitalPinToInterrupt(ECHO_PIN),
                  echoInterrupt, CHANGE);

  Serial.println("Ultrasonic Distance Alert System");
  Serial.println("--------------------------------");
}


void loop() {

  unsigned long currentTime = millis();
  unsigned long currentMicros = micros();


  if (sensorState == 0 &&
      currentTime - previousRead >= READ_INTERVAL) {

    previousRead = currentTime;

    noInterrupts();
    echoReceived = false;
    echoStart = 0;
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
      currentMicros - triggerTime >= 12) {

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

      sensorState = 0;

      Serial.print("Distance: ");
      Serial.print(distance);
      Serial.println(" cm");
    }

    else if (currentMicros - echoWaitTime >= 30000) {

      distance = -1;
      sensorState = 0;

      Serial.println("No echo");
    }
  }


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

    lastBeepChange = currentTime;
    lastLEDChange = currentTime;

    previousMode = mode;
  }


  if (mode == 0) {

    noTone(BUZZER_PIN);
    buzzerOn = false;
  }

  else if (mode == 1) {

    if (buzzerOn &&
        currentTime - lastBeepChange >= 120) {

      noTone(BUZZER_PIN);
      buzzerOn = false;

      lastBeepChange = currentTime;
    }

    else if (!buzzerOn &&
             currentTime - lastBeepChange >= 380) {

      tone(BUZZER_PIN, 1000);
      buzzerOn = true;

      lastBeepChange = currentTime;
    }
  }

  else if (mode == 2) {

    if (!buzzerOn) {

      tone(BUZZER_PIN, 1000);
      buzzerOn = true;
    }
  }



  if (mode == 0) {

    digitalWrite(LED_PIN, LOW);
    ledOn = false;
  }

  else if (mode == 1) {

    if (currentTime - lastLEDChange >= 250) {

      ledOn = !ledOn;

      digitalWrite(LED_PIN, ledOn);

      lastLEDChange = currentTime;
    }
  }

  else if (mode == 2) {

    digitalWrite(LED_PIN, HIGH);
    ledOn = true;
  }

}
