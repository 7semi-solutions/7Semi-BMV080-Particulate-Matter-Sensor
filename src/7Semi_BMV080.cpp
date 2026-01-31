
#include "7Semi_BMV080.h"

#ifndef ARDUINO_LOOP_STACK_SIZE
/**
 * Arduino loop task stack size.
 * - 32KB
 */
SET_LOOP_TASK_STACK_SIZE(32768);
#else 
#define ARDUINO_LOOP_STACK_SIZE 32768
#endif

/** 
 * Static Bosch context storage.
 * - Bosch API expects a flat, long-lived memory block for callbacks.
 * - Stores the active `BMV080_7Semi` instance pointer and a validity flag.
 * - `valid=false` prevents callbacks from touching freed/ended objects.
 */
BMV080_7Semi::BMV080_API BMV080_7Semi::BMV080{nullptr, false};

/**
 * Latest sensor output snapshot.
 * - Stored in static memory to avoid stack usage inside callbacks/ISRs.
 * - Updated by `dataReadyCB()` when Bosch driver reports fresh data.
 * - Read out using `getOutput()` or convenience getters (PM1/PM2.5/PM10).
 */
bmv080_output_t BMV080_7Semi::BMV080_DATA{};

/**
 * SPI register/address staging buffer.
 * - Holds MSB/LSB of the 16-bit register address for Bosch SPI transactions.
 * - Kept static to avoid repeated stack allocations.
 */
static uint8_t spiBuf[2];
/**
 * Initialize BMV080 using I2C transport.
 * - Configures Wire bus pins (when supported) and I2C clock rate.
 * - Probes the device address to confirm the sensor is present.
 * - Opens Bosch driver and performs a reset for a clean start.
 */
bool BMV080_7Semi::begin(TwoWire &wire, uint8_t i2cAddr, int sda, int scl, uint32_t i2cClockHz)
{
    bus = BUS::I2C;
    i2c = &wire;
    address = i2cAddr;

#if defined(ESP32)
    if (sda >= 0 && scl >= 0)
        i2c->begin(sda, scl);
    else
        i2c->begin();
#else
    (void)sda;
    (void)scl;
    i2c->begin();
#endif

    i2c->setClock(i2cClockHz);

    i2c->beginTransmission(address);
    if (i2c->endTransmission() != 0)
        return false;

    return initBosch();
}

/**
 * Initialize BMV080 using SPI transport.
 * - Configures CS pin and SPI settings (mode 0, MSB first).
 * - Optionally sets explicit SPI pins on supported platforms (ESP32).
 * - Opens Bosch driver and performs a reset for a clean start.
 */
bool BMV080_7Semi::begin(SPIClass &spiBus, int csPin, uint32_t spiClockHz, int sck, int miso, int mosi)
{
    bus = BUS::SPI;
    spi = &spiBus;
    cs_pin = csPin;

    if (cs_pin < 0)
        return false;

    spiSettings = SPISettings(spiClockHz, MSBFIRST, SPI_MODE0);

    pinMode(cs_pin, OUTPUT);
    digitalWrite(cs_pin, HIGH);

#if defined(ESP32)
    if (sck >= 0 && miso >= 0 && mosi >= 0)
        spi->begin(sck, miso, mosi, cs_pin);
    else
        spi->begin();
#else
    spi->begin();
#endif

    return initBosch();
}

/**
 * Shutdown and release the Bosch driver handle.
 * - Marks the callback context invalid so late callbacks do nothing.
 * - Closes the Bosch driver handle if it exists.
 * - Clears `data_ready` so stale samples are not reported as new.
 */
void BMV080_7Semi::end()
{
    BMV080.valid = false;

    if (BMV080_handler)
        bmv080_close(&BMV080_handler);

    BMV080_handler = nullptr;
    data_ready = false;
}

/**
 * Reset the sensor using the Bosch driver.
 * - Returns false if the driver handle is not open.
 * - Useful for recovering from unexpected sensor states.
 */
