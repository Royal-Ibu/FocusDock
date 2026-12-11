/*
  FocusDock Firmware v0.2
  
  HARDWARE PIN MAP (taken from my FocusDock.kicad_sch project file)
  TFT CS       -> D5
  TFT DC       -> D4
  TFT SCL/SCK  -> D9 (custom SPI clock pin)
  TFT SDA/MOSI -> D10
  TFT RST      -> 3V3 on the PCB; no MCU pin is used
  TFT BL       -> GND on the PCB; backlight is permanently enabled

  Buzzer +     -> D7
  Buzzer -     -> GND

  SW1          -> D1 (start / pause / resume)
  SW2          -> D2 (cancel / return to preset screen)
  Encoder A    -> D3
  Encoder B    -> D6
  Encoder SW   -> D8 (select preset / skip break)

  XIAO ESP32-C3 GPIO mapping:
  D1=GPIO3, D2=GPIO4, D3=GPIO5, D4=GPIO6, D5=GPIO7,
  D6=GPIO21, D7=GPIO20, D8=GPIO8, D9=GPIO9, D10=GPIO10.

  IMPORTANT BOOT NOTE (I still need to add this)


  LIBRARIES:
  - DIYables_TFT_SPI (includes the Adafruit_GFX-compatible drawing API)
  - SPI (included with the ESP32 Arduino core)
*/

#include <Arduino.h>
#include <SPI.h>
#include <DIYables_TFT_SPI.h>
#include <stdio.h>


// 1. HARDWARE CONFIGURATION

// TFT control pins. The display's RESET pin is tied to 3.3V on the PCB,
// therefore the driver receives -1 for the reset pin (no GPIO control)
// constexpr = A small number that will never change (important so it doesn't accidently change values)
constexpr int8_t TFT_CS_PIN   = D5;
constexpr int8_t TFT_DC_PIN   = D4;
constexpr int8_t TFT_SCLK_PIN = D9;
constexpr int8_t TFT_MOSI_PIN = D10;
constexpr int8_t TFT_RST_PIN  = -1;

// Other connected components
constexpr int8_t BUZZER_PIN        = D7;
constexpr int8_t BUTTON_START_PIN  = D1;  // SW1
constexpr int8_t BUTTON_CANCEL_PIN = D2;  // SW2
constexpr int8_t ENCODER_A_PIN     = D3;
constexpr int8_t ENCODER_B_PIN     = D6;
constexpr int8_t ENCODER_SW_PIN    = D8;  // SW3 push switch

// Native portrait dimensions from the 2.25-inch BLARE ST7789 panel
constexpr uint16_t TFT_NATIVE_WIDTH  = 76;
constexpr uint16_t TFT_NATIVE_HEIGHT = 284;
constexpr uint8_t  TFT_ROTATION      = 1; // landscape: 284 wide x 76 high

// true = passive piezo (tone/frequency control)
// false = active buzzer (GPIO ON/OFF control)
constexpr bool BUZZER_IS_PASSIVE = true;

// moves the preset selection in the opposite direction
constexpr int8_t ENCODER_DIRECTION = -1;


DIYables_ST7789_SPI tft(
  TFT_NATIVE_WIDTH,
  TFT_NATIVE_HEIGHT,
  TFT_CS_PIN,
  TFT_DC_PIN,
  TFT_RST_PIN
);

// RGB565 colour palette
constexpr uint16_t COLOR_BACKGROUND = 0x0841;
constexpr uint16_t COLOR_PANEL      = 0x18E3;
constexpr uint16_t COLOR_TEXT       = 0xFFFF;
constexpr uint16_t COLOR_MUTED      = 0x9CF3;
constexpr uint16_t COLOR_FOCUS      = 0x07E0;
constexpr uint16_t COLOR_BREAK      = 0xFD20;
constexpr uint16_t COLOR_BAR_EMPTY  = 0x3186;

