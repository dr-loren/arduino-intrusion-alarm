#include <SoftwareSerial.h>
#include <DFRobotDFPlayerMini.h>

// Pins
const uint8_t PIN_PIR        = 2;
const uint8_t PIN_STRIP      = 5;
const uint8_t PIN_MOTOR      = 6;
const uint8_t PIN_DF_RX      = 10;
const uint8_t PIN_DF_TX      = 11;
const uint8_t PIN_STATUS_LED = 13;

// Timers (ms)
const unsigned long PIR_WARMUP_MS = 60000UL;
const unsigned long EXIT_DELAY_MS = 10000UL;
const unsigned long GRACE_MS      = 5000UL;
const unsigned long WARNING_MS    = 15000UL;
const unsigned long COMBAT_MS     = 20000UL;
const unsigned long COOLDOWN_MS   = 10000UL;
const unsigned long MOTOR_RAMP_MS = 1000UL;

// Output levels
const uint8_t STRIP_MILD = 100;
const uint8_t STRIP_FULL = 255;
const uint8_t MOTOR_MAX = 200;
const uint8_t VOLUME     = 25;

enum State { DISARMED, ARMING, ARMED, TRIGGERED, COOLDOWN };

State state = DISARMED;
uint8_t stage = 0;
unsigned long stateStart = 0;
unsigned long armingDuration = 0;
bool audioOk = false;

SoftwareSerial dfSerial(PIN_DF_RX, PIN_DF_TX);
DFRobotDFPlayerMini dfPlayer;

const __FlashStringHelper* stateName(State s) {
  switch (s) {
    case DISARMED: return F("DISARMED");
    case ARMING:    return F("ARMING");
    case ARMED:     return F("ARMED");
    case TRIGGERED: return F("TRIGGERED");
    case COOLDOWN: return F("COOLDOWN");
  }
  return F("?");
}

void logTime() {
  Serial.print('[');
  Serial.print(millis() / 1000.0, 3);
  Serial.print(F(" s] "));
}

void changeState(State next, const __FlashStringHelper* reason) {
  logTime();
  Serial.print(stateName(state));
  Serial.print(F(" -> "));
  Serial.print(stateName(next));
  Serial.print(F(" : "));
  Serial.println(reason);

  state = next;
  stateStart = millis();
  if (next != TRIGGERED) {
    stage = 0;
  }
}

void playTrack(uint8_t track) {
  if (audioOk) {
    dfPlayer.playMp3Folder(track);
  }
}

void stopAudio() {
  if (audioOk) {
    dfPlayer.stop();
  }
}

void startStage(uint8_t n) {
  stage = n;
  stateStart = millis();
  logTime();
  Serial.print(F("stage "));
  Serial.println(n);
  playTrack(n);
}

void updateAlarm() {
  unsigned long elapsed = millis() - stateStart;
  bool motion = (digitalRead(PIN_PIR) == HIGH);

  switch (state) {
    case DISARMED:
      break;

    case ARMING:
      if (elapsed >= armingDuration) {
        changeState(ARMED, F("arming delay over"));
      }
      break;

    case ARMED:
      if (motion) {
        changeState(TRIGGERED, F("motion"));
        startStage(1);
      }
      break;

    case TRIGGERED:
      if (stage < 3) {
        if (elapsed >= GRACE_MS && motion) {
          startStage(stage + 1);
        } else if (elapsed >= WARNING_MS) {
          stopAudio();
          changeState(COOLDOWN, F("they backed away"));
        }
      } else if (elapsed >= COMBAT_MS) {
        stopAudio();
        changeState(COOLDOWN, F("combat mode finished"));
      }
      break;

    case COOLDOWN:
      if (elapsed >= COOLDOWN_MS) {
        changeState(ARMED, F("cooldown over"));
      }
      break;
  }
}

bool blinkOn(unsigned long elapsed, unsigned long halfPeriodMs) {
  return (elapsed / halfPeriodMs) % 2 == 0;
}

void updateOutputs() {
  unsigned long elapsed = millis() - stateStart;
  uint8_t strip = 0;
  uint8_t motor = 0;
  bool statusLed = false;

  switch (state) {
    case DISARMED: statusLed = false;                    break;
    case ARMING:    statusLed = blinkOn(elapsed, 250);   break;
    case ARMED:     statusLed = true;                    break;
    case COOLDOWN: statusLed = blinkOn(elapsed, 1000); break;
    case TRIGGERED:
      statusLed = true;
      if (stage == 1) {
        strip = blinkOn(elapsed, 500) ? STRIP_MILD : 0;
      } else if (stage == 2) {
        strip = blinkOn(elapsed, 125) ? STRIP_FULL : 0;
      } else {
        strip = blinkOn(elapsed, 60) ? STRIP_FULL : 0;
        if (elapsed < MOTOR_RAMP_MS) {
          motor = map(elapsed, 0, MOTOR_RAMP_MS, 0, MOTOR_MAX);
        } else {
          motor = MOTOR_MAX;
        }
      }
      break;
  }

  analogWrite(PIN_STRIP, strip);
  analogWrite(PIN_MOTOR, motor);
  digitalWrite(PIN_STATUS_LED, statusLed ? HIGH : LOW);
}

void handleSerial() {
  if (!Serial.available()) {
    return;
  }
  char c = Serial.read();

  if (c == 'a' && state == DISARMED) {
    armingDuration = EXIT_DELAY_MS;
    changeState(ARMING, F("arm command"));
  } else if (c == 'd' && state != DISARMED) {
    stopAudio();
    changeState(DISARMED, F("disarm command"));
  } else if (c == 's') {
    logTime();
    Serial.print(F("state="));
    Serial.print(stateName(state));
    Serial.print(F(" stage="));
    Serial.print(stage);
    Serial.print(F(" pir="));
    Serial.print(digitalRead(PIN_PIR));
    Serial.print(F(" audio="));
    Serial.println(audioOk ? F("ok") : F("missing"));
  }
}

void setup() {
  pinMode(PIN_STRIP, OUTPUT);
  digitalWrite(PIN_STRIP, LOW);
  pinMode(PIN_MOTOR, OUTPUT);
  digitalWrite(PIN_MOTOR, LOW);
  pinMode(PIN_STATUS_LED, OUTPUT);
  pinMode(PIN_PIR, INPUT);

  Serial.begin(9600);
  dfSerial.begin(9600);
  logTime();
  Serial.println(F("Intrusion alarm booting"));

  audioOk = dfPlayer.begin(dfSerial);
  if (audioOk) {
    dfPlayer.volume(VOLUME);
  } else {
    logTime();
    Serial.println(F("DFPlayer not found: check wiring and microSD. Running without audio."));
  }

  armingDuration = PIR_WARMUP_MS;
  changeState(ARMING, F("power-on PIR warm-up"));
}

void loop() {
  handleSerial();
  updateAlarm();
  updateOutputs();
}
