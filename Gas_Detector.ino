#define BLYNK_TEMPLATE_ID "TMPL6XsHMH0HL"
#define BLYNK_TEMPLATE_NAME "rely"
#define BLYNK_AUTH_TOKEN "dCBgZqI2ZF4qbLaiJ-Zejhu5AwAs_TuP"

#include <ESP8266WiFi.h>
#include <BlynkSimpleEsp8266.h>

char ssid[] = "Wakil65";
char pass[] = "12345670";

/*********** Event codes from Blynk Console → Events ***********/
#define EVT_GAS_ALARM "gas_alarm"  // create this in Blynk Console
#define EVT_GAS_CLEAR "gas_clear"  // create this in Blynk Console

/*****************  Pins & Config  *****************/
const uint8_t MQ2_PIN   = A0;   // MQ-2 analog out -> A0
const uint8_t LED_PIN   = D6;   // status LED
const uint8_t BUZZ_PIN  = D5;   // active-HIGH buzzer
const uint8_t RELAY_PIN = D7;   // relay IN

// Relay polarity: typical modules are ACTIVE LOW (LOW = ON).
const bool RELAY_ACTIVE_LEVEL   = LOW;
const bool RELAY_INACTIVE_LEVEL = HIGH;

// Alarm thresholds + hysteresis to prevent chatter
const int GAS_ON_THRESHOLD  = 500; // alarm turns ON at/above this
const int GAS_OFF_THRESHOLD = 480; // alarm stays ON until we drop below this

// Blynk virtual pins
#define VPIN_GAS_VALUE  V0  // numeric
#define VPIN_STATUS     V1  // text: "Normal", "Warning", "Danger"
#define VPIN_RELAY_SW   V2  // manual relay switch (0/1) when no alarm

BlynkTimer timer;

/*****************  State  *****************/
bool alarmActive = false;      // latched by hysteresis
bool manualRelayState = false; // user's desired relay state when no alarm
float ema = 0;                 // exponential moving average for smoothing
const float ALPHA = 0.2f;      // smoothing factor (0..1)

/*****************  Helpers  *****************/
void setRelay(bool on) {
  digitalWrite(RELAY_PIN, on ? RELAY_ACTIVE_LEVEL : RELAY_INACTIVE_LEVEL);
}

void setBuzzer(bool on) {
  digitalWrite(BUZZ_PIN, on ? HIGH : LOW); // active HIGH buzzer
}

void setLED(bool on) {
  digitalWrite(LED_PIN, on ? HIGH : LOW);  // external LED usually active HIGH
}

const char* statusLabel(int value) {
  if (value >= GAS_ON_THRESHOLD)   return "Danger";
  if (value >= 200)                return "Warning";
  return "Normal";
}

/*****************  Sensor & Control Loop  *****************/
void readAndControl() {
  int raw = analogRead(MQ2_PIN);      // 0..1023
  ema = (ALPHA * raw) + (1.0f - ALPHA) * ema;
  int level = (int)(ema + 0.5f);

  bool prevAlarm = alarmActive;

  // Hysteresis for alarm latch
  if (!alarmActive && level >= GAS_ON_THRESHOLD) {
    alarmActive = true;
  } else if (alarmActive && level < GAS_OFF_THRESHOLD) {
    alarmActive = false;
  }

  // Outputs: alarm overrides manual relay
  bool relayShouldBeOn = alarmActive ? true : manualRelayState;

  setLED(alarmActive);
  setBuzzer(alarmActive);
  setRelay(relayShouldBeOn);

  // Push to Blynk UI
  Blynk.virtualWrite(VPIN_GAS_VALUE, level);
  Blynk.virtualWrite(VPIN_STATUS, statusLabel(level));

  // ---- Event notifications (Blynk.logEvent) on state change only ----
  if (alarmActive && !prevAlarm) {
    // Alarm just turned ON
    String desc = String("Gas level ") + level + " >= " + GAS_ON_THRESHOLD +
                  ". LED/Buzzer/Relay activated.";
    Blynk.logEvent(EVT_GAS_ALARM, desc);
  } else if (!alarmActive && prevAlarm) {
    // Alarm just CLEARED
    String desc = String("Gas level ") + level + " < " + GAS_OFF_THRESHOLD +
                  ". Alarm cleared.";
    Blynk.logEvent(EVT_GAS_CLEAR, desc);
  }
}

/*****************  Blynk Handlers  *****************/
// Manual relay switch in the app (V2). Only takes effect when no alarm.
BLYNK_WRITE(VPIN_RELAY_SW) {
  int v = param.asInt(); // 0/1
  manualRelayState = (v == 1);
}

BLYNK_CONNECTED() {
  // Restore the last app state for the manual relay switch
  Blynk.syncVirtual(VPIN_RELAY_SW);
}

/*****************  Setup  *****************/
void setup() {
  pinMode(MQ2_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);
  pinMode(BUZZ_PIN, OUTPUT);
  pinMode(RELAY_PIN, OUTPUT);

  // Start safe: everything OFF
  setLED(false);
  setBuzzer(false);
  setRelay(false);

  Serial.begin(115200);
  delay(100);
// Seed EMA with first reading
  ema = analogRead(MQ2_PIN);

  // Connect to Wi-Fi and Blynk
  Blynk.begin(BLYNK_AUTH_TOKEN, ssid, pass);

  // Read & control every 1 second (adjust as desired)
  timer.setInterval(1000L, readAndControl);
}

void loop() {
  Blynk.run();
  timer.run();
}