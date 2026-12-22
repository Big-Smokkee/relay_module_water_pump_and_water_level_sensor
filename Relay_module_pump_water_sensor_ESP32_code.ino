#include <OneWire.h>
#include <DallasTemperature.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include <XPT2046_Touchscreen.h>
#include <SPI.h>

// -------------------------------------------------------------------
// Relay Logic Configuration
// -------------------------------------------------------------------
#define RELAY_ACTIVE_LOW true 

#if RELAY_ACTIVE_LOW
  #define RELAY_ON  LOW
  #define RELAY_OFF HIGH
#else
  #define RELAY_ON  HIGH
  #define RELAY_OFF LOW
#endif

// -------------------------------------------------------------------
// Hardware Pin Configuration
// -------------------------------------------------------------------
#define ONE_WIRE_BUS      27    // DS18B20 Temp Sensor Data Pin
#define WATER_SENSOR_PIN  34    // Water Level Sensor Analog Pin
#define RELAY_PIN         25    // Relay Pin for Pump

#define TFT_CS            5     // ILI9341 Display CS
#define TFT_DC            2     // ILI9341 Display DC
#define TFT_RST           16    // ILI9341 Display Reset
#define TOUCH_CS          13    // XPT2046 Touch CS

// Touch Calibration & Pressure Threshold
#define TS_MINX 300
#define TS_MAXX 3800
#define TS_MINY 300
#define TS_MAXY 3800
#define MIN_TOUCH_PRESSURE 400 // Pressure filter

// -------------------------------------------------------------------
// Object Instantiations
// -------------------------------------------------------------------
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature sensors(&oneWire);
Adafruit_ILI9341 tft = Adafruit_ILI9341(TFT_CS, TFT_DC, TFT_RST);
XPT2046_Touchscreen touch(TOUCH_CS);

// -------------------------------------------------------------------
// System Control States
// -------------------------------------------------------------------
const unsigned long SENSOR_READ_INTERVAL = 800;
const unsigned long TOUCH_DEBOUNCE_DELAY = 350;

unsigned long lastSensorReadTime = 0;
unsigned long lastTouchTime = 0;

float filteredTempC = 0.0;
float filteredWaterRaw = 0.0;
bool isFirstReading = true;

bool automationEnabled = false; 
bool pumpState = false;        

enum DisplayMode { MODE_DASHBOARD, MODE_COLOR_KEY };
enum SensorStatus { STATUS_OK, STATUS_DISCONNECTED, STATUS_OUT_OF_BOUNDS };
enum WaterLevelState { LEVEL_DRY, LEVEL_LOW, LEVEL_NORMAL, LEVEL_FULL };

DisplayMode currentMode = MODE_DASHBOARD;
SensorStatus tempSensorStatus = STATUS_OK;
WaterLevelState currentWaterLevel = LEVEL_DRY;

// Function Declarations
void initDashboardUI();
void renderColorKeyModal();
void updateDashboardValues(float tempC, float tempF);
void checkTouchInputs();
void setPumpState(bool state);
void processAutomationLogic();
uint16_t getTemperatureColor(float tempC);
WaterLevelState readWaterLevel();

void setup() {
  Serial.begin(115200);
  delay(500);
  Serial.println(F("\n[INFO] Aqua Mate Smart System Initializing..."));

  // Force Relay OFF at boot
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, RELAY_OFF);
  pumpState = false;

  // Initialize Display & Touch
  tft.begin();
  tft.setRotation(1);
  tft.fillScreen(ILI9341_BLACK);

  touch.begin();
  touch.setRotation(1);

  // Initialize DS18B20 Temp Sensor
  sensors.begin();
  sensors.setResolution(12);
  sensors.setWaitForConversion(false);
  sensors.requestTemperatures();

  initDashboardUI();
  Serial.println(F("[INFO] System Ready. All Actuators OFF."));
}

void loop() {
  unsigned long currentMillis = millis();

  checkTouchInputs();

  if (currentMillis - lastSensorReadTime >= SENSOR_READ_INTERVAL) {
    lastSensorReadTime = currentMillis;

    // Temperature Reading
    float currentRawC = sensors.getTempCByIndex(0);
    sensors.requestTemperatures();

    if (currentRawC == DEVICE_DISCONNECTED_C) {
      tempSensorStatus = STATUS_DISCONNECTED;
    } else if (currentRawC < -55.0 || currentRawC > 125.0 || currentRawC == 85.0) {
      tempSensorStatus = STATUS_OUT_OF_BOUNDS;
    } else {
      tempSensorStatus = STATUS_OK;
      if (isFirstReading) {
        filteredTempC = currentRawC;
      } else {
        filteredTempC = (0.3 * currentRawC) + (0.7 * filteredTempC);
      }
    }

    // Water Level Reading
    currentWaterLevel = readWaterLevel();

    if (isFirstReading) isFirstReading = false;

    // Run automation only if enabled
    processAutomationLogic();

    // Serial Logging
    float tempF = (filteredTempC * 9.0 / 5.0) + 32.0;
    Serial.print(F("[SYS] Temp: "));
    Serial.print(filteredTempC, 1);
    Serial.print(F(" C | Water Raw: "));
    Serial.print((int)filteredWaterRaw);
    Serial.print(F(" | Auto: "));
    Serial.print(automationEnabled ? "ON" : "OFF");
    Serial.print(F(" | Pump: "));
    Serial.println(pumpState ? "RUNNING" : "OFF");

    if (currentMode == MODE_DASHBOARD) {
      updateDashboardValues(filteredTempC, tempF);
    }
  }
}