// The screen dimensions after setRotation(1)
constexpr int16_t SCREEN_WIDTH  = 284;
constexpr int16_t SCREEN_HEIGHT = 76;


// TIMER PRESETS (WIP)

struct TimerPreset {
  uint16_t focusMinutes;
  uint16_t breakMinutes;
  const char *label;
};

// Values for preset sessions
const TimerPreset PRESETS[] = {
  {25,  5,  "POMODORO"},
  {50,  10, "DEEP WORK"},
  {75,  10, "EXTENDED"},
  {90,  10, "LONG SESSION"}
}; 

constexpr uint8_t PRESET_COUNT = sizeof(PRESETS) / sizeof(PRESETS[0]);
uint8_t selectedPreset = 0;


// APPLICATION AND TIMER STATE

enum class AppMode : uint8_t {
  HOME,
  FOCUS,
  BREAK
};

AppMode appMode = AppMode::HOME;

bool timerRunning = false;
bool timerHasStarted = false;

uint32_t timerDurationMs = 0;
uint32_t timerRemainingMs = 0;
uint32_t timerLastUpdateMs = 0;
uint32_t lastDrawnSeconds = UINT32_MAX;

uint32_t completedSessions = 0;
bool showCompletionMessage = false;
uint32_t completionMessageStartedMs = 0;
constexpr uint32_t COMPLETION_MESSAGE_DURATION_MS = 3500;

// Convert minutes to milliseconds without overflowing a 16-bit calculation
uint32_t minutesToMilliseconds(uint16_t minutes) {
  return static_cast<uint32_t>(minutes) * 60UL * 1000UL;
}


// DEBOUNCED PUSH-BUTTON INPUT

constexpr uint32_t BUTTON_DEBOUNCE_MS = 35;

struct DebouncedButton {
  int8_t pin = -1;
  bool stableState = HIGH;
  bool lastReading = HIGH;
  uint32_t lastChangeMs = 0;

  void begin(int8_t gpioPin) {
    pin = gpioPin;
    pinMode(pin, INPUT_PULLUP);

    // Capture the real state at startup so a button held at boot doesn't create a false press event once the main loop begins
    stableState = digitalRead(pin);
    lastReading = stableState;
    lastChangeMs = millis();
  }

  // Returns true exactly once when a debounced LOW (pressed) state begins
  bool wasPressed() {
    const uint32_t now = millis();
    const bool reading = digitalRead(pin);

    if (reading != lastReading) {
      lastReading = reading;
      lastChangeMs = now;
    }

    if ((now - lastChangeMs) >= BUTTON_DEBOUNCE_MS &&
        reading != stableState) {
      stableState = reading;
      return (stableState == LOW);
    }

    return false;
  }
};

DebouncedButton startButton;
DebouncedButton cancelButton;
DebouncedButton encoderButton;

// ROTARY ENCODER INPUT

// The EC11 encoder is read by polling its two quadrature channels.
uint8_t previousEncoderState = 0;
int8_t encoderTransitionCount = 0;

// Gray-code lookup table. Invalid jumps (two bits changing at once) count 0
const int8_t ENCODER_TRANSITIONS[16] = {
   0, -1,  1,  0,
   1,  0,  0, -1,
  -1,  0,  0,  1,
   0,  1, -1,  0
};

void beginEncoder() {
  pinMode(ENCODER_A_PIN, INPUT_PULLUP);
  pinMode(ENCODER_B_PIN, INPUT_PULLUP);

  previousEncoderState =
    (static_cast<uint8_t>(digitalRead(ENCODER_A_PIN)) << 1) |
    static_cast<uint8_t>(digitalRead(ENCODER_B_PIN));

  encoderTransitionCount = 0;
}