bool BMV080_7Semi::reset()
{
    if (!BMV080_handler)
        return false;

    return bmv080_reset(BMV080_handler) == E_BMV080_OK;
}

/**
 * Start continuous measurement mode.
 * - Bosch driver will deliver samples via `getData()`.
 * - Call `getData()` regularly to serve the Bosch interrupt handler.
 */
bool BMV080_7Semi::startContinuous()
{
    if (!BMV080_handler)
        return false;

    return bmv080_start_continuous_measurement(BMV080_handler) == E_BMV080_OK;
}


/**
 * Start duty-cycling measurement mode.
 * - Uses a tick callback supplied by the apiPtr (timing source).
 * - On failure, attempts a full recover (close + reopen + reset).
 */

bool BMV080_7Semi::startDutyCycling(bmv080_duty_cycling_mode_t mode, bmv080_callback_tick_t tickCb)
{
    if (!BMV080_handler)
        return false;

   return bmv080_start_duty_cycling_measurement(BMV080_handler, tickCb, mode) == E_BMV080_OK;
}

/**
 * Stop any active measurement mode.
 * - Returns false if the driver handle is not open.
 * - Stops Bosch measurement state; call `getSensorData()` only when measuring.
 */
bool BMV080_7Semi::stop()
{
    if (!BMV080_handler)
        return false;

    return bmv080_stop_measurement(BMV080_handler) == E_BMV080_OK;
}

/**
 * Serve the Bosch interrupt/measurement state machine and
 * fetch a fresh sample if available.
 *
 * - Must be called periodically in the main loop.
 * - On Bosch error, runs recover (close + reopen + reset).
 * - Copies the latest sample into `out` and clears the latch.
 *
 */
bool BMV080_7Semi::getSensorData(bmv080_output_t &out)
{
    if (!BMV080_handler || !BMV080.valid)
        return false;

    auto rc = bmv080_serve_interrupt(BMV080_handler, dataReadyCB, &BMV080);
    if (rc != E_BMV080_OK)
        return recover();

    if (!data_ready)
        return false;

    memcpy(&out, &BMV080_DATA, sizeof(bmv080_output_t));
    data_ready = false;
    return true;
}
/**
 * Read sensor data and update internal state.
 * - Must be called regularly in the main loop.
 * - Returns true only when a new sample is available.
 * - Clears the data_ready flag after reading the sample.
 */
bool BMV080_7Semi::process()
{
    if (!BMV080_handler || !BMV080.valid)
        return false;

    auto rc = bmv080_serve_interrupt(BMV080_handler, dataReadyCB, &BMV080);
    if (rc != E_BMV080_OK)
        return recover();

    if (!data_ready)
        return false;

    data_ready = false;   // mark that the new sample has been read
    return true;
}


/**
 * Simple read functions.
 * - Return a value from the latest `BMV080_DATA`.
 * - To read multiple values from the same sample, use `getSensorData()`.
 */

/**
 *  Get the elapsed measurement runtime.
 * return Time since the start of the measurement, in seconds.
 */
float BMV080_7Semi::runtimeSeconds()
{
    return BMV080_DATA.runtime_in_sec;
}

/**
 *  Get PM1 mass concentration.
 * return PM1 mass concentration in µg/m³.
 */
float BMV080_7Semi::pm1Mass()
{
    return BMV080_DATA.pm1_mass_concentration;
}

/**
 *  Get PM2.5 mass concentration.
 * return PM2.5 mass concentration in µg/m³.
 */
float BMV080_7Semi::pm2_5Mass()
{
    return BMV080_DATA.pm2_5_mass_concentration;
}

/**
 *  Get PM10 mass concentration.
 * return PM10 mass concentration in µg/m³.
 */
float BMV080_7Semi::pm10Mass()
{
    return BMV080_DATA.pm10_mass_concentration;
}

/**
 *  Get PM1 number concentration.
 * return PM1 number concentration in particles/cm³.
 */