// Adjusted Thresholds: Raw 300-400 is LOW/NORMAL, NOT DRY
WaterLevelState readWaterLevel() {
  int rawAnalog = analogRead(WATER_SENSOR_PIN);
  if (isFirstReading) {
    filteredWaterRaw = rawAnalog;
  } else {
    filteredWaterRaw = (0.2 * rawAnalog) + (0.8 * filteredWaterRaw);
  }

  if (filteredWaterRaw < 150) return LEVEL_DRY;      // Real Dry Threshold
  else if (filteredWaterRaw < 600) return LEVEL_LOW;  // Moderate level
  else if (filteredWaterRaw < 2000) return LEVEL_NORMAL;
  else return LEVEL_FULL;
}

void setPumpState(bool state) {
  pumpState = state;
  digitalWrite(RELAY_PIN, pumpState ? RELAY_ON : RELAY_OFF);
}

void processAutomationLogic() {
  if (!automationEnabled) return; 

  if (currentWaterLevel == LEVEL_FULL && pumpState) {
    setPumpState(false);
    return;
  }

  bool tempUnsafe = (filteredTempC > 32.0 || filteredTempC < 20.0);
  bool waterLow = (currentWaterLevel == LEVEL_DRY); // Only trigger pump if DRY

  if ((waterLow || tempUnsafe) && !pumpState) {
    setPumpState(true);
  } else if (currentWaterLevel == LEVEL_NORMAL && !tempUnsafe && pumpState) {
    setPumpState(false);
  }
}

void checkTouchInputs() {
  if (touch.touched()) {
    TS_Point p = touch.getPoint();

    if (p.z < MIN_TOUCH_PRESSURE) return;

    unsigned long currentMillis = millis();
    if (currentMillis - lastTouchTime < TOUCH_DEBOUNCE_DELAY) return;
    lastTouchTime = currentMillis;

    int touchX = map(p.x, TS_MINX, TS_MAXX, 0, 320);
    int touchY = map(p.y, TS_MINY, TS_MAXY, 0, 240);
    touchX = constrain(touchX, 0, 320);
    touchY = constrain(touchY, 0, 240);

    Serial.print(F("[VALID TOUCH] X: ")); Serial.print(touchX);
    Serial.print(F(" | Y: ")); Serial.print(touchY);
    Serial.print(F(" | Pressure: ")); Serial.println(p.z);

    if (currentMode == MODE_COLOR_KEY) {
      currentMode = MODE_DASHBOARD;
      initDashboardUI();
      return;
    }

    if (currentMode == MODE_DASHBOARD) {
      // Button 1: AUTO TOGGLE [X: 10..155, Y: 145..187]
      if (touchX >= 10 && touchX <= 155 && touchY >= 145 && touchY <= 187) {
        automationEnabled = !automationEnabled;
        initDashboardUI();
      }
      // Button 2: MANUAL PUMP TOGGLE [X: 165..310, Y: 145..187]
      else if (touchX >= 165 && touchX <= 310 && touchY >= 145 && touchY <= 187) {
        automationEnabled = false; // Turn off Auto when manually controlled
        setPumpState(!pumpState);
        initDashboardUI();
      }
      // Button 3: COLOR KEY MODAL [X: 10..310, Y: 195..235]
      else if (touchX >= 10 && touchX <= 310 && touchY >= 195 && touchY <= 235) {
        currentMode = MODE_COLOR_KEY;
        renderColorKeyModal();
      }
    }
  }
}

uint16_t getTemperatureColor(float tempC) {
  if (tempC < 20.0) return ILI9341_CYAN;
  else if (tempC <= 32.0) return ILI9341_GREEN;
  else return ILI9341_RED;
}