// Returns -1, 0, or +1 after a full encoder detent is detected
int8_t readEncoderStep() {
  const uint8_t currentState =
    (static_cast<uint8_t>(digitalRead(ENCODER_A_PIN)) << 1) |
    static_cast<uint8_t>(digitalRead(ENCODER_B_PIN));

  const uint8_t tableIndex = (previousEncoderState << 2) | currentState;
  encoderTransitionCount += ENCODER_TRANSITIONS[tableIndex];
  previousEncoderState = currentState;

  if (encoderTransitionCount >= 4) {
    encoderTransitionCount = 0;
    return ENCODER_DIRECTION;
  }

  if (encoderTransitionCount <= -4) {
    encoderTransitionCount = 0;
    return -ENCODER_DIRECTION;
  }

  return 0;
}


// NON-BLOCKING BUZZER NOTIFICATIONS

struct BeepStep {
  uint16_t frequencyHz; // 0 means silence
  uint16_t durationMs;
};

// Calm notification when the focus interval ends
const BeepStep FOCUS_FINISHED_PATTERN[] = {
  {1500, 80},
  {0,    120},
  {1500, 80}
};

// One slightly longer note when the break interval ends
const BeepStep BREAK_FINISHED_PATTERN[] = {
  {1200, 160}
};

const BeepStep *activeBeepPattern = nullptr;
uint8_t activeBeepCount = 0;
uint8_t activeBeepIndex = 0;
uint32_t activeBeepStartedMs = 0;
bool buzzerPatternRunning = false;

void writeBuzzer(uint16_t frequencyHz) {
  const bool buzzerOn = (frequencyHz != 0);

  if (BUZZER_IS_PASSIVE) {
    if (buzzerOn) {
      tone(BUZZER_PIN, frequencyHz);
    } else {
      noTone(BUZZER_PIN);
    }
  } else {
    digitalWrite(BUZZER_PIN, buzzerOn ? HIGH : LOW);
  }
}

void stopBuzzer() {
  writeBuzzer(0);
  buzzerPatternRunning = false;
  activeBeepPattern = nullptr;
  activeBeepCount = 0;
  activeBeepIndex = 0;
}

void startBuzzerPattern(const BeepStep *pattern, uint8_t count) {
  stopBuzzer();

  if (pattern == nullptr || count == 0) {
    return;
  }

  activeBeepPattern = pattern;
  activeBeepCount = count;
  activeBeepIndex = 0;
  activeBeepStartedMs = millis();
  buzzerPatternRunning = true;

  writeBuzzer(activeBeepPattern[activeBeepIndex].frequencyHz);
}

// Called repeatedly from loop(). No delay() is used, so timer/input polling continues while a notification is playing
void serviceBuzzer() {
  if (!buzzerPatternRunning || activeBeepPattern == nullptr) {
    return;
  }

  const uint32_t now = millis();
  const uint16_t stepDuration =
    activeBeepPattern[activeBeepIndex].durationMs;

  if ((now - activeBeepStartedMs) < stepDuration) {
    return;
  }

  activeBeepIndex++;

  if (activeBeepIndex >= activeBeepCount) {
    stopBuzzer();
    return;
  }

  activeBeepStartedMs = now;
  writeBuzzer(activeBeepPattern[activeBeepIndex].frequencyHz);
}


// DISPLAY DRAWING HELPERS (284 x 76 LANDSCAPE)

