/**
 * Basic SPI Example
 * - SPI + BMV080 basic readings (PM1 / PM2.5 / PM10)
 * - Uses the 7Semi_BMV080 wrapper which relies on the official Bosch BMV080 SDK
 * - Prints values to Serial when a fresh sample is available
 *
 * Required Bosch SDK files (typical)
 * - bmv080.h (and related Bosch headers)
 * - lib_bmv080.a
 * - lib_postProcessor.a
 *
 * Hardware connection (SPI)
 * - BMV080 VCC   -> 3.3V (recommended, check your module)
 * - BMV080 GND   -> GND
 * - BMV080 SCL   -> SPI SCK (clock) pin of your board
 * - BMV080 SDA   -> SPI MISO pin of your board
 * - BMV080 SDI   -> SPI MOSI pin of your board
 * - BMV080 CS    -> Any GPIO (chip select), define the same pin in code
 *
 * Notes
 * - Call getSensorData() frequently in loop() to receive new samples.
 * - If begin() fails, check wiring, power, and that CS pin in code matches wiring.
 */

#include <7Semi_BMV080.h>

static constexpr int CS_PIN   = 5;
static constexpr int SCK_PIN  = 18;
static constexpr int MISO_PIN = 19;
static constexpr int MOSI_PIN = 23;
static constexpr int clockHz = 1000000;

BMV080_7Semi bmv;
bmv080_output_t out;

/**
 * Setup for BMV080 over SPI.
 *
 * - Uses SPI (default SPI bus)
 * - Requires a valid CS pin
 * - Starts continuous measurement
 */
void setup()
{
  Serial.begin(115200);
  while (!Serial);

  /** 
   * Start sensor on SPI.
   *
   * - spi       : SPI object
   * - csPin     : your CS pin
   * - clockHz   : 1MHz default used by library
   * - sck/miso/mosi : keep -1 to use board defaults
   */
  if (!bmv.begin(SPI, CS_PIN, clockHz, SCK_PIN, MISO_PIN, MOSI_PIN))
  {
    Serial.println("BMV080 SPI begin failed. Check wiring / CS pin / power.");
    while (1);
  }

  /**
   * Start continuous measurement.
   *
   * - After this, you must call getSensorData() regularly in loop()
   */
  if (!bmv.startContinuous())
  {
    Serial.println("BMV080 startContinuous failed.");
    while (1) {}
  }

  Serial.println("BMV080 SPI running...");
}

void loop()
{
  if (bmv.process())
  {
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

