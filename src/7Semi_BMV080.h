/**
 * 7Semi BMV080 Arduino Library
 *
 * Description:
 * This library provides an Arduino-friendly wrapper around the official
 * Bosch Sensortec BMV080 sensor API.
 *
 * Important Notice:
 * - This library does NOT include any Bosch Sensortec source code.
 * - The official Bosch BMV080 API must be obtained separately from
 *   Bosch Sensortec by the end apiPtr.
 * - Use of the Bosch BMV080 API is subject to Bosch Sensortec’s own
 *   licensing terms and conditions.
 *
 * Licensing:
 * - This Arduino wrapper is independently developed and distributed.
 * - No Bosch Sensortec proprietary or confidential code is redistributed.
 * - Bosch Sensortec is not affiliated with, nor responsible for, this library.
 *
 * Usage:
 * 1. Obtain the official BMV080 API directly from Bosch Sensortec.
 * 2. Place the Bosch API headers and sources where your Arduino build
 *    system can locate them.
 * 3. Include this wrapper library in your project.
 * 4. Call begin(), then startContinuous() or startDutyCycling().
 * 5. Call getSensorData() regularly in your main loop.
 * 6. Call read function to get PM values and status.
 *
 * Disclaimer:
 * This library is provided "as is" without warranty of any kind.
 * The apiPtr is responsible for ensuring compliance with all applicable
 * licenses, laws, and safety requirements.
 */


#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
/**
 * Include Bosch BMV080 API headers.
 * - These must be available in your Arduino build environment.
 * - Obtain the official Bosch BMV080 API from Bosch Sensortec.
 * - This wrapper does not include any Bosch source code.
 * - Copy api file from Bosch BMV080 API package into your library/7Semi_BMV080/src/<arcitecture> folder
 * - Refer ReadMe.md for details on obtaining Bosch BMV080 API and how to set up the build environment.
 */
#include "bmv080.h"
#include "bmv080_defs.h"


class BMV080_7Semi
{
public:
    /**
     * Initialize BMV080 using I2C transport.
     * - Uses the provided `TwoWire` instance (default: Wire).
     * - Optional SDA/SCL pin selection is supported on some platforms (e.g. ESP32).
     * - Probes the device address before opening the Bosch driver.
     * - Call `startContinuous()` or `startDutyCycling()` after this succeeds.
     */
    bool begin(TwoWire &wire = Wire,
               uint8_t address = 0x54,
               int sda = -1,
               int scl = -1,
               uint32_t clockHz = 400000);

    /**
     * Initialize BMV080 using SPI transport.
     * - Uses the provided `SPIClass` instance (default: SPI).
     * - Requires a valid chip-select pin.
     * - Optional SCK/MISO/MOSI pin selection is supported on some platforms (e.g. ESP32).
     * - Call `startContinuous()` or `startDutyCycling()` after this succeeds.
     */
    bool begin(SPIClass &spi = SPI,
               int csPin = SS,
               uint32_t clockHz = 1000000,
               int sck = -1,
               int miso = -1,
               int mosi = -1);

    /**
     * Close the Bosch driver and invalidate callbacks.
     * - Ensures late callbacks do not touch a freed object.
     */
    void end();

    /**
     * Reset the sensor through the Bosch driver.
     * - Returns false if the driver is not open.

     */
    bool reset();

    /**
     * Start continuous measurement mode.
     * - Bosch driver will generate samples continuously.
     * - Call `process()` frequently to allow the driver to advance and deliver samples.
     */
    bool startContinuous();

    /**
     * Start duty-cycling measurement mode.
     * - `mode` selects the Bosch duty cycle profile.
     * - `tickCb` provides timebase ticks; default maps to `millis`.
     * - Call `process()` frequently to serve the Bosch driver.
     */
    bool startDutyCycling(bmv080_duty_cycling_mode_t mode = E_BMV080_DUTY_CYCLING_MODE_0,
                          bmv080_callback_tick_t tickCb = (bmv080_callback_tick_t)millis);