void initDashboardUI() {
  tft.fillScreen(ILI9341_BLACK);

  tft.fillRect(0, 0, 320, 30, ILI9341_NAVY);
  tft.drawFastHLine(0, 30, 320, ILI9341_CYAN);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.setCursor(40, 6);
  tft.print(F("AQUA MATE CONTROL"));

  tft.drawRoundRect(10, 36, 145, 102, 6, ILI9341_CYAN);
  tft.setTextColor(ILI9341_CYAN);
  tft.setTextSize(1);
  tft.setCursor(35, 43);
  tft.print(F("WATER TEMP"));
  tft.drawFastHLine(18, 54, 128, ILI9341_DARKGREY);

  tft.drawRoundRect(165, 36, 145, 102, 6, ILI9341_BLUE);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(1);
  tft.setCursor(195, 43);
  tft.print(F("WATER LEVEL"));
  tft.drawFastHLine(173, 54, 128, ILI9341_DARKGREY);

  uint16_t autoBtnColor = automationEnabled ? ILI9341_DARKGREEN : ILI9341_MAROON;
  uint16_t autoBorderColor = automationEnabled ? ILI9341_GREEN : ILI9341_RED;
  tft.fillRoundRect(10, 145, 145, 42, 6, autoBtnColor);
  tft.drawRoundRect(10, 145, 145, 42, 6, autoBorderColor);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(1);
  tft.setCursor(20, 153);
  tft.print(F("AUTO MODE:"));
  tft.setTextSize(2);
  tft.setCursor(50, 166);
  tft.print(automationEnabled ? F("ON") : F("OFF"));

  uint16_t pumpBtnColor = pumpState ? ILI9341_DARKGREEN : ILI9341_DARKGREY;
  uint16_t pumpBorderColor = pumpState ? ILI9341_GREEN : ILI9341_WHITE;
  tft.fillRoundRect(165, 145, 145, 42, 6, pumpBtnColor);
  tft.drawRoundRect(165, 145, 145, 42, 6, pumpBorderColor);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(1);
  tft.setCursor(185, 153);
  tft.print(F("PUMP CONTROL:"));
  tft.setTextSize(2);
  tft.setCursor(210, 166);
  tft.print(pumpState ? F("ON") : F("OFF"));

  tft.fillRoundRect(10, 195, 300, 36, 6, ILI9341_DARKCYAN);
  tft.drawRoundRect(10, 195, 300, 36, 6, ILI9341_CYAN);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(1);
  tft.setCursor(65, 208);
  tft.print(F("[ TOUCH FOR COLOR KEY / INFO ]"));

  float tempF = (filteredTempC * 9.0 / 5.0) + 32.0;
  updateDashboardValues(filteredTempC, tempF);
}

void updateDashboardValues(float tempC, float tempF) {
  tft.fillRect(15, 58, 135, 75, ILI9341_BLACK);
  tft.fillRect(170, 58, 135, 75, ILI9341_BLACK);

  if (tempSensorStatus != STATUS_OK) {
    tft.setTextColor(ILI9341_RED);
    tft.setTextSize(2);
    tft.setCursor(30, 80);
    tft.print(F("OFFLINE"));
  } else {
    uint16_t dynamicColor = getTemperatureColor(tempC);
    tft.setTextColor(dynamicColor);
    tft.setTextSize(2);
    tft.setCursor(20, 68);
    tft.print(tempC, 1);
    tft.print(F(" C"));

    tft.setTextSize(1);
    tft.setCursor(30, 95);
    tft.print(F("(")); tft.print(tempF, 1); tft.print(F(" F)"));
  }

  tft.setTextSize(2);
  tft.setCursor(185, 68);
  switch (currentWaterLevel) {
    case LEVEL_DRY:
      tft.setTextColor(ILI9341_RED);
      tft.print(F("DRY!"));
      break;
    case LEVEL_LOW:
      tft.setTextColor(ILI9341_YELLOW);
      tft.print(F("LOW"));
      break;
    case LEVEL_NORMAL:
      tft.setTextColor(ILI9341_GREEN);
      tft.print(F("NORMAL"));
      break;
    case LEVEL_FULL:
      tft.setTextColor(ILI9341_CYAN);
      tft.print(F("FULL"));
      break;
  }

  tft.setTextSize(1);
  tft.setTextColor(ILI9341_LIGHTGREY);
  tft.setCursor(185, 95);
  tft.print(F("Raw Val: "));
  tft.print((int)filteredWaterRaw);
}

void renderColorKeyModal() {
  tft.fillScreen(ILI9341_BLACK);

  tft.fillRect(0, 0, 320, 30, ILI9341_NAVY);
  tft.drawFastHLine(0, 30, 320, ILI9341_CYAN);
  tft.setTextColor(ILI9341_WHITE);
  tft.setTextSize(2);
  tft.setCursor(40, 6);
  tft.print(F("SYSTEM COLOR GUIDE"));

  tft.fillRoundRect(15, 42, 290, 38, 6, ILI9341_DARKCYAN);
  tft.setTextColor(ILI9341_CYAN);
  tft.setTextSize(1);
  tft.setCursor(25, 55);
  tft.print(F("CYAN : < 20 C / Cold Water"));

  tft.fillRoundRect(15, 88, 290, 38, 6, ILI9341_DARKGREEN);
  tft.setTextColor(ILI9341_GREEN);
  tft.setTextSize(1);
  tft.setCursor(25, 101);
  tft.print(F("GREEN: 20-32 C / Optimal Temp"));

  tft.fillRoundRect(15, 134, 290, 38, 6, ILI9341_MAROON);
  tft.setTextColor(ILI9341_RED);
  tft.setTextSize(1);
  tft.setCursor(25, 147);
  tft.print(F("RED  : > 32 C / High Temp Warning"));

  tft.fillRoundRect(15, 185, 290, 38, 6, ILI9341_DARKGREY);
  tft.setTextColor(ILI9341_YELLOW);
  tft.setTextSize(1);
  tft.setCursor(50, 198);
  tft.print(F(">>> TOUCH ANYWHERE TO RETURN <<<"));
}