void drawHomeScreen() {
  tft.fillScreen(COLOR_BACKGROUND);
  tft.setTextWrap(false);

  const TimerPreset &preset = PRESETS[selectedPreset];

  // Header
  tft.setTextSize(1);
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(8, 4);
  tft.print("FOCUSDOCK");

  tft.setTextColor(COLOR_MUTED);
  if (showCompletionMessage) {
    tft.setCursor(204, 4);
    tft.print("SESSION DONE");
  } else {
    tft.setCursor(218, 4);
    tft.print("PRESET ");
    tft.print(selectedPreset + 1);
    tft.print("/");
    tft.print(PRESET_COUNT);
  }

  tft.drawFastHLine(8, 15, 268, COLOR_PANEL);

  // Selected focus duration: large number on the left
  tft.setTextSize(3);
  tft.setTextColor(COLOR_FOCUS);
  tft.setCursor(10, 21);
  tft.print(preset.focusMinutes);

  tft.setTextSize(1);
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(58, 28);
  tft.print("MIN FOCUS");
  tft.setTextColor(COLOR_MUTED);
  tft.setCursor(58, 41);
  tft.print(preset.label);

  // Break length on the right
  tft.setTextSize(1);
  tft.setTextColor(COLOR_MUTED);
  tft.setCursor(174, 22);
  tft.print("AUTOMATIC BREAK");

  tft.setTextSize(2);
  tft.setTextColor(COLOR_BREAK);
  tft.setCursor(174, 35);
  if (preset.breakMinutes < 10) {
    tft.print("0");
  }
  tft.print(preset.breakMinutes);
  tft.print(" MIN");

  tft.drawFastHLine(8, 54, 268, COLOR_PANEL);

  tft.setTextSize(1);
  tft.setTextColor(COLOR_MUTED);
  tft.setCursor(8, 62);
  tft.print("TURN: CHANGE   PRESS: SELECT");

  tft.setCursor(220, 62);
  tft.print("DONE ");
  tft.print(completedSessions);
}

void drawTimerHeader() {
  tft.fillRect(0, 0, SCREEN_WIDTH, 16, COLOR_BACKGROUND);

  tft.setTextSize(1);
  tft.setTextColor(appMode == AppMode::FOCUS ? COLOR_FOCUS : COLOR_BREAK);
  tft.setCursor(8, 4);
  tft.print(appMode == AppMode::FOCUS ? "FOCUS" : "BREAK");

  const char *statusText = "READY";
  if (timerHasStarted) {
    statusText = timerRunning ? "RUNNING" : "PAUSED";
  }

  tft.setTextColor(COLOR_MUTED);
  tft.setCursor(234, 4);
  tft.print(statusText);

  tft.drawFastHLine(8, 15, 268, COLOR_PANEL);
}

void drawTimerTime() {
  char timeText[8];

  // Round upward so a timer with a fraction of a second remaining still shows 00:01 rather than appearing finished early
  const uint32_t totalSeconds = (timerRemainingMs + 999UL) / 1000UL;
  const uint32_t minutes = totalSeconds / 60UL;
  const uint32_t seconds = totalSeconds % 60UL;

  snprintf(timeText, sizeof(timeText), "%02lu:%02lu",
           static_cast<unsigned long>(minutes),
           static_cast<unsigned long>(seconds));

  // The default GFX font is 6 pixels wide per character. At text size 4, the five-character MM:SS string is 120 pixels wide
  constexpr int16_t TIME_TEXT_WIDTH = 120;
  const int16_t timeX = (SCREEN_WIDTH - TIME_TEXT_WIDTH) / 2;

  tft.fillRect(0, 17, SCREEN_WIDTH, 34, COLOR_BACKGROUND);
  tft.setTextSize(4);
  tft.setTextColor(COLOR_TEXT);
  tft.setCursor(timeX, 18);
  tft.print(timeText);
}

void drawTimerProgress() {
  constexpr int16_t BAR_X = 8;
  constexpr int16_t BAR_Y = 55;
  constexpr int16_t BAR_W = 268;
  constexpr int16_t BAR_H = 6;

  // Clear the entire bar region before redrawing its outline and fill
  tft.fillRect(BAR_X - 1, BAR_Y - 1, BAR_W + 2, BAR_H + 2,
               COLOR_BACKGROUND);
  tft.drawRoundRect(BAR_X, BAR_Y, BAR_W, BAR_H, 3, COLOR_BAR_EMPTY);

  if (timerDurationMs == 0) {
    return;
  }

  const uint32_t elapsedMs = timerDurationMs - timerRemainingMs;
  const uint16_t fillWidth = static_cast<uint16_t>(
    (static_cast<uint64_t>(elapsedMs) * (BAR_W - 4)) / timerDurationMs
  );

  if (fillWidth > 0) {
    const uint16_t barColor =
      (appMode == AppMode::FOCUS) ? COLOR_FOCUS : COLOR_BREAK;
    tft.fillRoundRect(BAR_X + 2, BAR_Y + 2, fillWidth, BAR_H - 4, 1,
                      barColor);
  }
}

