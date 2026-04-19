/*
  LM35 + LM393 + Arduino UNO Alarm
  - Reads LM35 on A0 (10 mV/°C).
  - Optional LM393 alarm on D7 (open collector; typically active LOW).
  - Drives Relay on D8 and LED on D10.
  - Averages samples and uses hysteresis to prevent chatter.

  Wiring quick ref:
    LM35:  V+->5V, GND->GND, Vout->A0
    LM393: VCC->5V, GND->GND, OUT1/OUT2 OR'ed -> D7 with 10k pull-up to 5V
    Relay: VCC->5V, GND->GND, IN->D8
    LED:   D10 -> 2.8k -> LED anode -> LED cathode -> GND
*/

// ---------------- USER SETTINGS ----------------

// Use the LM393 input? (true if you wired it to D7)
const bool USE_LM393 = true;
// LM393 output polarity (open collector usually pulls LOW on alarm)
const bool LM393_ACTIVE_LOW = true;

// Relay polarity (many modules are active-LOW; set true if yours turns ON when pin is LOW)
const bool RELAY_ACTIVE_LOW = false;

// Temperature window (°C)
// Example fridge window:
float TOO_COLD_C = 4.0;
float TOO_WARM_C = 8.0;

// Example freezer window (uncomment if using a sensor that supports < 0°C):
// float TOO_COLD_C = -25.0;
// float TOO_WARM_C = -12.0;

// Hysteresis (°C) to avoid relay chatter around thresholds
const float HYST_C = 0.6;

// Optional calibration offset (°C) to fine-tune LM35 reading
float CAL_OFFSET_C = 0.0;

// Use the 1.1V internal reference for better LM35 resolution on AVR boards (UNO/Nano)
const bool USE_INTERNAL_1V1 = true;

// Sampling/Filtering
const uint8_t  SAMPLES_PER_READ = 20;
const uint16_t LOOP_DELAY_MS    = 250;  // ~4 updates/sec

// ---------------- PINOUT ----------------
const uint8_t PIN_LM35_A0   = A0;
const uint8_t PIN_LM393_IN  = 7;   // alarm sense from LM393 OR'ed outputs
const uint8_t PIN_RELAY_OUT = 8;   // relay IN
const uint8_t PIN_LED_OUT   = 10;  // status LED

// ---------------- STATE ----------------
bool swAlarm = false;   // software alarm from LM35 thresholds
bool relayOn = false;

// ---------------- HELPERS ----------------
float readTempC() {
  uint32_t acc = 0;
  for (uint8_t i = 0; i < SAMPLES_PER_READ; i++) {
    acc += analogRead(PIN_LM35_A0);
    delay(2);
  }
  float adc = acc / float(SAMPLES_PER_READ);

  float vref = USE_INTERNAL_1V1 ? 1.1f : 5.0f;
  float volts = (adc * vref) / 1023.0f;

  // LM35: 10 mV/°C
  return (volts / 0.010f) + CAL_OFFSET_C;
}

bool readLM393Alarm() {
  if (!USE_LM393) return false;
  int lvl = digitalRead(PIN_LM393_IN);
  return LM393_ACTIVE_LOW ? (lvl == LOW) : (lvl == HIGH);
}

void driveRelayAndLED(bool alarmOn) {
  relayOn = alarmOn;

  // Relay output (consider active-LOW modules)
  if (RELAY_ACTIVE_LOW) {
    digitalWrite(PIN_RELAY_OUT, alarmOn ? LOW : HIGH);
  } else {
    digitalWrite(PIN_RELAY_OUT, alarmOn ? HIGH : LOW);
  }

  // LED active-HIGH
  digitalWrite(PIN_LED_OUT, alarmOn ? HIGH : LOW);
}

// ---------------- ARDUINO ----------------
void setup() {
  if (USE_INTERNAL_1V1) {
#if defined(__AVR__)
    analogReference(INTERNAL);   // UNO/Nano: INTERNAL ~1.1V
#endif
  } else {
    analogReference(DEFAULT);    // ~5V
  }

  pinMode(PIN_RELAY_OUT, OUTPUT);
  pinMode(PIN_LED_OUT,   OUTPUT);

  if (USE_LM393) {
    pinMode(PIN_LM393_IN, INPUT_PULLUP);  // LM393 open-collector + external pull-up: INPUT_PULLUP is fine
  }

  // Safe start: everything off
  driveRelayAndLED(false);

  Serial.begin(9600);
  delay(200);
  Serial.println(F("LM35 + LM393 Freezer/Fridge Alarm"));
  Serial.print(F("ADC Ref: "));
  Serial.println(USE_INTERNAL_1V1 ? F("1.1V INTERNAL") : F("DEFAULT ~5V"));
  Serial.print(F("Window: "));
  Serial.print(TOO_COLD_C, 1); Serial.print(F("C .. "));
  Serial.print(TOO_WARM_C, 1); Serial.println(F("C"));
  Serial.print(F("Hysteresis: +/-")); Serial.println(HYST_C, 2);
}

void loop() {
  float tC = readTempC();

  // Software window with hysteresis
  // Trip if outside window by HYST margin
  if (tC > (TOO_WARM_C + HYST_C) || tC < (TOO_COLD_C - HYST_C)) {
    swAlarm = true;
  }
  // Clear only when well back inside the window
  if (tC < (TOO_WARM_C - HYST_C) && tC > (TOO_COLD_C + HYST_C)) {
    swAlarm = false;
  }

  bool hwAlarm = readLM393Alarm();
  bool alarmOn = swAlarm || hwAlarm;

  driveRelayAndLED(alarmOn);

  // Debug output
  Serial.print(F("T=")); Serial.print(tC, 2); Serial.print(F("C | "));
  Serial.print(F("SW=")); Serial.print(swAlarm ? F("ON") : F("off")); Serial.print(F(" | "));
  Serial.print(F("HW="));
  if (USE_LM393) Serial.print(hwAlarm ? F("ON") : F("off"));
  else Serial.print(F("n/a"));
  Serial.print(F(" | RELAY=")); Serial.println(alarmOn ? F("ON") : F("off"));

  delay(LOOP_DELAY_MS);
}
