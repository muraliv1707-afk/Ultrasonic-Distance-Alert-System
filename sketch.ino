#define TRIG_PIN 9
#define ECHO_PIN 10
#define BUZZER_PIN 6

float distance = -1;

const int READ_INTERVAL = 200;

unsigned long previousRead = 0;
unsigned long lastBeepChange = 0;

bool buzzerOn = false;
int previousMode = -1;

void setup() {

  Serial.begin(9600);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(BUZZER_PIN, OUTPUT);

  Serial.println("Ultrasonic Distance Alert System");
  Serial.println("--------------------------------");
}

void loop() {

  unsigned long currentTime = millis();

  if (currentTime - previousRead >= READ_INTERVAL) {

    previousRead = currentTime;

    digitalWrite(TRIG_PIN, LOW);
    delayMicroseconds(2);

    digitalWrite(TRIG_PIN, HIGH);
    delayMicroseconds(10);

    digitalWrite(TRIG_PIN, LOW);

    unsigned long duration = pulseIn(ECHO_PIN, HIGH, 30000);

    if (duration == 0) {
      distance = -1;
    }
    else {
      distance = duration * 0.0343 / 2;
    }

    Serial.print("Distance: ");

    if (distance < 0) {
      Serial.println("No echo");
    }
    else {
      Serial.print(distance);
      Serial.println(" cm");
    }
  }

  currentTime = millis();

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
    lastBeepChange = currentTime;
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

    tone(BUZZER_PIN, 1000);
    buzzerOn = true;
  }
}
