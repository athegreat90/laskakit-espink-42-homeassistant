#pragma once

/**
 * Hardware Pin Configuration for LaskaKit ESPink-4.2
 *
 * Confirmed target architecture: ESP32-S3-N16R8 (16 MB Flash, 8 MB PSRAM)
 * Display panel: Good Display GDEM042F52 (400x300, 4-colour, JD79668 controller)
 *
 * IMPORTANT:
 * - Legacy LaskaKit ESPink v2.x (classic ESP32) used different pins
 *   (MOSI=23, SCK=18, CS=5, DC=17, RST=16, BUSY=4). Those pins are INVALID on ESP32-S3.
 * - Candidate v3.0 / v3.1 mappings below MUST be confirmed against the physical PCB
 *   using firmware/VerifyHardware before flashing production firmware.
 */

#ifndef BOARD_PROFILE_ESPINK42_V31
#define BOARD_PROFILE_ESPINK42_V31 1
#endif

#if BOARD_PROFILE_ESPINK42_V31

#define BOARD_PROFILE_NAME "ESPink-4.2-v3.1-candidate"

// --- ePaper SPI Bus (JD79668 / GDEM042F52) ---
// Verified against LaskaKit ESPink-4.2 v3.0/v3.1 documentation
#define PIN_EPD_MOSI 11
#define PIN_EPD_SCK  12
#define PIN_EPD_CS   10
#define PIN_EPD_DC   48
#define PIN_EPD_RST  45
#define PIN_EPD_BUSY 38

// --- Switched Peripheral Power Rail ---
// Active HIGH: powers ePaper display and I2C/uSup bus.
// Pull LOW before deep sleep ONLY after display power-off and pin isolation.
#define PIN_PERIPHERAL_POWER 47
#define PERIPHERAL_POWER_ACTIVE_HIGH 1

// --- I2C Bus (uSup / SHT40) ---
// Note: Verify whether SHT40 (0x44 or 0x45) is onboard or uSup-attached via VerifyHardware.
#define PIN_I2C_SDA 42
#define PIN_I2C_SCL 2
#define SHT40_I2C_ADDR_PRIMARY   0x44
#define SHT40_I2C_ADDR_SECONDARY 0x45

// --- Battery Voltage Divider ADC (PROVISIONAL) ---
// Candidate v3.1 mapping: GPIO9 with nominal divider ratio 1.769388.
// Note: Verify via VerifyHardware that MAX17048 (0x36) is not used instead on this PCB revision.
#define PIN_BATTERY_ADC 9
#define BATTERY_DIVIDER_RATIO_DEFAULT 1.769388f

// --- User Buttons (Non-RTC GPIOs on ESP32-S3) ---
// Electrical limitation: GPIO39-41 are NOT RTC GPIOs and CANNOT wake ESP32-S3 from deep sleep.
#define PIN_BTN_UP   39
#define PIN_BTN_PUSH 40
#define PIN_BTN_DOWN 41

// --- Optional External RTC-Capable Wake Button ---
// ESP32-S3 RTC GPIOs are GPIO0..GPIO21 only. Keep -1 (disabled) unless physically wired.
#define PIN_EXT_WAKE_BUTTON -1

// --- Charging Status Detection ---
// No verified charger STAT/VBUS pin on schematic; keep -1 so charging reports "unknown".
#define PIN_CHARGER_STAT -1

#else
#error "Unsupported or unspecified BOARD_PROFILE. Define BOARD_PROFILE_ESPINK42_V31=1."
#endif