void drawTimerFooter() {
  tft.fillRect(0, 64, SCREEN_WIDTH, 12, COLOR_BACKGROUND);
  tft.setTextSize(1);
  tft.setTextColor(COLOR_MUTED);
  tft.setCursor(8, 66);

  if (appMode == AppMode::BREAK) {
    tft.print("SW1: PAUSE   SW2: CANCEL   KNOB: SKIP");
  } else {
    tft.print("SW1: PAUSE   SW2: CANCEL");
  }
}

void drawTimerScreen() {
  tft.fillScreen(COLOR_BACKGROUND);
  tft.setTextWrap(false);

  drawTimerHeader();
  drawTimerTime();
  drawTimerProgress();
  drawTimerFooter();

  lastDrawnSeconds = (timerRemainingMs + 999UL) / 1000UL;
}

void refreshTimerValues() {
  drawTimerTime();
  drawTimerProgress();
  lastDrawnSeconds = (timerRemainingMs + 999UL) / 1000UL;
}


// TIMER STATE TRANSITIONS

void returnHome(bool cancelled) {
  timerRunning = false;
  timerHasStarted = false;
  timerDurationMs = 0;
  timerRemainingMs = 0;
  lastDrawnSeconds = UINT32_MAX;
  appMode = AppMode::HOME;

  stopBuzzer();

  if (cancelled) {
    showCompletionMessage = false;
  }

  drawHomeScreen();
}

void selectCurrentPreset() {
  stopBuzzer();

  timerDurationMs = minutesToMilliseconds(PRESETS[selectedPreset].focusMinutes);
  timerRemainingMs = timerDurationMs;
  timerRunning = false;
  timerHasStarted = false;
  timerLastUpdateMs = millis();
  lastDrawnSeconds = UINT32_MAX;
  appMode = AppMode::FOCUS;
  showCompletionMessage = false;

  drawTimerScreen();
}

void startOrPauseTimer() {
  if (appMode == AppMode::HOME) {
    return;
  }

  if (timerRunning) {
    timerRunning = false;
  } else {
    timerRunning = true;
    timerHasStarted = true;
    timerLastUpdateMs = millis();
  }

  drawTimerHeader();
}

void onFocusFinished() {
  // The short focus-complete notification plays while the break has already started. The timer itself is not paused by the notification
  appMode = AppMode::BREAK;
  timerDurationMs = minutesToMilliseconds(PRESETS[selectedPreset].breakMinutes);
  timerRemainingMs = timerDurationMs;
  timerRunning = true;
  timerHasStarted = true;
  timerLastUpdateMs = millis();

  drawTimerScreen();
  startBuzzerPattern(
    FOCUS_FINISHED_PATTERN,
    sizeof(FOCUS_FINISHED_PATTERN) / sizeof(FOCUS_FINISHED_PATTERN[0])
  );
}

void onBreakFinished() {
  completedSessions++;
  showCompletionMessage = true;
  completionMessageStartedMs = millis();

  // returnHome() stops the previous buzzer pattern. Start the break-complete sound afterwards so it is not accidentally cancelled
  returnHome(false);
  startBuzzerPattern(
    BREAK_FINISHED_PATTERN,
    sizeof(BREAK_FINISHED_PATTERN) / sizeof(BREAK_FINISHED_PATTERN[0])
  );
}

