/**
 * Basic I2C Example
 * - Custom I2C pins + BMV080 basic readings (PM1 / PM2.5 / PM10)
 * - Uses the 7Semi_BMV080 wrapper which relies on the official Bosch BMV080 SDK
 * - Prints values to Serial when a fresh sample is available
 *
 * Required Bosch SDK files (typical)
 * - bmv080.h (and related Bosch headers)
 * - lib_bmv080.a
 * - lib_postProcessor.a
 *
 * Hardware connection (I2C)
 * - BMV080 VCC   -> 3.3V (recommended, check your module)
 * - BMV080 GND   -> GND
 * - BMV080 SDA   -> SDA pin of your board (or custom SDA below)
 * - BMV080 SCL   -> SCL pin of your board (or custom SCL below)
 *
 * Notes
 * - Call getSensorData() frequently in loop() to receive new samples.
 * - If begin() fails, check wiring, power, and the correct I2C pins for your board.
 */


#include <7Semi_BMV080.h>

BMV080_7Semi bmv;

/**
 * I2C settings (ESP32 example)
 * - SDA and SCL pins are optional (set to -1 to use default pins)
 */
static constexpr int I2C_SDA_PIN = 21;
static constexpr int I2C_SCL_PIN = 22;
static constexpr uint32_t I2C_FREQ = 400000;

void setup() {
  Serial.begin(115200);
  while (!Serial)
    ;

  // Initialize sensor over I2C
  // Possible I2C addresses (depending on sensor board):
  // 0x54, 0x55, 0x56, 0x57
  if (!bmv.begin(Wire, 0x57, I2C_SDA_PIN, I2C_SCL_PIN, I2C_FREQ)) {
    Serial.println("BMV080 I2C begin failed. Check wiring and address.");
    while (1)
      ;
  }

  // Start continuous measurement
  if (!bmv.startContinuous()) {
    Serial.println("BMV080 startContinuous failed.");
    while (1)
      ;
  }

  Serial.println("BMV080 I2C running...");
}

void loop() {
  // Read data when ready
  if (bmv.process()) {
    Serial.print("PM1: ");
    Serial.print(bmv.pm1Mass(), 2);

    Serial.print(" PM2.5: ");
    Serial.print(bmv.pm2_5Mass(), 2);

    Serial.print(" PM10: ");
    Serial.print(bmv.pm10Mass(), 2);

    if (bmv.isObstructed())
      Serial.print("  [OBSTRUCTED]");

    if (bmv.isOutsideMeasurementRange())
      Serial.print("  [OUT_OF_RANGE]");

    Serial.println();
  }

  delay(50);
}
