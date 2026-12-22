# Aqua Mate - ESP32 TFT Touch Aquaculture Monitor & Pump Controller

An embedded IoT prototype for aquaculture monitoring and submersible pump control using an **ESP32 Dev Module**, **ILI9341 2.8" SPI TFT Display (with XPT2046 Touch)**, **DS18B20** waterproof temperature sensor, an **analog water level sensor**, and a **5V relay module** (Active LOW).

## Key Features

- **Touch Dashboard (320x240 Landscape):** Live temperature (°C / °F), water level status (`DRY!`, `LOW`, `NORMAL`, `FULL`), raw sensor value, and a color-key guide modal.
- **Automation & Manual Override:** Toggle `AUTO MODE` ON/OFF or manually control the pump via touch (`PUMP CONTROL`). Manual pump toggling disables automation to prevent logic conflicts.
- **Signal Filtering & Safety:** Exponential Moving Average (EMA) smoothing for temperature and water level readings, touch pressure (`Z`) filtering to reduce ghost touches, and overflow protection when the tank/bucket is `FULL`.
- **Default Safe Boot:** Relay starts in the `OFF` state (`RELAY_ACTIVE_LOW` configurable) with automation disabled at startup.

## Pin Connection Mapping

### 1. DS18B20 Temperature Sensor

| Sensor Wire / Pin | ESP32 Pin | Notes |
| :--- | :--- | :--- |
| VCC (Red) | `VIN` (5V) | Sensor power input |
| GND (Black) | `GND` | Common ground |
| Data (Yellow) | `GPIO 27` (`D27`) | OneWire bus; use a **4.7kΩ pull-up resistor** from `GPIO 27` to **3.3V** (not 5V) |

### 2. Water Level Sensor (Analog)

| Sensor Pin | ESP32 Pin | Notes |
| :--- | :--- | :--- |
| Signal (`AO` / `S`) | `GPIO 34` (ADC1) | Submerge only the copper trace area; keep header pins dry |
| `VCC` | `VIN` / `3.3V` or `5V` | Match your module rating |
| `GND` | `GND` | Common ground |

### 3. Relay Module (Submersible Pump Control)

| Relay Pin | Connection | Notes |
| :--- | :--- | :--- |
| `IN` | `GPIO 25` (`D25`) | Active LOW (`LOW` = ON, `HIGH` = OFF by default) |
| `VCC` | `VIN` (5V) / External 5V | Keep common `GND` with ESP32 |
| `GND` | `GND` | Common ground |
| `COM` & `NO` | Pump power line | Wire to **Normally Open (`NO`)**, not `NC`, so pump stays off at boot |

### 4. ILI9341 TFT Display & XPT2046 Touch (Shared SPI Bus)

| Display / Touch Pin | ESP32 Pin | Function |
| :--- | :--- | :--- |
| `VCC` | `VIN` (5V) | Display power (do not leave unconnected) |
| `GND` | `GND` | Common ground |
| `CS` | `GPIO 5` (`D5`) | TFT Chip Select |
| `DC` / `RS` | `GPIO 2` (`D2`) | Data / Command |
| `RST` | `GPIO 16` (`D16`) | Hardware Reset |
| `SDI` / `MOSI` / `T_DIN` | `GPIO 23` (`D23`) | Shared SPI MOSI |
| `SCK` / `T_CLK` | `GPIO 18` (`D18`) | Shared SPI Clock |
| `SDO` / `MISO` / `T_DO` | `GPIO 19` (`D19`) | Shared SPI MISO |
| `T_CS` | `GPIO 13` (`D13`) | Touch Chip Select |
| `LED` / `BLK` | `3.3V` | Backlight power |
| `T_IRQ` | `VP` (`GPIO 36`) or NC | Optional interrupt (polling mode used) |

## Required Arduino Libraries

- `OneWire`
- `DallasTemperature`
- `Adafruit GFX Library`
- `Adafruit ILI9341`
- `XPT2046_Touchscreen`
- `SPI` (built-in)

## Setup & Usage

1. Wire all peripherals according to the tables above and verify common ground (`GND`).
2. Open the `.ino` sketch in Arduino IDE, select **ESP32 Dev Module**, and upload over USB (Serial Monitor baud rate: `115200`).
3. Submerge the submersible pump outlet pipe and keep sensor header pins and wire splices out of the water.
4. Connect the 5V 2A external adapter for stable relay/display operation and test touch controls.