float BMV080_7Semi::pm1Number()
{
    return BMV080_DATA.pm1_number_concentration;
}

/**
 *  Get PM2.5 number concentration.
 * return PM2.5 number concentration in particles/cm³.
 */
float BMV080_7Semi::pm2_5Number()
{
    return BMV080_DATA.pm2_5_number_concentration;
}

/**
 *  Get PM10 number concentration.
 * return PM10 number concentration in particles/cm³.
 */
float BMV080_7Semi::pm10Number()
{
    return BMV080_DATA.pm10_number_concentration;
}

/**
 *  Check whether the sensor is obstructed.
 * return true if the sensor is obstructed and the measurement is invalid.
 */
bool BMV080_7Semi::isObstructed()
{
    return BMV080_DATA.is_obstructed;
}

/**
 *  Check whether PM2.5 is outside the valid measurement range.
 * return true if PM2.5 is outside the range 0–1000 µg/m³.
 */
bool BMV080_7Semi::isOutsideMeasurementRange()
{
    return BMV080_DATA.is_outside_measurement_range;
}

/**
 * Open and initialize the Bosch driver.
 * - Creates a valid callback context pointing to this instance.
 * - Registers read/write/delay callbacks (transport is handled here).
 * - Performs a power-up wait and a Bosch reset.
 * - Returns true if the driver is open and reset completed successfully.
 */
bool BMV080_7Semi::initBosch()
{
    if (BMV080_handler)
        return true;

    BMV080 = {this, true};

    if (bmv080_open(&BMV080_handler,
                    &BMV080,
                    readCB,
                    writeCB,
                    delayCB) != E_BMV080_OK)
        return false;

    delay(300);
    return bmv080_reset(BMV080_handler) == E_BMV080_OK;
}

/**
 * Attempt to recover from a Bosch driver error.
 * - Fully closes the driver and marks context invalid.
 * - Small delay allows bus/sensor to settle.
 * - Reopens and resets the driver for a clean restart.
 */
bool BMV080_7Semi::recover()
{
    end();
    delay(100);
    return initBosch();
}

/**
 * Bosch delay callback.
 * - Bosch driver uses this to wait between operations.
 * - Maps directly to Arduino `delay()`.
 */
int8_t BMV080_7Semi::delayCB(uint32_t ms)
{
    delay(ms);
    return E_BMV080_OK;
}

/**
 * Bosch data-ready callback.
 * - Called by Bosch driver when a new output sample is available.
 * - Stores the full `bmv080_output_t` snapshot into static memory.
 * - Sets the instance `data_ready` latch for apiPtr polling.
 */
void BMV080_7Semi::dataReadyCB(bmv080_output_t out, void *apiPtr)
{
    auto *c = static_cast<BMV080_API *>(apiPtr);
    if (!c || !c->valid)
        return;

    BMV080_DATA = out;
    c->bmv->data_ready = true;
}

/**
 * Bosch read callback (I2C / SPI).
 * - Performs 16-bit register reads as required by the Bosch API.
 * - SPI sends reg MSB/LSB, then reads `len` 16-bit words.
 * - Returns Bosch status codes for HW read success/failure.
 */
