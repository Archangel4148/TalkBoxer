// TalkboxWheelsSerial - joystick pitch bend + mod wheel, sent as raw MIDI over USB serial
// Board: ESP32-C3 with 0.42" OLED (72x40, SDA=GPIO5, SCL=GPIO6)
// Arduino IDE: board "ESP32C3 Dev Module", USB CDC On Boot = ENABLED (required)
// Library: U8g2 (Library Manager)
//
// Wiring (3.3V, NOT 5V):
//   Joystick: +5V pin -> 3V3 (via your resistor), GND -> GND (via your resistor),
//             VRy -> GPIO3 (only up/down is used), SW (push button) -> GPIO1
//   Mod wheel pot: outer legs -> 3V3 and GND, middle leg -> GPIO4
//
// CALIBRATION: hold the joystick button for 4 seconds. Then, 3 seconds each:
//   1. joystick to its LOWEST position
//   2. joystick to its TOP position
//   3. mod wheel to its MIN position
//   4. mod wheel to its MAX position
//   5. let go of the joystick (2 s) so the center can be measured
// The result is saved and remembered after power-off.
//
// IMPORTANT: this sketch must never print anything else to Serial.
// Every byte on the port is MIDI. Use a bridge program on the PC:
//   Linux:   ttymidi -s /dev/ttyACM0 -b 115200
//   Windows: Hairless MIDI<->Serial (115200 baud) + loopMIDI

#include <Wire.h>
#include <U8g2lib.h>
#include <Preferences.h>

// ---------- Pins / settings you might want to change ----------
const int JOY_PIN = 3;
const int MOD_PIN = 4;
const int BTN_PIN = 1;   a          // joystick push button (other side to GND)
const int LED_PIN = 8;             // on-board blue LED
const bool LED_ACTIVE_LOW = true;  // if the LED acts backwards, set false

const bool JOY_INVERT = false;     // true if pushing UP bends DOWN
const bool MOD_INVERT = false;     // true if the wheel works backwards

const int JOY_DEADZONE = 40;       // scaled counts (2-4095) around center = "no bend"
const int JOY_END_MARGIN = 30;     // reach full bend this many counts before the end
const uint8_t MOD_CC = 1;          // CC1 = standard mod wheel
const uint8_t MIDI_CH = 0;         // 0 = channel 1

const unsigned long CAL_HOLD_MS  = 4000;  // hold button this long to calibrate
const unsigned long CAL_PHASE_MS = 3000;  // time for each calibration step
const unsigned long CAL_AVG_MS   = 1500;  // average the last part of each step

// Used until you calibrate for the first time
const int DEFAULT_JOY_LO = 0, DEFAULT_JOY_HI = 4095;
const int DEFAULT_MOD_LO = 100, DEFAULT_MOD_HI = 3995;

// ---------- OLED ----------
U8G2_SSD1306_72X40_ER_F_HW_I2C u8g2(U8G2_R2, U8X8_PIN_NONE, 6, 5);  // rotated 180, reset, clock, data

// ---------- State ----------
Preferences prefs;
int joyLoRaw, joyHiRaw, modLoRaw, modHiRaw;  // calibrated raw ADC end points
float joyCenterS = 2048;                     // joystick center, in scaled counts
float joyF = 0, modF = 0;
int lastPitch = -1;
int lastMod = -1;
unsigned long lastDraw = 0;
unsigned long lastSend = 0;
unsigned long lastRefresh = 0;
bool btnDown = false;
unsigned long btnStart = 0;

int readAvg(int pin, int n) {
  long s = 0;
  for (int i = 0; i < n; i++) s += analogRead(pin);
  return s / n;
}

void setLed(bool on) {
  digitalWrite(LED_PIN, (on ^ LED_ACTIVE_LOW) ? HIGH : LOW);
}

// Map a raw ADC reading so that [lo..hi] becomes [2..4095].
float scaleTo(float raw, int lo, int hi) {
  if (hi - lo < 1) return 2048;
  float s = 2 + (raw - lo) * (4095 - 2) / (float)(hi - lo);
  return constrain(s, 2.0f, 4095.0f);
}

