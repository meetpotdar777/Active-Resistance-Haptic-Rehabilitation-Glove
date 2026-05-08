// =============================================================================
// Variable-Stiffness Haptic Rehabilitation Glove — sketch.ino (Wokwi)
// All source files merged into one for direct paste into Wokwi sketch tab.
// =============================================================================
// Serial commands (115200 baud):
//   'n'  — advance to next stage
//   'r'  — restart session from stage 0
//   'e'  — emergency stop (release all servos)
//   's'  — print current status snapshot
// =============================================================================

#include <Arduino.h>
#include <Servo.h>
#include <math.h>

// =============================================================================
// config.h
// =============================================================================

// FSR pins: A0–A4 as numeric values for ATmega328P
static constexpr uint8_t FSR_PIN[5]   = { 14, 15, 16, 17, 18 };
// Servo PWM pins
static constexpr uint8_t SERVO_PIN[5] = { 3, 5, 6, 9, 10 };

static constexpr uint8_t  NUM_FINGERS            = 5;
static constexpr uint8_t  FINGER_THUMB           = 0;
static constexpr uint8_t  FINGER_INDEX           = 1;
static constexpr uint8_t  FINGER_MIDDLE          = 2;
static constexpr uint8_t  FINGER_RING            = 3;
static constexpr uint8_t  FINGER_PINKY           = 4;

// ADC / FSR
static constexpr uint8_t  FSR_EMA_ALPHA          = 51;   // ~0.2 smoothing
static constexpr uint16_t FSR_CONTACT_THRESHOLD  = 30;
static constexpr uint16_t FSR_MAX_RAW            = 900;

// Servo geometry (degrees)
static constexpr uint8_t  SERVO_ANGLE_REST       = 90;
static constexpr uint8_t  SERVO_ANGLE_MAX_RES    = 160;
static constexpr uint8_t  SERVO_ANGLE_MIN        = 80;
static constexpr uint8_t  SERVO_MAX_SLEW_DEG     = 2;

// Recovery curve
static constexpr uint32_t STAGE_DURATION_MS      = 300000UL; // 5 min
static constexpr float    CURVE_PEAK_MULTIPLIER  = 0.4f;
static constexpr float    CURVE_STEEPNESS        = 6.0f;

// Timing
static constexpr uint16_t LOOP_INTERVAL_MS       = 20;   // 50 Hz
static constexpr uint16_t TELEMETRY_INTERVAL_MS  = 500;

// =============================================================================
// FSRDriver
// =============================================================================

class FSRDriver {
public:
    void init() {
        for (uint8_t i = 0; i < NUM_FINGERS; i++) {
            pinMode(FSR_PIN[i], INPUT);
            _emaAccum[i] = 0;
            _smoothed[i] = 0;
        }
    }

    void update() {
        for (uint8_t i = 0; i < NUM_FINGERS; i++) {
            uint16_t raw = (uint16_t)analogRead(FSR_PIN[i]);
            _emaAccum[i] = _emaStep(_emaAccum[i], raw);
            _smoothed[i] = (uint16_t)(_emaAccum[i] >> 8);
        }
    }

    float getNormalisedForce(uint8_t finger) const {
        if (finger >= NUM_FINGERS) return 0.0f;
        uint16_t val = _smoothed[finger];
        if (val <= FSR_CONTACT_THRESHOLD) return 0.0f;
        if (val >= FSR_MAX_RAW) return 1.0f;
        return (float)(val - FSR_CONTACT_THRESHOLD) /
               (float)(FSR_MAX_RAW - FSR_CONTACT_THRESHOLD);
    }

    bool     isInContact(uint8_t finger) const { return finger < NUM_FINGERS && _smoothed[finger] > FSR_CONTACT_THRESHOLD; }
    uint16_t getRawADC  (uint8_t finger) const { return finger < NUM_FINGERS ? _smoothed[finger] : 0; }

private:
    uint32_t _emaAccum[NUM_FINGERS];
    uint16_t _smoothed[NUM_FINGERS];

    static uint32_t _emaStep(uint32_t accum, uint16_t sample) {
        int32_t error      = ((int32_t)sample << 8) - (int32_t)accum;
        int32_t correction = (error * (int32_t)FSR_EMA_ALPHA) >> 8;
        return (uint32_t)((int32_t)accum + correction);
    }
};