int8_t BMV080_7Semi::readCB(bmv080_handle_t apiPtr,
                            uint16_t reg,
                            uint16_t *data,
                            uint16_t len)
{
    auto *c = static_cast<BMV080_API *>(apiPtr);
    if (!c || !c->valid)
        return E_BMV080_ERROR_HW_READ;

    auto *bmv = c->bmv;

    // -------- I2C --------
    if (bmv->bus == BUS::I2C)
    {
        reg <<= 1;
        bmv->i2c->beginTransmission(bmv->address);
        bmv->i2c->write(reg >> 8);
        bmv->i2c->write(reg & 0xFF);

        if (bmv->i2c->endTransmission(false) != 0)
            return E_BMV080_ERROR_HW_READ;

        if (bmv->i2c->requestFrom(bmv->address, (uint8_t)(len * 2)) != len * 2)
            return E_BMV080_ERROR_HW_READ;

        for (uint16_t i = 0; i < len; i++)
            data[i] = (bmv->i2c->read() << 8) | bmv->i2c->read();

        return E_BMV080_OK;
    }

    // -------- SPI --------
    bmv->spi->beginTransaction(bmv->spiSettings);
    digitalWrite(bmv->cs_pin, LOW);

    spiBuf[0] = reg >> 8;
    spiBuf[1] = reg & 0xFF;
    bmv->spi->transfer(spiBuf, 2);

    for (uint16_t i = 0; i < len; i++)
        data[i] = (bmv->spi->transfer(0) << 8) | bmv->spi->transfer(0);

    digitalWrite(bmv->cs_pin, HIGH);
    bmv->spi->endTransaction();
    return E_BMV080_OK;
}

/**
 * Bosch write callback (I2C / SPI).
 * - Performs 16-bit register writes as required by the Bosch API.
 * - SPI writes the 16-bit register, then writes `len` 16-bit words.
 * - Returns Bosch status codes for HW write success/failure.
 */
int8_t BMV080_7Semi::writeCB(bmv080_handle_t apiPtr,
                             uint16_t reg,
                             const uint16_t *data,
                             uint16_t len)
{
    auto *c = static_cast<BMV080_API *>(apiPtr);
    if (!c || !c->valid)
        return E_BMV080_ERROR_HW_WRITE;

    auto *bmv = c->bmv;

    if (bmv->bus == BUS::I2C)
    {
        reg <<= 1;
        bmv->i2c->beginTransmission(bmv->address);
        bmv->i2c->write(reg >> 8);
        bmv->i2c->write(reg & 0xFF);

        for (uint16_t i = 0; i < len; i++)
        {
            bmv->i2c->write(data[i] >> 8);
            bmv->i2c->write(data[i] & 0xFF);
        }

        return bmv->i2c->endTransmission() == 0
                   ? E_BMV080_OK
                   : E_BMV080_ERROR_HW_WRITE;
    }

    bmv->spi->beginTransaction(bmv->spiSettings);
    digitalWrite(bmv->cs_pin, LOW);

    bmv->spi->transfer16(reg);
    for (uint16_t i = 0; i < len; i++)
        bmv->spi->transfer16(data[i]);

    digitalWrite(bmv->cs_pin, HIGH);
    bmv->spi->endTransaction();
    return E_BMV080_OK;
}

/**
 *  Set a BMV080 driver parameter by key.
 * - key   Name of the parameter (string).
 * - value Pointer to the value to set.
 * - return Status code returned by the driver.
 */
bmv080_status_code_t BMV080_7Semi::setParameter(const char* key, const void* value)
{
    if (BMV080_handler == nullptr)
        return E_BMV080_ERROR_PRECONDITION_UNSATISFIED;

    return bmv080_set_parameter(BMV080_handler, key, value);
}

/**
 *  Get a BMV080 driver parameter by key.
 * - key   Name of the parameter (string).
 * - value Pointer to the buffer where the result is stored.
 * - return Status code returned by the driver.
 */
bmv080_status_code_t BMV080_7Semi::getParameter(const char* key, void* value)
{
    if (BMV080_handler == nullptr)
        return E_BMV080_ERROR_PRECONDITION_UNSATISFIED;

    return bmv080_get_parameter(BMV080_handler, key, value);
}

/**
 *  Enable or disable error logging.
 * - enable True to enable, false to disable.
 * - return True if the parameter was set successfully.
 */
bool BMV080_7Semi::setErrorLogging(bool enable)
{
    return setParameter("error_logging", &enable) == E_BMV080_OK;
}

/**
 *  Read whether error logging is enabled.
 * - enable Output reference that receives the state.
 * - return True if the parameter was read successfully.
 */
bool BMV080_7Semi::getErrorLogging(bool& enable)
{
    enable = false;
    return getParameter("error_logging", &enable) == E_BMV080_OK;
}

