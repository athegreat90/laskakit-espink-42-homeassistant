@{
    ArduinoCliMinVersion = '1.3.0'
    ArduinoCliPinnedVersion = '1.6.0'
    Esp32BoardPackageUrl = 'https://espressif.github.io/arduino-esp32/package_esp32_index.json'
    Esp32PlatformId = 'esp32:esp32'
    Esp32CoreVersion = '3.3.13'
    BoardFqbnBase = 'esp32:esp32:esp32s3'
    BoardOptions = @{
        CPUFreq = '160'
        FlashSize = '16M'
        FlashMode = 'qio'
        PSRAM = 'opi'
        PartitionScheme = 'app3M_fat9M_16MB'
        CDCOnBoot = 'default'
        USBMode = 'hwcdc'
        UploadSpeed = '921600'
    }
    Libraries = @(
        @{ Name = 'ArduinoJson'; Version = '7.4.3'; Purpose = 'MQTT telemetry, Home Assistant Discovery, and command JSON serialization' }
        @{ Name = 'Sensirion I2C SHT4x'; Version = '1.1.2'; Purpose = 'Official Sensirion SHT40 single-shot temperature/humidity driver with CRC validation' }
        @{ Name = 'Sensirion Core'; Version = '0.7.3'; Purpose = 'Required I2C transport dependency of Sensirion I2C SHT4x' }
        @{ Name = 'Adafruit GFX Library'; Version = '1.13.0'; Purpose = 'Graphics primitives and bitmap font rendering onto Canvas4C 2bpp framebuffer' }
        @{ Name = 'Adafruit BusIO'; Version = '1.17.4'; Purpose = 'Required dependency of Adafruit GFX Library' }
    )
}