    /**
     * Stop measurements.
     * - Stops the Bosch measurement state machine.
     * - Returns false if the driver is not open.
     */
    bool stop();

    /**
     * Service the sensor state machine and copy the latest output snapshot.
     * - Must be called periodically in the main loop.
     * - Returns false if no new data is available.
     */
    bool getSensorData(bmv080_output_t &out);

    /**
     * Read sensor data and update internal state.
     * - Must be called regularly in the main loop.
     * - Returns true only when a new sample is available.
     * - Clears the data_ready flag after reading the sample.
     */
    bool process();

    /**
     *  Get the elapsed runtime of the current measurement.
     * - return Time since measurement start, in seconds.
     */
    float runtimeSeconds();
    
    /**
     *  Get PM1 mass concentration.
     * - return PM1 mass concentration in µg/m³.
     */
    float pm1Mass();
    

    /**
     *  Get PM2.5 mass concentration.
     * - return PM2.5 mass concentration in µg/m³.
     */
     float pm2_5Mass();

    /**
     *  Get PM10 mass concentration.
     * - return PM10 mass concentration in µg/m³.
     */
    float pm10Mass();

    /**
     *  Get PM1 number concentration.
     * - return PM1 number concentration in particles/cm³.
     */
    float pm1Number();

    /**
     *  Get PM2.5 number concentration.
     * - return PM2.5 number concentration in particles/cm³.
     */
    float pm2_5Number();

    /**
     *  Get PM10 number concentration.
     * - return PM10 number concentration in particles/cm³.
     */
    float pm10Number();

    /**
     *  Check whether the sensor is obstructed.
     * - return true if the sensor is obstructed and the measurement is invalid.
     */
    bool isObstructed();

    /**
     *  Check whethersensor is outside the valid measurement range.
     * - return true if sensor is outside the range 0–1000 µg/m³.
     */
    bool isOutsideMeasurementRange();


    /**
     * Read the sensor ID into a apiPtr buffer.
     * - Returns false on driver error or invalid arguments.
     */
    bool getSensorId(char *id, size_t idLen);

    /**
     * Read the sensor ID as an Arduino String.
     * - Returns empty string on failure.
     */
    String getSensorIdString();

    /**
     * Read Bosch driver version information.
     * - Returns major/minor/patch and a git hash string plus commits-ahead.
     */
    bool getDriverVersion(uint16_t &major, uint16_t &minor, uint16_t &patch,
                          char *gitHash, size_t gitHashLen, int32_t &commitsAhead);

    /**
     * Print the driver version to a Stream.
     * - Default output is `Serial`.
     * - Useful for field debugging and confirming driver/library alignment.
     */
    void printDriverVersion(Stream &s = Serial);

    /**
     * Set a Bosch driver parameter by key.
     * - `key` and `value` are forwarded to the Bosch API unchanged.
     * - Returns the Bosch status code for success/failure.
     */
    bmv080_status_code_t setParameter(const char *key, const void *value);

    /**
     * Get a Bosch driver parameter by key.
     * - `key` and `value` are forwarded to the Bosch API unchanged.
     * - Returns the Bosch status code for success/failure.
     */
    bmv080_status_code_t getParameter(const char *key, void *value);

    /**
     * Enable/disable Bosch error logging.
     * - Returns true when the Bosch API reports success.
     */
    bool setErrorLogging(bool enable);

    /**
     * Read Bosch error logging state.
     * - Returns true when the Bosch API reports success.
     */
    bool getErrorLogging(bool &enable);

    /**
     * Enable/disable Bosch metadata logging.
     * - Returns true when the Bosch API reports success.
     */
    bool setMetaDataLogging(bool enable);

    /**
     * Read Bosch metadata logging state.
     * - Returns true when the Bosch API reports success.
     */
    bool getMetaDataLogging(bool &enable);

    /**
     * Set Bosch path parameter.
     * - Intended for Bosch logging/output configuration.
     * - Returns true when the Bosch API reports success.
     */
    bool setPath(const char *path);

