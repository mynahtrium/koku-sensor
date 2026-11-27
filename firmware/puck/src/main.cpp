// Koku Sensor — puck, step 1
// Every 10 seconds: read temperature + humidity (SHT40), read the smell sensor
// (SGP40) in low-power mode, turn that into a VOC index, print one CSV line.

#include <Arduino.h>
#include <Wire.h>
#include <SensirionI2CSgp40.h>
#include <SensirionI2cSht4x.h>
#include <VOCGasIndexAlgorithm.h>

// ---- Settings you might change -------------------------------------------
const int I2C_SDA_PIN = 6;  // wire SDA of both sensors here
const int I2C_SCL_PIN = 7;  // wire SCL of both sensors here
const float SAMPLE_SECONDS = 10.0f;  // Sensirion tested low-power mode at 10 s

// ---- Sensors ---------------------------------------------------------------
SensirionI2cSht4x sht40;
SensirionI2CSgp40 sgp40;

// Turns raw SGP40 numbers into a "VOC index": ~100 = normal air for this
// room, higher = worse than usual, lower = better than usual. It learns what
// "normal" is by itself, so it must be told how often we sample.
VOCGasIndexAlgorithm vocAlgorithm(SAMPLE_SECONDS);

// The SGP40 wants temperature and humidity as "ticks" (0..65535), not °C/%.
// These defaults (25 °C, 50 %) are used if the SHT40 read fails.
uint16_t humidityToTicks(float rh) { return (uint16_t)(rh * 65535.0f / 100.0f); }
uint16_t temperatureToTicks(float c) { return (uint16_t)((c + 45.0f) * 65535.0f / 175.0f); }
const uint16_t DEFAULT_RH_TICKS = 0x8000;
const uint16_t DEFAULT_T_TICKS = 0x6666;

void printError(const char* what, uint16_t error) {
  char message[64];
  errorToString(error, message, sizeof(message));
  Serial.printf("# ERROR %s: %s\n", what, message);
}

// Low-power reading: the first command switches the heater on (result thrown
// away), we wait for the hot plate to settle, read for real, then switch the
// heater off again. The heater is on ~200 ms out of every 10 s (2 %).
uint16_t readSgp40LowPower(uint16_t rhTicks, uint16_t tTicks, uint16_t& sraw) {
  uint16_t error = sgp40.measureRawSignal(rhTicks, tTicks, sraw);
  if (error) return error;
  delay(140);  // + 30 ms inside the command = 170 ms warm-up
  error = sgp40.measureRawSignal(rhTicks, tTicks, sraw);
  if (error) return error;
  return sgp40.turnHeaterOff();
}

void setup() {
  Serial.begin(115200);
  uint32_t start = millis();
  while (!Serial && millis() - start < 3000) delay(10);  // don't hang without USB

  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  sht40.begin(Wire, SHT40_I2C_ADDR_44);
  sgp40.begin(Wire);

  uint16_t testResult = 0;
  uint16_t error = sgp40.executeSelfTest(testResult);
  if (error) {
    printError("SGP40 self-test", error);
  } else {
    // 0xD400 = all tests passed (SGP40 datasheet)
    Serial.printf("# SGP40 self-test: %s\n", testResult == 0xD400 ? "OK" : "FAILED");
  }

  Serial.println("# VOC index is 0 for the first ~45 s while the sensor warms up.");
  Serial.println("seconds,temp_c,humidity_pct,sraw_voc,voc_index");
}

void loop() {
  uint32_t cycleStart = millis();

  float tempC = NAN, humidity = NAN;
  uint16_t rhTicks = DEFAULT_RH_TICKS, tTicks = DEFAULT_T_TICKS;
  int16_t shtError = sht40.measureHighPrecision(tempC, humidity);
  if (shtError) {
    printError("SHT40", shtError);
  } else {
    rhTicks = humidityToTicks(humidity);
    tTicks = temperatureToTicks(tempC);
  }

  uint16_t sraw = 0;
  uint16_t sgpError = readSgp40LowPower(rhTicks, tTicks, sraw);
  if (sgpError) {
    printError("SGP40", sgpError);
  } else {
    int32_t vocIndex = vocAlgorithm.process(sraw);
    Serial.printf("%lu,%.2f,%.2f,%u,%ld\n", millis() / 1000, tempC, humidity,
                  sraw, (long)vocIndex);
  }

  // Wait for the rest of the 10 s so samples stay evenly spaced — the
  // algorithm assumes they are. (Step 3 replaces this with deep sleep.)
  uint32_t elapsed = millis() - cycleStart;
  uint32_t period = (uint32_t)(SAMPLE_SECONDS * 1000);
  if (elapsed < period) delay(period - elapsed);
}
