#include "Sht40Sensor.h"
#include <Arduino.h>
#include <Wire.h>
#include <SensirionI2cSht4x.h>
#include <math.h>
#include "../../espink_pins.h"

namespace {

bool probeAddress(uint8_t addr) {
    Wire.beginTransmission(addr);
    return Wire.endTransmission() == 0;
}

float clampHumidity(float h) {
    if (h < 0.0f) return 0.0f;
    if (h > 100.0f) return 100.0f;
    return h;
}

}  // namespace

EnvReading Sht40Sensor::measureOnce(float tempOffsetC,
                                    float humOffsetPct,
                                    int64_t nowUtcSec,
                                    bool managePeripheralPower) {
    EnvReading out{0.0f, 0.0f, false, -1, 0, nowUtcSec};

    if (managePeripheralPower) {
        pinMode(PIN_PERIPHERAL_POWER, OUTPUT);
        digitalWrite(PIN_PERIPHERAL_POWER, PERIPHERAL_POWER_ACTIVE_HIGH ? HIGH : LOW);
        delay(10);
    }

    Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
    delay(2);

    uint8_t addr = 0;
    if (probeAddress(SHT40_I2C_ADDR_PRIMARY)) {
        addr = SHT40_I2C_ADDR_PRIMARY;
    } else if (probeAddress(SHT40_I2C_ADDR_SECONDARY)) {
        addr = SHT40_I2C_ADDR_SECONDARY;
    }

    if (addr == 0) {
        Wire.end();
        if (managePeripheralPower) {
            digitalWrite(PIN_PERIPHERAL_POWER, PERIPHERAL_POWER_ACTIVE_HIGH ? LOW : HIGH);
        }
        return out;
    }

    SensirionI2cSht4x sht4x;
    sht4x.begin(Wire, addr);

    float rawTemp = 0.0f;
    float rawHum = 0.0f;
    // measureHighPrecision uses single-shot high repeatability with heater OFF and CRC-8 check.
    const int16_t err = sht4x.measureHighPrecision(rawTemp, rawHum);

    Wire.end();
    if (managePeripheralPower) {
        digitalWrite(PIN_PERIPHERAL_POWER, PERIPHERAL_POWER_ACTIVE_HIGH ? LOW : HIGH);
    }

    out.i2cAddress = addr;
    out.errorCode = err;
    if (err == 0 && !isnan(rawTemp) && !isnan(rawHum)) {
        out.temperatureC = rawTemp + tempOffsetC;
        out.humidityPct = clampHumidity(rawHum + humOffsetPct);
        out.valid = true;
    }
    return out;
}
