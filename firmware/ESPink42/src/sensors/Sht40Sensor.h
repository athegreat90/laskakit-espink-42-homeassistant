#pragma once

#include <stdint.h>

struct EnvReading {
    float temperatureC;
    float humidityPct;
    bool valid;
    int16_t errorCode;
    uint8_t i2cAddress;
    int64_t timestampUtcSec;
};

class Sht40Sensor {
public:
    /**
     * Powers on GPIO47 only if requested, probes 0x44/0x45, performs a single-shot
     * high-precision measurement (heater OFF, hardware CRC checked by Sensirion library),
     * applies calibration offsets, and returns the reading without fabricating fallback values.
     */
    static EnvReading measureOnce(float tempOffsetC,
                                  float humOffsetPct,
                                  int64_t nowUtcSec,
                                  bool managePeripheralPower = false);
};