/**
 *  Enable or disable meta-data logging.
 * - enable True to enable, false to disable.
 * - return True if the parameter was set successfully.
 */
bool BMV080_7Semi::setMetaDataLogging(bool enable)
{
    return setParameter("meta_data_logging", &enable) == E_BMV080_OK;
}

/**
 *  Read whether meta-data logging is enabled.
 * - enable Output reference that receives the state.
 * - return True if the parameter was read successfully.
 */
bool BMV080_7Semi::getMetaDataLogging(bool& enable)
{
    enable = false;
    return getParameter("meta_data_logging", &enable) == E_BMV080_OK;
}

/**
 *  Set the output path for log files.
 * - path Null-terminated string path.
 * - return True if the parameter was set successfully.
 */
bool BMV080_7Semi::setPath(const char* path)
{
    return setParameter("path", &path) == E_BMV080_OK;
}

/**
 *  Get the current log file path.
 * - path     Output buffer for the path.
 * - pathLen  Length of the output buffer.
 * - return True if the path was read successfully.
 */
bool BMV080_7Semi::getPath(char* path, size_t pathLen)
{
    if (path == nullptr || pathLen == 0)
        return false;

    memset(path, 0, pathLen);

    /** Bosch expects a char* to a buffer pointer */
    char* p = path;
    return  bmv080_get_parameter(BMV080_handler, "path", &p) == E_BMV080_OK;
} 

/**
 *  Enable or disable PM logging.
 * - enable True to enable, false to disable.
 * - return True if the parameter was set successfully.
 */
bool BMV080_7Semi::setPmLogging(bool enable)
{
    return setParameter("pm_logging", &enable) == E_BMV080_OK;
}

/**
 *  Read whether PM logging is enabled.
 * - enable Output reference that receives the state.
 * - return True if the parameter was read successfully.
 */
bool BMV080_7Semi::getPmLogging(bool& enable)
{
    enable = false;
    return getParameter("pm_logging", &enable) == E_BMV080_OK;
}

/**
 *  Set the integration time for measurement.
 * - seconds Integration time in seconds.
 * - return True if the parameter was set successfully.
 */
bool BMV080_7Semi::setIntegrationTime(float seconds)
{
    return setParameter("integration_time", &seconds) == E_BMV080_OK;
}

/**
 *  Get the current integration time.
 * - seconds Output reference that receives the value.
 * - return True if the parameter was read successfully.
 */
bool BMV080_7Semi::getIntegrationTime(float& seconds)
{
    seconds = 0.0f;
    return getParameter("integration_time", &seconds) == E_BMV080_OK;
}

/**
 *  Set duty cycling period.
 * - periodSeconds Period in seconds.
 * - return True if the parameter was set successfully.
 */
bool BMV080_7Semi::setDutyCyclingPeriod(uint16_t periodSeconds)
{
    return setParameter("duty_cycling_period", &periodSeconds) == E_BMV080_OK;
}

/**
 *  Get the duty cycling period.
 * - periodSeconds Output reference that receives the value.
 * - return True if the parameter was read successfully.
 */
bool BMV080_7Semi::getDutyCyclingPeriod(uint16_t& periodSeconds)
{
    periodSeconds = 0;
    return getParameter("duty_cycling_period", &periodSeconds) == E_BMV080_OK;
}

/**
 *  Enable or disable obstruction detection.
 * - enable True to enable, false to disable.
 * - return True if the parameter was set successfully.
 */
bool BMV080_7Semi::setObstructionDetection(bool enable)
{
    return setParameter("do_obstruction_detection", &enable) == E_BMV080_OK;
}

/**
 *  Read whether obstruction detection is enabled.
 * - enable Output reference that receives the state.
 * - return True if the parameter was read successfully.
 */
bool BMV080_7Semi::getObstructionDetection(bool& enable)
{
    enable = false;
    return getParameter("do_obstruction_detection", &enable) == E_BMV080_OK;
}