    /**
     * Read Bosch path parameter into a apiPtr buffer.
     * - Writes up to `pathLen-1` characters and always null-terminates.
     * - Returns true when the Bosch API reports success.
     */
    bool getPath(char *path, size_t pathLen);

    /**
     * Enable/disable Bosch PM logging.
     * - Returns true when the Bosch API reports success.
     */
    bool setPmLogging(bool enable);

    /**
     * Read Bosch PM logging state.
     * - Returns true when the Bosch API reports success.
     */
    bool getPmLogging(bool &enable);

    /**
     *  Set the integration time for measurement.
     * - seconds Integration time in seconds.
     * - return True if the parameter was set successfully.
     */
    bool setIntegrationTime(float seconds);

    /**
     * Read integration time from Bosch driver.
     * - Returns true when the Bosch API reports success.
     */
    bool getIntegrationTime(float &seconds);

    /**
     * Set the duty cycling period (seconds).
     * - Returns true when the Bosch API reports success.
     */
    bool setDutyCyclingPeriod(uint16_t periodSeconds);

    /**
     * Read duty cycling period (seconds).
     * - Returns true when the Bosch API reports success.
     */
    bool getDutyCyclingPeriod(uint16_t &periodSeconds);

    /**
     *  Enable or disable obstruction detection.
     * - enable True to enable, false to disable.
     * - return True if the parameter was set successfully.
     */
    bool setObstructionDetection(bool enable);

    /**
     * Read obstruction detection enable state.
     * - Returns true when the Bosch API reports success.
     */
    bool getObstructionDetection(bool &enable);

    /**
     *  Enable or disable vibration filtering.
     * - enable True to enable, false to disable.
     * - return True if the parameter was set successfully.
     */
    bool setVibrationFiltering(bool enable);

    /**
     * Read vibration filtering enable state.
     * - Returns true when the Bosch API reports success.
     */
    bool getVibrationFiltering(bool &enable);

    /**
     *  Set the measurement algorithm.
     *
     * - alg Measurement algorithm selection enum.
     *  Possible values:
     *  - E_BMV080_MEASUREMENT_ALGORITHM_FAST_RESPONSE 
     *  - E_BMV080_MEASUREMENT_ALGORITHM_BALANCED    
     *  - E_BMV080_MEASUREMENT_ALGORITHM_HIGH_PRECISION
     *
     * - return True if the parameter was set successfully.
     */
    bool setMeasurementAlgorithm(bmv080_measurement_algorithm_t alg);

    /**
     *  Read the active measurement algorithm.
     * - alg Output reference that receives the algorithm value.
     * - True if the Bosch API reports success.
     *
     * algorithm option values:
     * - E_BMV080_MEASUREMENT_ALGORITHM_FAST_RESPONSE 
     * - E_BMV080_MEASUREMENT_ALGORITHM_BALANCED   
     * - E_BMV080_MEASUREMENT_ALGORITHM_HIGH_PRECISION 
     */
    bool getMeasurementAlgorithm(bmv080_measurement_algorithm_t &alg);

private:
    // ---------- state ----------

    /**
     * Internal wrapper state.
     * - OFF: driver not open / not initialized
     * - POWERUP_WAIT: reserved for startup sequencing (if used)
     * - READY: initialized and ready to start measurement
     * - MEASURING: actively measuring (continuous or duty cycling)
     */
    enum class STATE
    {
        OFF,
        POWERUP_WAIT,
        READY,
        MEASURING
    };

    /** 
     * Current wrapper state.
     * - Used to gate measurement/process logic.
     * - Not all states are required in the current minimal flow.
     */
    STATE state = STATE::OFF;

    /**
     * Power-up timestamp (ms).
     * - Used by recovery/startup flows that require a settling time.
     */
    uint32_t power_up = 0;

    // ---------- i2c ----------