void updateTimer() {
  if (!timerRunning || appMode == AppMode::HOME) {
    return;
  }

  const uint32_t now = millis();
  const uint32_t elapsedMs = now - timerLastUpdateMs;
  timerLastUpdateMs = now;

  if (elapsedMs >= timerRemainingMs) {
    timerRemainingMs = 0;

    if (appMode == AppMode::FOCUS) {
      onFocusFinished();
    } else {
      onBreakFinished();
    }
    return;
  }

  timerRemainingMs -= elapsedMs;

  const uint32_t remainingSeconds = (timerRemainingMs + 999UL) / 1000UL;
  if (remainingSeconds != lastDrawnSeconds) {
    refreshTimerValues();
  }
}


// USER INPUT HANDLERS

void handleEncoderTurn(int8_t direction) {
  if (appMode != AppMode::HOME || direction == 0) {
    return;
  }

  int16_t nextPreset = static_cast<int16_t>(selectedPreset) + direction;

  // Wrap around so the first/last preset can be reached without reversing
  if (nextPreset < 0) {
    nextPreset = PRESET_COUNT - 1;
  } else if (nextPreset >= PRESET_COUNT) {
    nextPreset = 0;
  }

  selectedPreset = static_cast<uint8_t>(nextPreset);
  drawHomeScreen();
}

void handleEncoderPress() {
  if (appMode == AppMode::HOME) {
    selectCurrentPreset();
  } else if (appMode == AppMode::BREAK) {
    // Pressing the encoder during a break skips the remaining break time and completes the focus/break cycle
    onBreakFinished();
  }
  // Encoder press has no action while a focus timer is active
}

void handleStartButton() {
  startOrPauseTimer();
}

void handleCancelButton() {
  if (appMode != AppMode::HOME) {
    returnHome(true);
  }
}


// ARDUINO SETUP AND MAIN LOOP

void setup() {
  Serial.begin(115200);

  // All push buttons are wired to ground when pressed, so INPUT_PULLUP is used and an activated switch reads LOW
  startButton.begin(BUTTON_START_PIN);
  cancelButton.begin(BUTTON_CANCEL_PIN);
  encoderButton.begin(ENCODER_SW_PIN);
  beginEncoder();

  pinMode(BUZZER_PIN, OUTPUT);
  stopBuzzer();

  // IMPORTANT: the schematic uses D9 for TFT SCL and D10 for TFT SDA/MOSI.
  // Those are not the XIAO ESP32-C3's usual SCK/MOSI combination, so map the SPI bus explicitly. The display library's begin() calls SPI.begin() too; on the ESP32 core that second call leaves an already-started bus alone
  SPI.begin(TFT_SCLK_PIN, -1, TFT_MOSI_PIN, -1);

  // This driver detects the 76x284 panel, selects its panel offset/BGR settings and uses its tested default SPI clock. RESET is tied high on the PCB
  tft.begin();
  tft.setRotation(TFT_ROTATION);
  tft.setTextWrap(false);

  drawHomeScreen();

  Serial.println("FocusDock firmware v0.2 ready.");
}

void loop() {
  // Poll inputs continuously for responsive controls
  const int8_t encoderStep = readEncoderStep();
  if (encoderStep != 0) {
    handleEncoderTurn(encoderStep);
  }

  if (encoderButton.wasPressed()) {
    handleEncoderPress();
  }

  if (startButton.wasPressed()) {
    handleStartButton();
  }

  if (cancelButton.wasPressed()) {
    handleCancelButton();
  }

  // The timer and buzzer run without blocking delays
  updateTimer();
  serviceBuzzer();

  // Remove the temporary completion indicator after a few seconds
  if (appMode == AppMode::HOME && showCompletionMessage &&
      (millis() - completionMessageStartedMs >=
       COMPLETION_MESSAGE_DURATION_MS)) {
    showCompletionMessage = false;
    drawHomeScreen();
  }
}

// End of my program!