/**
 *  Enable or disable vibration filtering.
 * - enable True to enable, false to disable.
 * - return True if the parameter was set successfully.
 */
bool BMV080_7Semi::setVibrationFiltering(bool enable)
{
    return setParameter("do_vibration_filtering", &enable) == E_BMV080_OK;
}

/**
 *  Read whether vibration filtering is enabled.
 * - enable Output reference that receives the state.
 * - return True if the parameter was read successfully.
 */
bool BMV080_7Semi::getVibrationFiltering(bool& enable)
{
    enable = false;
    return getParameter("do_vibration_filtering", &enable) == E_BMV080_OK;
}

/**
 *  Set the measurement algorithm.
 * - alg Algorithm selection enum.
 * - return True if the parameter was set successfully.
 */
bool BMV080_7Semi::setMeasurementAlgorithm(bmv080_measurement_algorithm_t alg)
{
    return setParameter("measurement_algorithm", &alg) == E_BMV080_OK;
}

/**
 *  Get the measurement algorithm.
 * - alg Output reference that receives the algorithm.
 * - return True if the parameter was read successfully.
 */
bool BMV080_7Semi::getMeasurementAlgorithm(bmv080_measurement_algorithm_t& alg)
{
    alg = E_BMV080_MEASUREMENT_ALGORITHM_BALANCED;
    return getParameter("measurement_algorithm", &alg) == E_BMV080_OK;
}


/**
 * Read the sensor ID string from Bosch driver.
 * - Returns false on failure.
 */
bool BMV080_7Semi::getSensorId(char *id, size_t idLen)
{
    if (!BMV080_handler || !id || idLen == 0)
        return false;

    static char tmp[13] = {0}; // Bosch-required size

    BMV080_DATAStatus = bmv080_get_sensor_id(BMV080_handler, tmp);
    if (BMV080_DATAStatus != E_BMV080_OK)
        return false;

    strncpy(id, tmp, idLen - 1);
    id[idLen - 1] = '\0';

    return true;
}

/**
 * Read sensor ID as an Arduino String.
 * - Returns empty string on failure.
 */
String BMV080_7Semi::getSensorIdString()
{
    char id[13] = {0};
    if (!getSensorId(id, sizeof(id)))
        return String("");

    return String(id);
}

/**
 * Read Bosch driver version information.
 * - Returns semantic version (major/minor/patch) plus a git hash and commits-ahead.
 */
bool BMV080_7Semi::getDriverVersion(
    uint16_t &major,
    uint16_t &minor,
    uint16_t &patch,
    char *gitHash,
    size_t gitHashLen,
    int32_t &commitsAhead)
{
    if (!gitHash || gitHashLen == 0)
        return false;

    static char tmp[12] = {0};

    BMV080_DATAStatus = bmv080_get_driver_version(
        &major,
        &minor,
        &patch,
        tmp,
        &commitsAhead);

    if (BMV080_DATAStatus != E_BMV080_OK)
        return false;

    strncpy(gitHash, tmp, gitHashLen - 1);
    gitHash[gitHashLen - 1] = '\0';

    return true;
}

/**
 * Print driver version in a human-readable format.
 * - Prints: "BMV080 Driver vM.m.p"
 * - Useful for debugging driver/library mismatches in the field.
 */
void BMV080_7Semi::printDriverVersion(Stream &s)
{
    uint16_t major = 0, minor = 0, patch = 0;
    int32_t commits = 0;
    char git[16] = {0};

    if (!getDriverVersion(major, minor, patch, git, sizeof(git), commits))
    {
        s.println(F("BMV080: Failed to read driver version"));
        return;
    }

    s.print(F("BMV080 Driver v"));
    s.print(major);
    s.print('.');
    s.print(minor);
    s.print('.');
    s.print(patch);
    s.print(F(" ("));
    s.print(git);
    s.print(F(", +"));
    s.print(commits);
    s.println(F(")"));
}