void sendMidi(uint8_t status, uint8_t d1, uint8_t d2) {
  uint8_t pkt[3] = { (uint8_t)(status | MIDI_CH), d1, d2 };
  Serial.write(pkt, 3);
}

// ---------- Calibration ----------
void showLines(const char* a, const char* b, const char* c, const char* d) {
  u8g2.clearBuffer();
  u8g2.drawStr(0, 7, a);
  u8g2.drawStr(0, 17, b);
  u8g2.drawStr(0, 27, c);
  u8g2.drawStr(0, 37, d);
  u8g2.sendBuffer();
}

// Runs one calibration step: shows a countdown, returns the average reading
// over the last part of the step (so you have time to get into position).
int capturePhase(int pin, const char* what, unsigned long totalMs, unsigned long avgMs) {
  unsigned long t0 = millis();
  unsigned long lastShow = 0;
  long sum = 0;
  int n = 0;
  int raw = analogRead(pin);
  while (millis() - t0 < totalMs) {
    unsigned long el = millis() - t0;
    raw = analogRead(pin);
    bool measuring = (el >= totalMs - avgMs);
    if (measuring) { sum += raw; n++; }
    setLed((millis() / 100) % 2 == 0);
    if (millis() - lastShow > 60) {
      lastShow = millis();
      char l3[16], l4[16];
      snprintf(l3, sizeof(l3), "%s %lu", measuring ? "HOLD" : "MOVE", (totalMs - el) / 1000 + 1);
      snprintf(l4, sizeof(l4), "%d", raw);
      showLines("CALIBRATE", what, l3, l4);
    }
  }
  return n ? (int)(sum / n) : raw;
}

void runCalibration() {
  int a = capturePhase(JOY_PIN, "JOY LOW", CAL_PHASE_MS, CAL_AVG_MS);
  int b = capturePhase(JOY_PIN, "JOY TOP", CAL_PHASE_MS, CAL_AVG_MS);
  int c = capturePhase(MOD_PIN, "WHEEL MIN", CAL_PHASE_MS, CAL_AVG_MS);
  int d = capturePhase(MOD_PIN, "WHEEL MAX", CAL_PHASE_MS, CAL_AVG_MS);
  int e = capturePhase(JOY_PIN, "LET GO", 2000, 1000);

  bool joyOk = abs(a - b) >= 400;
  bool modOk = abs(c - d) >= 400;
  if (joyOk) {
    joyLoRaw = min(a, b);
    joyHiRaw = max(a, b);
    prefs.putInt("jlo", joyLoRaw);
    prefs.putInt("jhi", joyHiRaw);
  }
  if (modOk) {
    modLoRaw = min(c, d);
    modHiRaw = max(c, d);
    prefs.putInt("mlo", modLoRaw);
    prefs.putInt("mhi", modHiRaw);
  }
  joyCenterS = scaleTo(e, joyLoRaw, joyHiRaw);
  joyF = e;

  showLines("DONE", joyOk ? "JOY OK" : "JOY RANGE", modOk ? "WHEEL OK" : "WHEEL RANGE", (joyOk && modOk) ? "SAVED" : "TOO SMALL");
  delay(2000);

  // Wait for the button to be released, then resume.
  while (digitalRead(BTN_PIN) == LOW) delay(10);
  btnDown = false;
  lastPitch = -1;
  lastMod = -1;
}

void setup() {
  pinMode(LED_PIN, OUTPUT);
  setLed(false);
  pinMode(BTN_PIN, INPUT_PULLUP);

  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  Serial.setTxTimeoutMs(0);  // never block if nobody is listening
  Serial.begin(115200);      // USB CDC: baud is ignored, but bridge programs expect to set one

  Wire.begin(5, 6);
  u8g2.begin();
  u8g2.setFont(u8g2_font_5x7_tr);

  // Load saved calibration (or defaults)
  prefs.begin("cal", false);
  joyLoRaw = prefs.getInt("jlo", DEFAULT_JOY_LO);
  joyHiRaw = prefs.getInt("jhi", DEFAULT_JOY_HI);
  modLoRaw = prefs.getInt("mlo", DEFAULT_MOD_LO);
  modHiRaw = prefs.getInt("mhi", DEFAULT_MOD_HI);

  // Joystick must be centered at power-up: this reading becomes "no bend".
  delay(200);
  int centerRaw = readAvg(JOY_PIN, 32);
  joyF = centerRaw;
  joyCenterS = scaleTo(centerRaw, joyLoRaw, joyHiRaw);
  modF = readAvg(MOD_PIN, 32);
}

