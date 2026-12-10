# Maintaining & CI/CD

## Single Source of Truth

- **Version:** `VERSION` at the repository root drives `build-firmware.ps1` (`FW_VERSION_RAW`), `CHANGELOG.md` validation (`release/prepare-release.py`), and Home Assistant `sw_version`.
- **Dependencies:** `scripts/dependencies.psd1` pins `esp32:esp32@3.3.13` and all Arduino libraries, consumed by `setup-arduino.ps1`, `diagnose-environment.ps1`, and `security/firmware_inventory.py`.

## Running Tests Locally

- **PowerShell Suite:**
  ```powershell
  pwsh -File tests/powershell/Run-Tests.ps1
  ```
- **Preview & Autonomy Generators:**
  ```powershell
  python scripts/generate-preview.py --check
  python scripts/calculate-autonomy.py
  ```
- **Host C++17 Unit Tests:** Requires `g++` (MSYS2 UCRT64 on Windows or Linux `g++` in CI):
  ```bash
  g++ -std=c++17 -Wall -Wextra -Werror -I firmware/ESPink42/src tests/cpp/test_main.cpp \
    firmware/ESPink42/src/core/OperatingProfiles.cpp firmware/ESPink42/src/core/RtcState.cpp \
    firmware/ESPink42/src/display/DashboardLayout.cpp firmware/ESPink42/src/power/EventScheduler.cpp \
    firmware/ESPink42/src/power/RefreshSafetyGate.cpp firmware/ESPink42/src/sensors/EnvEvaluator.cpp \
    firmware/ESPink42/src/battery/BatteryEstimator.cpp firmware/ESPink42/src/network/BackoffPolicy.cpp \
    firmware/ESPink42/src/mqtt/CommandQueue.cpp firmware/ESPink42/src/mqtt/MqttPayloadBuilder.cpp \
    firmware/ESPink42/src/mqtt/HaDiscovery.cpp firmware/ESPink42/src/time/CalendarFormatter.cpp \
    firmware/ESPink42/src/time/PredictiveScheduler.cpp -o espink42_tests && ./espink42_tests
  ```

## CI/CD Workflows

- `.github/workflows/ci.yml`: Runs Gitleaks secret scan, host C++17 tests, Pillow preview `--check`, Pester v5 + `PSScriptAnalyzer`, cached Arduino CLI build of all 4 targets (`Dashboard` via `-OfflinePreview` only), and `security/firmware_inventory.py`.
- `.github/workflows/release.yml`: Tag (`v*.*.*`) / manual workflow validating `VERSION` vs `CHANGELOG.md` and packaging dummy-config preview `.bin` + `SHA256SUMS.txt`. Never publishes real credentials.
