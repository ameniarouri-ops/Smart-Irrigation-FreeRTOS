const int sensor1 = PA0;
const int sensor2 = PA1;

const int thresholdPot = PA4;

const int valve1 = PA5;
const int valve2 = PA6;

const int emergencyButton = PA7;
const int emergencyLED = PA8;

// Timing
const unsigned long SENSOR_INTERVAL = 5000;
const unsigned long VALVE_DURATION = 10000;

unsigned long lastSensorRead = 0;

unsigned long valve1Start = 0;
unsigned long valve2Start = 0;

int moisture1 = 0;
int moisture2 = 0;
int threshold = 0;

bool emergencyStop = false;
bool valve1Active = false;
bool valve2Active = false;

void setup() {
  Serial.begin(115200);

  pinMode(valve1, OUTPUT);
  pinMode(valve2, OUTPUT);
  pinMode(emergencyLED, OUTPUT);
  pinMode(emergencyButton, INPUT_PULLUP);

  digitalWrite(valve1, LOW);
  digitalWrite(valve2, LOW);
  digitalWrite(emergencyLED, LOW);

  Serial.println("SMART IRRIGATION STARTED");
}

void loop() {

  unsigned long now = millis();

  // 1. Check emergency button first
  if (digitalRead(emergencyButton) == LOW && !emergencyStop) {
    emergencyStop = true;
    Serial.println("!!! EMERGENCY STOP ACTIVATED !!!");
  }

  // 2. Emergency mode
  if (emergencyStop) {
    valve1Active = false;
    valve2Active = false;

    digitalWrite(valve1, LOW);
    digitalWrite(valve2, LOW);
    digitalWrite(emergencyLED, HIGH);

    return;
  }

  // 3. Read sensors and threshold every 5 seconds
  if (now - lastSensorRead >= SENSOR_INTERVAL) {

    lastSensorRead = now;

    moisture1 = analogRead(sensor1);
    moisture2 = analogRead(sensor2);
    threshold = analogRead(thresholdPot);

    Serial.print("Threshold: ");
    Serial.print(threshold);

    Serial.print(" | Zone 1: ");
    Serial.print(moisture1);
    Serial.print(moisture1 < threshold ? " DRY" : " WET");

    Serial.print(" | Zone 2: ");
    Serial.print(moisture2);
    Serial.println(moisture2 < threshold ? " DRY" : " WET");

    // Start irrigation for dry zones
    if (moisture1 < threshold && !valve1Active) {
      valve1Active = true;
      valve1Start = now;
      Serial.println("Zone 1 valve OPEN");
    }

    if (moisture2 < threshold && !valve2Active) {
      valve2Active = true;
      valve2Start = now;
      Serial.println("Zone 2 valve OPEN");
    }

    // Stop valves if soil is wet
    if (moisture1 >= threshold && valve1Active) {
      valve1Active = false;
      Serial.println("Zone 1 valve CLOSED - SOIL WET");
    }
    if (moisture2 >= threshold && valve2Active) {
      valve2Active = false;
      Serial.println("Zone 2 valve CLOSED - SOIL WET");
    }
  }

  // 4. Close valves after 10 seconds
  if (valve1Active && now - valve1Start >= VALVE_DURATION) {
    valve1Active = false;
    Serial.println("Zone 1 valve CLOSED - 10 SECONDS");
  }

  if (valve2Active && now - valve2Start >= VALVE_DURATION) {
    valve2Active = false;
    Serial.println("Zone 2 valve CLOSED - 10 SECONDS");
  }

  // 5. Update LED outputs
  digitalWrite(valve1, valve1Active ? HIGH : LOW);
  digitalWrite(valve2, valve2Active ? HIGH : LOW);

  delay(10);
}