void loop() {
  // Is a program (ttymidi / Hairless) holding the port open?
  bool open = (bool)Serial;

  // --- joystick button: hold to calibrate ---
  if (digitalRead(BTN_PIN) == LOW) {
    if (!btnDown) { btnDown = true; btnStart = millis(); }
    else if (millis() - btnStart >= CAL_HOLD_MS) runCalibration();
  } else {
    btnDown = false;
  }

  // --- LED: blink while waiting for the PC program, solid when it's connected ---
  if (open) setLed(true);
  else setLed((millis() / 250) % 2 == 0);

  // --- read + smooth ---
  joyF += (analogRead(JOY_PIN) - joyF) * 0.25f;
  modF += (analogRead(MOD_PIN) - modF) * 0.25f;

  // --- pitch bend from joystick (scaled so calibrated ends = 2..4095) ---
  float joyS = scaleTo(joyF, joyLoRaw, joyHiRaw);
  float d = joyS - joyCenterS;
  float norm = 0;
  if (fabs(d) > JOY_DEADZONE) {
    float reach = (d > 0) ? (4095 - joyCenterS) : (joyCenterS - 2);
    float span = reach - JOY_DEADZONE - JOY_END_MARGIN;
    if (span < 50) span = 50;
    norm = (fabs(d) - JOY_DEADZONE) / span;
    if (norm > 1) norm = 1;
    if (d < 0) norm = -norm;
  }
  if (JOY_INVERT) norm = -norm;
  int pitch = 8192 + (int)(norm * 8191);
  pitch = constrain(pitch, 0, 16383);

  // --- mod wheel (scaled so calibrated ends = 2..4095) ---
  float modS = scaleTo(modF, modLoRaw, modHiRaw);
  float m = (modS - 2) / 4093.0f;
  m = constrain(m, 0.0f, 1.0f);
  if (MOD_INVERT) m = 1.0f - m;
  int mod = (int)(m * 127 + 0.5f);

  // --- send on change, and refresh everything once a second ---
  if (millis() - lastRefresh >= 1000) {
    lastRefresh = millis();
    lastPitch = -1;
    lastMod = -1;
  }
  if (millis() - lastSend >= 2) {
    if (pitch != lastPitch) {
      lastPitch = pitch;
      sendMidi(0xE0, pitch & 0x7F, (pitch >> 7) & 0x7F);
      lastSend = millis();
    } else if (mod != lastMod) {
      lastMod = mod;
      sendMidi(0xB0, MOD_CC, mod);
      lastSend = millis();
    }
  }

  // --- OLED (about 12 fps) ---
  if (millis() - lastDraw > 80) {
    lastDraw = millis();
    u8g2.clearBuffer();
    u8g2.drawStr(0, 7, open ? "MIDI OK" : "WAITING");
    u8g2.drawStr(0, 17, "P");
    u8g2.drawFrame(8, 11, 62, 7);
    u8g2.drawBox(8 + (int)((pitch / 16383.0f) * 60), 11, 3, 7);
    u8g2.drawVLine(8 + 30, 9, 11);  // center mark
    u8g2.drawStr(0, 29, "M");
    u8g2.drawFrame(8, 23, 62, 7);
    u8g2.drawBox(8, 23, (int)((mod / 127.0f) * 62), 7);
    char bot[20];
    if (btnDown && millis() - btnStart > 500) {
      snprintf(bot, sizeof(bot), "CAL IN %lu", (CAL_HOLD_MS - (millis() - btnStart)) / 1000 + 1);
    } else {
      snprintf(bot, sizeof(bot), "%d %d", (int)joyF, (int)modF);  // raw readings
    }
    u8g2.drawStr(0, 39, bot);
    u8g2.sendBuffer();
  }

  delay(2);
}