// =============================================================================
// ServoDriver
// =============================================================================

class ServoDriver {
public:
    void init() {
        for (uint8_t i = 0; i < NUM_FINGERS; i++) {
            _servo[i].attach(SERVO_PIN[i]);
            _currentAngle[i] = SERVO_ANGLE_REST;
            _servo[i].write(SERVO_ANGLE_REST);
        }
        delay(500);
    }

    void update(const float force[NUM_FINGERS], float curveGain) {
        for (uint8_t i = 0; i < NUM_FINGERS; i++) {
            uint8_t target  = _forceToAngle(force[i], curveGain);
            _currentAngle[i] = _slew(_currentAngle[i], target);
            _servo[i].write(_currentAngle[i]);
        }
    }

    uint8_t getCurrentAngle(uint8_t finger) const {
        return (finger < NUM_FINGERS) ? _currentAngle[finger] : SERVO_ANGLE_REST;
    }

    void releaseAll() {
        for (uint8_t i = 0; i < NUM_FINGERS; i++) {
            _currentAngle[i] = SERVO_ANGLE_REST;
            _servo[i].write(SERVO_ANGLE_REST);
        }
    }

private:
    Servo   _servo[NUM_FINGERS];
    uint8_t _currentAngle[NUM_FINGERS];

    static uint8_t _slew(uint8_t current, uint8_t target) {
        if (current == target) return current;
        int16_t diff = (int16_t)target - (int16_t)current;
        if (diff > 0) {
            int16_t step = (diff < (int16_t)SERVO_MAX_SLEW_DEG) ? diff : (int16_t)SERVO_MAX_SLEW_DEG;
            return (uint8_t)(current + step);
        } else {
            int16_t step = (-diff < (int16_t)SERVO_MAX_SLEW_DEG) ? -diff : (int16_t)SERVO_MAX_SLEW_DEG;
            return (uint8_t)(current - step);
        }
    }

    static uint8_t _forceToAngle(float force, float curveGain) {
        float ef = force * curveGain;
        if (ef < 0.0f) ef = 0.0f;
        if (ef > 1.0f) ef = 1.0f;
        float angle = (float)SERVO_ANGLE_REST + ef * (float)(SERVO_ANGLE_MAX_RES - SERVO_ANGLE_REST);
        if (angle < (float)SERVO_ANGLE_MIN) angle = (float)SERVO_ANGLE_MIN;
        return (uint8_t)angle;
    }
};

// =============================================================================
// RecoveryCurve
// =============================================================================

enum class RecoveryPhase : uint8_t { RAMP_UP = 0, PLATEAU = 1, RAMP_DOWN = 2, COMPLETE = 3 };

class RecoveryCurve {
public:
    void begin() {
        _sessionStart = millis();
        _stageIndex   = 0;
        _phase        = RecoveryPhase::RAMP_UP;
        _lastGain     = 0.0f;
    }

    void nextStage() {
        _sessionStart = millis();
        _stageIndex++;
        _phase    = RecoveryPhase::RAMP_UP;
        _lastGain = 0.0f;
    }

    float getGain() {
        if (_phase == RecoveryPhase::COMPLETE) return 0.0f;

        float t = (float)elapsedMs() / (float)STAGE_DURATION_MS;
        if (t > 1.0f) t = 1.0f;

        static constexpr float T_PLATEAU_START  = 0.50f;
        static constexpr float T_RAMPDOWN_START = 0.75f;

        float gain = 0.0f;

        if (t < T_PLATEAU_START) {
            _phase = RecoveryPhase::RAMP_UP;
            gain   = CURVE_PEAK_MULTIPLIER * _sigmoid(t / T_PLATEAU_START, CURVE_STEEPNESS);

        } else if (t < T_RAMPDOWN_START) {
            _phase = RecoveryPhase::PLATEAU;
            gain   = CURVE_PEAK_MULTIPLIER;

        } else {
            float x = (t - T_RAMPDOWN_START) / (1.0f - T_RAMPDOWN_START);
            gain     = CURVE_PEAK_MULTIPLIER * (1.0f - _sigmoid(x, CURVE_STEEPNESS));
            _phase   = (t >= 1.0f) ? RecoveryPhase::COMPLETE : RecoveryPhase::RAMP_DOWN;
            if (_phase == RecoveryPhase::COMPLETE) gain = 0.0f;
        }

        _lastGain = gain;
        return gain;
    }

