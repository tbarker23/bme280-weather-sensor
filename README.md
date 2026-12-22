# BME280 weather sensor for ESP32-S3

This ESP-IDF project reads a physical Bosch BME280 over I²C and prints a weather report to the serial console about every five seconds. Use it to check sensor wiring and see temperature (°F and °C), relative humidity (%), and local air pressure (hPa and inHg). The application runs on the board and needs no network connection.

## 1. Gather the hardware and wire the sensor

You need an ESP32-S3 development board with GPIO8 and GPIO9 available, a USB data cable, jumper wires, and a 3.3 V-compatible BME280 breakout configured for I²C address **0x76**. The supplied [sdkconfig](sdkconfig) selects 4 MB flash.

Disconnect power before wiring. For a breakout rated for 3.3 V input, use these connections. Check your module's labels and power requirements first.

| ESP32-S3 | BME280 breakout | Purpose |
| --- | --- | --- |
| 3V3 | 3.3 V supply input | Power |
| GND | GND | Common ground |
| GPIO8 | SDA | Data |
| GPIO9 | SCL | Clock |

The firmware uses I²C controller 0 at 100 kHz with internal pull-ups enabled. If your module has address or interface jumpers, follow its instructions to select I²C and 0x76. The Bosch driver defines a second address, 0x77, but the application only tries 0x76. The pins and address are constants in [main/bme280_main.c](main/bme280_main.c).

## 2. Install the development tools

The commands below use Bash or Zsh on macOS or Linux. Open a terminal in the project directory containing the top-level CMakeLists.txt. You can build without connecting the board.

The supplied configuration was generated with **ESP-IDF 6.1.1**. The project requires CMake 3.22 or newer. ESP-IDF provides FreeRTOS and the esp_driver_i2c component. The [Bosch driver](components/bme280/README.md) is included in components/bme280, so it needs no separate installation.

If ESP-IDF is already installed, skip to step 3. For a fresh installation, install Git, Python 3 with virtual environment support, and the [ESP-IDF host prerequisites for your operating system](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/get-started/index.html). Then download the matching SDK and install the ESP32-S3 toolchain and Python dependencies. The parentheses keep your terminal in the project directory.

```sh
(
  set -e
  mkdir -p "$HOME/.espressif/v6.1.1"
  cd "$HOME/.espressif/v6.1.1"
  git clone --recursive --branch v6.1.1 https://github.com/espressif/esp-idf.git esp-idf
  cd esp-idf
  ./install.sh esp32s3
)
```

## 3. Activate the environment and build

Run the following in each new terminal. Adjust the first path if you installed ESP-IDF elsewhere.

```sh
. "$HOME/.espressif/v6.1.1/esp-idf/export.sh"
echo "$IDF_PATH"
idf.py --version
cmake --version
grep '^CONFIG_IDF_TARGET=' sdkconfig
```

Expect the SDK directory, the ESP-IDF and CMake versions, and `CONFIG_IDF_TARGET="esp32s3"`. The top-level CMake file uses IDF_PATH to locate the framework. With the supplied configuration, the target is already selected.

```sh
idf.py build
ls -lh build/bme280_test.bin
```

A successful build produces the application image, bootloader, and partition table. Check that the build finishes successfully before relying on the binary, since an older build may already exist.

## 4. Flash and run

Connect the board by USB. If the board has multiple ports, start with the USB-to-UART connector. The primary console uses UART0 at 115200 baud. USB Serial/JTAG is configured as a secondary console.

List serial devices with the ESP-IDF environment active. If unsure which port belongs to the board, compare the list with the board unplugged and plugged in.

```sh
python -m serial.tools.list_ports
```

Replace the example port below with the one you found, such as /dev/ttyUSB0 on Linux. Flashing writes the firmware to the board. The monitor then displays its output.

```sh
PORT=/dev/cu.usbserial-0001
idf.py -p "$PORT" flash monitor
```

Press **Ctrl+]** to leave the monitor. The board keeps running. To reconnect in the same terminal without flashing again, run the following command.

```sh
idf.py -p "$PORT" monitor
```

## 5. Test the sensor

This project has no automated application test suite. Use the following hardware check after flashing.

1. Reset the board with the monitor open. Look for successful initialization and chip ID **0x60**. This identifies the sensor model. The bus address is **0x76**.
2. Allow about one second after mode setup for the first report. Check that all five values appear.
3. Watch for at least two more reports about five seconds apart. Check for read errors and verify the unit conversions against the formulas below.

Example output with illustrative readings and log timestamps omitted follows.

```text
BME280: Starting physical weather sensor
BME280: BME280 initialized successfully
BME280: Chip ID: 0x60

================================
       BME280 WEATHER SENSOR
================================
Temperature: 72.50 F
Temperature: 22.50 C
Humidity:    45.00 %
Pressure:    1013.25 hPa
Pressure:    29.92 inHg
================================
```

The pressure reading is local to the sensor. The application applies no sea-level correction, so a weather service may report a different value.

## How the firmware works

The root [CMakeLists.txt](CMakeLists.txt) enables ESP-IDF's minimal build. The [main component](main/CMakeLists.txt) depends on esp_driver_i2c and the local bme280 component. Only bme280.c from the Bosch package is compiled into that component.