    /**
     * I2C device address.
     * - Default here is a placeholder; real default is supplied by `begin()`.
     * - Updated when `begin(I2C...)` is called.
     */
    uint8_t address = 0x57;

    // ---------- bus ----------

    /**
     * Active transport selection.
     * - Determines which path is used in read/write callbacks.
     */
    enum class BUS
    {
        I2C,
        SPI
    };

    /** Active transport (default: I2C). */
    BUS bus = BUS::I2C;

    /**
     * Transport instances and SPI wiring.
     * - `i2c` / `spi` are set by `begin()`.
     * - `cs_pin` is required for SPI transactions.
     */
    TwoWire *i2c = nullptr;
    SPIClass *spi = nullptr;
    int cs_pin = -1;

    /**
     * SPI transaction settings.
     * - Captures clock, bit order, and mode configured in `begin(SPI...)`.
     * - Used by read/write callbacks to keep transactions consistent.
     */
    SPISettings spiSettings;

    // ---------- output ----------

    /**
     * New data latch.
     * - Set true by `dataReadyCB()` when a fresh sample arrives.
     * - Cleared by `getOutput()` and by convenience getters.
     */
    uint8_t data_ready = false;

    /**
     * Last output snapshot.
     * - Stored in static memory to avoid stack usage and keep ISR-safe access.
     * - Updated by `dataReadyCB()` when Bosch driver reports new output.
     */
    static bmv080_output_t BMV080_DATA;

    /**
     * Bosch callback context.
     * - Bosch callbacks carry a flat pointer; this wraps the instance safely.
     * - `valid=false` prevents callbacks from touching freed/ended objects.
     */
    struct BMV080_API
    {
        BMV080_7Semi *bmv;
        bool valid;
    };

    /** Static, long-lived Bosch context storage used by callbacks. */
    static BMV080_API BMV080 ;

    // ---------- Bosch handle ----------

    /**
     * Bosch driver handle.
     * - Created by `bmv080_open()` and closed by `bmv080_close()`.
     * - Must be valid for any driver calls (start/stop/reset/params).
     */
    bmv080_handle_t BMV080_handler = nullptr;

    /**
     * Last Bosch status code captured by the wrapper.
     * - Updated by operations that call into Bosch API.
     * - Exposed via `lastStatus()` for debugging.
     */
    bmv080_status_code_t BMV080_DATAStatus = E_BMV080_OK;

    // ---------- internal helpers ----------

    /**
     * Open and initialize the Bosch driver.
     * - Registers read/write/delay callbacks.
     * - Initializes the static context to point at this instance.
     * - Performs required startup delay and reset.
     */
    bool initBosch();

    /**
     * Recovery path for Bosch errors.
     * - Typically closes the driver, waits briefly, and reopens/resets.
     * - Returns true when the driver is back to a usable state.
     */
    bool recover();

    // ---------- callbacks ----------

    /**
     * Bosch read callback (I2C/SPI).
     * - Must match Bosch signature exactly.
     * - Handles bus selection and converts reads into 16-bit words.
     */
    static int8_t readCB(bmv080_handle_t apiPtr, uint16_t reg, uint16_t *data, uint16_t len);

    /**
     * Bosch write callback (I2C/SPI).
     * - Must match Bosch signature exactly.
     * - Handles bus selection and converts writes into 16-bit words.
     */
    static int8_t writeCB(bmv080_handle_t apiPtr, uint16_t reg, const uint16_t *data, uint16_t len);

    /**
     * Bosch delay callback.
     * - Used by the Bosch driver for timing between operations.
     */
    static int8_t delayCB(uint32_t ms);

    /**
     * Bosch output-ready callback.
     * - Called when the Bosch driver has produced a fresh sample.
     * - Latches output into static storage and sets `data_ready`.
     */
    static void dataReadyCB(bmv080_output_t output, void *apiPtr);

    /**
     * Optional instance handler for output processing.
     * - Can be used to filter/validate output before latching.
     * - Not required when `dataReadyCB()` directly stores output.
     */
    void handleData(bmv080_output_t output);
};
