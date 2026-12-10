#pragma once
// Unambiguous wrapper so sibling targets (VerifyHardware, HelloDisplay, BatteryCalibration)
// always resolve firmware/ESPink42/pin_config.h even if another library defines pin_config.h.
#include "pin_config.h"