    RecoveryPhase getPhase()           const { return _phase; }
    uint32_t      elapsedMs()          const { return millis() - _sessionStart; }
    bool          isSessionComplete()  const { return _phase == RecoveryPhase::COMPLETE; }

private:
    uint32_t      _sessionStart;
    uint8_t       _stageIndex;
    RecoveryPhase _phase;
    float         _lastGain;

    static float _sigmoid(float x, float k) {
        return 1.0f / (1.0f + expf(-k * (x - 0.5f)));
    }
};

// =============================================================================
// Main
// =============================================================================

static FSRDriver     fsr;
static ServoDriver   servos;
static RecoveryCurve curve;

static bool     emergencyStop     = false;
static uint32_t lastControlTick   = 0;
static uint32_t lastTelemetryTick = 0;

static void printPhaseLabel(RecoveryPhase phase) {
    switch (phase) {
        case RecoveryPhase::RAMP_UP:   Serial.print(F("RAMP_UP"));   break;
        case RecoveryPhase::PLATEAU:   Serial.print(F("PLATEAU"));   break;
        case RecoveryPhase::RAMP_DOWN: Serial.print(F("RAMP_DOWN")); break;
        case RecoveryPhase::COMPLETE:  Serial.print(F("COMPLETE"));  break;
        default:                       Serial.print(F("UNKNOWN"));   break;
    }
}

static void printTelemetry(const float force[NUM_FINGERS], float gain) {
    char buf[80];
    Serial.print(F("["));
    printPhaseLabel(curve.getPhase());
    Serial.print(F("] "));

    uint32_t sec = curve.elapsedMs() / 1000UL;
    snprintf(buf, sizeof(buf), "t=%lus gain=%.2f | ", sec, (double)gain);
    Serial.print(buf);

    const char* names[NUM_FINGERS] = { "Th", "Ix", "Md", "Rg", "Pk" };
    for (uint8_t i = 0; i < NUM_FINGERS; i++) {
        snprintf(buf, sizeof(buf), "%s:%.2f@%d ", names[i], (double)force[i], servos.getCurrentAngle(i));
        Serial.print(buf);
    }
    Serial.println();
}

static void handleSerial() {
    if (!Serial.available()) return;
    char cmd = (char)Serial.read();
    switch (cmd) {
        case 'n':
            curve.nextStage();
            Serial.println(F("[CMD] Advanced to next session stage."));
            break;
        case 'r':
            curve.begin();
            emergencyStop = false;
            Serial.println(F("[CMD] Session restarted from stage 0."));
            break;
        case 'e':
            emergencyStop = true;
            servos.releaseAll();
            Serial.println(F("[EMERGENCY] All servos released. Send 'r' to restart."));
            break;
        case 's': {
            float force[NUM_FINGERS];
            for (uint8_t i = 0; i < NUM_FINGERS; i++) force[i] = fsr.getNormalisedForce(i);
            printTelemetry(force, curve.getGain());
            break;
        }
        default: break;
    }
}

void setup() {
    Serial.begin(115200);
    Serial.println(F("=== Rehab Glove Controller v1.0 ==="));
    Serial.println(F("Commands: n=next stage  r=restart  e=emergency stop  s=status"));
    fsr.init();
    servos.init();
    curve.begin();
    Serial.println(F("System ready. Session started."));
    lastControlTick   = millis();
    lastTelemetryTick = millis();
}

void loop() {
    handleSerial();
    if (emergencyStop) return;

    uint32_t now = millis();

    if (now - lastControlTick >= LOOP_INTERVAL_MS) {
        lastControlTick = now;

        fsr.update();
        float force[NUM_FINGERS];
        for (uint8_t i = 0; i < NUM_FINGERS; i++) force[i] = fsr.getNormalisedForce(i);

        float gain = curve.getGain();
        servos.update(force, gain);

        if (now - lastTelemetryTick >= TELEMETRY_INTERVAL_MS) {
            lastTelemetryTick = now;
            printTelemetry(force, gain);
        }

        if (curve.isSessionComplete()) {
            servos.releaseAll();
            Serial.println(F("[INFO] Session stage complete. Send 'n' for next stage."));
        }
    }
}