1. **Bus setup.** ESP-IDF starts app_main(), which creates the I²C bus and registers a 7-bit device. ESP_ERROR_CHECK aborts on failure at either step.
2. **Driver connection.** The application passes the device handle and three callbacks to Bosch's driver. sensor_read sends a register address and receives bytes. sensor_write prefixes the payload with the register address and accepts up to 63 payload bytes. Both use a 1,000 ms timeout. sensor_delay uses a microsecond delay below 10 ms and a FreeRTOS task delay for longer waits.
3. **Initialization.** bme280_init checks the chip ID, resets the sensor, and reads its calibration data. The application applies the settings below and selects normal mode for continuous measurement.
4. **Reporting.** bme280_get_sensor_data requests all three compensated readings. The application converts °C to °F using `C × 9/5 + 32`, divides pascals by 100 for hPa, and multiplies hPa by 0.029529983 for inHg. It prints two decimal places and waits five seconds after each read attempt.

| Sensor setting | Value |
| --- | --- |
| Temperature oversampling | 2× |
| Pressure oversampling | 4× |
| Humidity oversampling | 1× |
| Filter coefficient | 4 |
| Standby between sensor measurement cycles | 1,000 ms |

Oversampling combines multiple samples for a measurement. The sensor's standby setting and the application's five-second reporting delay are independent.

## Project layout

```text
bme280_test/
├── CMakeLists.txt           Project name and minimal ESP-IDF build
├── README.md                This guide
├── main/
│   ├── CMakeLists.txt       Application sources and dependencies
│   └── bme280_main.c        Entry point, I²C callbacks and reporting loop
├── components/bme280/
│   ├── CMakeLists.txt       Local driver registration
│   ├── bme280.c             Bosch sensor driver and compensation
│   ├── bme280.h             Public driver API
│   ├── bme280_defs.h        Constants, types and error codes
│   ├── examples/            Separate Bosch examples
│   ├── README.md            Driver documentation
│   └── LICENSE              Driver license
├── sdkconfig                Active ESP-IDF configuration
├── sdkconfig.old            Previous configuration
├── sdkconfig.ci             Empty configuration file
├── .devcontainer/           Optional container setup
├── .vscode/ and .clangd     Editor settings
└── build/                   Generated files and firmware images
```

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| idf.py is missing or IDF_PATH is empty | Repeat step 3 in the same terminal. Verify the path to export.sh. |
| CMake reports a different source directory | A cached build may contain paths from another machine. Use the fresh build directory commands below. |
| Missing bme280 component | Check that components/bme280 contains its CMakeLists.txt, bme280.c and both headers. |
| Flash cannot connect | Check the USB data cable and port. Close other serial monitors. If needed, follow your board's bootloader instructions and retry. |
| Blank or garbled console | Check the UART connector, selected port and 115200 baud setting. Reset the board with the monitor open. |
| Initialization failed: -2 | Communication failed. Disconnect power and check ground, supply, SDA, SCL and the 0x76 address selection. |
| Initialization failed: -4 | The chip ID read successfully but differed from 0x60. Verify that the module is a BME280. |
| Configuration failed or Mode setup failed | Check the numeric result in [bme280_defs.h](components/bme280/bme280_defs.h). Check power and wiring, then reset the board. |
| Sensor read failed | The loop retries after five seconds. For recurring errors, inspect connections and I²C pull-ups. |

Initialization, configuration and mode failures exit app_main(). Reset after correcting the problem. For a stale CMake cache, build and flash from the same new directory with PORT set as in step 4.

```sh
idf.py -B build-fresh build
idf.py -B build-fresh -p "$PORT" flash monitor
```


## ESP-IDF Command Reference

The following commands can be executed using the VS Code Command Palette
(`Cmd + Shift + P` on macOS or `Ctrl + Shift + P` on Windows/Linux)
or directly from an activated ESP-IDF terminal.

| Action                   | VS Code Command                   | Terminal Command       |
| ------------------------ | --------------------------------- | ---------------------- |
| Build                    | ESP-IDF: Build your project       | `idf.py build`         |
| Clean                    | ESP-IDF: Full Clean               | `idf.py fullclean`     |
| Configure                | ESP-IDF: SDK Configuration Editor | `idf.py menuconfig`    |
| Emulate                  | ESP-IDF: QEMU (if supported)      | `idf.py qemu monitor`  |
| Select USB port          | ESP-IDF: Select Port to Use       | `ls /dev/cu.*`         |
| Flash                    | ESP-IDF: Flash your project       | `idf.py flash`         |
| Monitor                  | ESP-IDF: Monitor your device      | `idf.py monitor`       |
| Build, flash and monitor | ESP-IDF: Build, Flash and Monitor | `idf.py flash monitor` |

> **Note:** VS Code command names may vary slightly depending on the
> installed ESP-IDF extension version. The USB port listing command
> shown above is specific to macOS.

### Activating the ESP-IDF Environment

Before running terminal commands, ensure the ESP-IDF environment is activated.

In VS Code, open the Command Palette and select:

```text
ESP-IDF: Open ESP-IDF Terminal
```

Alternatively, manually activate ESP-IDF v6.1.1 from a standard terminal:

```bash
source ~/.espressif/tools/activate_idf_v6.1.1.sh
```

Verify the active ESP-IDF version:

```bash
idf.py --version
```

### Exiting the Serial Monitor

To exit the ESP-IDF serial monitor, press `Ctrl + ]`.