![](doc/images/logo.png)

<hr/>

<p align="center">
<img src="https://img.shields.io/github/last-commit/raomin/ESPAltherma?style=for-the-badge" />
&nbsp;
<img src="https://img.shields.io/github/license/raomin/ESPAltherma?style=for-the-badge" />
&nbsp;
<a href="https://github.com/sponsors/raomin/"><img src="https://github.com/raomin/ESPAltherma/blob/main/doc/images/sponsor.png?raw=true"></a>
&nbsp;
<a href="https://www.buymeacoffee.com/raomin" target="_blank"><img src="https://img.shields.io/badge/Buy%20me%20a%20beer-%245-orange?style=for-the-badge&logo=buy-me-a-beer" /></a>
</p>

<hr/>

<p><b>ESPAltherma</b> is an <b>ESPHome</b> custom component to monitor and control Daikin Altherma / ROTEX / HOVAL Belaria heat pumps using an <b>ESP32</b> microcontroller.</p>

_If this project has any value for you, please consider [buying me a beer](https://www.buymeacoffee.com/raomin) or even better [sponsoring ESPAltherma](https://github.com/sponsors/raomin/)!_

## Features

- **Native Home Assistant integration** via ESPHome API (no MQTT needed)
- Connects with the serial port of Altherma on port X10A
- Needs just an ESP32, no need for extra hardware
- Queries the Altherma for selected values at a configurable interval
- All entities auto-discovered in Home Assistant with proper device classes and units
- **35+ heat pump models** supported, with locale support (French, German, Italian, Spanish, Japanese)
- Supports **Protocol I** (modern) and **Protocol S** (older) heat pumps
- On/Off thermostat relay control with state persistence across power cycles
- SmartGrid 4-mode control (Free Running, Forced Off, Recommended On, Forced On)
- Safety relay support
- OTA updates, WiFi management, logging - all built into ESPHome
- Optional web server for monitoring

## Prerequisites

### Hardware

- A Daikin Altherma or Daikin Altherma based heat pump (ROTEX, HOVAL Belaria...)
- An ESP32 (M5StickC recommended, or any ESP32 board)
- 5 pins JST EH 2.5mm connector (or 4 Dupont wires M-F)

### Software

- [ESPHome](https://esphome.io/) (install via Home Assistant add-on, pip, or Docker)

# Getting Started

## Step 1: Configure and Flash

1. Clone or download this repository.

2. Copy `espaltherma.yaml` and create a `secrets.yaml` file with your credentials:

    ```yaml
    wifi_ssid: "YourWiFiSSID"
    wifi_password: "YourWiFiPassword"
    api_key: "your-api-encryption-key"
    ota_password: "your-ota-password"
    fallback_password: "your-fallback-password"
    ```

3. Edit `espaltherma.yaml`:

    - Set the `model:` to match your heat pump. Available models are in the `models/` directory:

      ```yaml
      espaltherma:
        model: Altherma_EPGA_D_EAB-EAV-EAVZ_D_J_series_11-16kW
        protocol: I   # Use 'S' for older heat pumps
        update_interval: 30s
      ```

    - For localized sensor labels, set the `locale:` option:

      ```yaml
      espaltherma:
        model: Altherma_EPGA_D_EAB-EAV-EAVZ_D_J_series_11-16kW
        locale: de  # fr, de, it, es, ja
      ```

    - Choose which sensors to enable in the `sensors:` list. Sensor IDs are listed in the model JSON files:

      ```yaml
      espaltherma:
        sensors:
          - operation_mode
          - r1t_outdoor_air_temp
          - dhw_setpoint
          - thermostat_on_off
          - leaving_water_temp_before_buh_r1t
      ```

    - Set your ESP32's UART pins for the X10A connection:

      ```yaml
      uart:
        tx_pin: GPIO17  # Connect to X10A RX
        rx_pin: GPIO16  # Connect to X10A TX
        baud_rate: 9600
        parity: EVEN
      ```

4. Flash the firmware:

    ```bash
    esphome run espaltherma.yaml
    ```

    Or use the ESPHome Dashboard in Home Assistant.

### Advanced: Explicit Sensor Definitions

For full control, you can define sensors explicitly instead of using the shorthand model mode:

```yaml
sensor:
  - platform: espaltherma
    name: "Outdoor Air Temperature"
    registry_id: 0x20
    offset: 0
    conv_id: 105
    data_size: 2
    data_type: 1
    unit_of_measurement: "°C"
    device_class: temperature
    accuracy_decimals: 1

binary_sensor:
  - platform: espaltherma
    name: "Thermostat ON/OFF"
    registry_id: 0x10
    offset: 1
    conv_id: 307
    data_size: 1

text_sensor:
  - platform: espaltherma
    name: "Operation Mode"
    registry_id: 0x10
    offset: 0
    conv_id: 217
    data_size: 1
```

## Step 2: Connecting to the Heat Pump

1. Turn OFF your heat pump at the circuit breaker.
2. Unscrew your panel to access the main PCB of your unit.
3. Localize the X10A connector on the PCB.
4. Connect the ESP32 as follows:

### Daikin Altherma 4 pin X10A Connection

![The X10A connector](doc/images/schematics.png)

| X10A | ESP32 |
| ---- | ----- |
| 1-5V | 5V - VIN |
| 2-TX | `rx_pin` (Default GPIO16) |
| 3-RX | `tx_pin` (Default GPIO17) |
| 4-NC | Not connected |
| 5-GND | GND |

5. Turn on your heat pump. ESPAltherma should be auto-discovered in Home Assistant.

## Step 3 (Optional): Thermostat Relay Control

ESPAltherma can control a relay to simulate an external On/Off thermostat:

```yaml
switch:
  - platform: espaltherma
    type: thermostat
    name: "Altherma Thermostat"
    pin: GPIO1
    active_high: true
```

The thermostat state persists across power cycles.

## Step 4 (Optional): SmartGrid Control

Enable SmartGrid 4-mode control with two relay outputs:

```yaml
select:
  - platform: espaltherma
    name: "SmartGrid Mode"
    sg1_pin: GPIO32
    sg2_pin: GPIO33
    active_high: true
```

| Mode | SG1 | SG2 | Description |
| --- | --- | --- | --- |
| Free Running | open | open | Normal operation |
| Forced Off | open | close | HP is forced OFF |
| Recommended On | close | open | HP increases setpoints |
| Forced On | close | close | HP uses full power for DHW |

## Step 5 (Optional): Safety Relay

```yaml
switch:
  - platform: espaltherma
    type: safety_relay
    name: "Altherma Safety Relay"
    pin: GPIO33
    active_high: true
```

# OTA Updates

ESPHome provides built-in OTA update support. Update wirelessly:

```bash
esphome run espaltherma.yaml
```

Or use the ESPHome Dashboard in Home Assistant for one-click updates.

# Troubleshooting

## Logs show 'Timeout on register' or 'Error 0x15 0xEA'

`0x15 0xEA` means the heat pump doesn't understand the protocol. If you have an older heat pump (around 2010 or before), set `protocol: S` in your config and use a Protocol S model definition.

## Logs show 'Timeout! Check connection' or 'Wrong CRC'

This means communication is failing. Common causes:

1. **Unconnected GND**: The GND of the ESP must always be connected to the GND of the X10A, even if you power the ESP via USB.
2. **Faulty Dupont cable**: A very common cause. Replace the cable or use a 2.54mm female header as an adapter.

## Note on Voltage

The X10A serial port is TTL 5V while the ESP32 is 3.3V. In practice, direct connection works fine for most users. For safety, you can use a level shifter on the Daikin TX -> ESP RX line.

# Model Definitions

168 model JSON files are provided in the `models/` directory, covering 35 heat pump models in 5 locales.

To regenerate the JSON model files from the original `.h` definitions (in `include/def/`):

```bash
python3 scripts/convert_defs.py --input include/def --output models
```

# FAQ

## Can I change the heat pump configuration values?

Not directly via X10A. ESPAltherma reads sensor values only. For configuration changes, consider the [P1P2Serial](https://github.com/Arnold-n/P1P2Serial) project.

## Where can I get more info on the protocol?

The protocol is documented in [doc/Daikin I protocol.md](doc/Daikin%20I%20protocol.md).



## A value is always returning 0

The model definitions contain values for a range of products. Some values may not be implemented in your specific heat pump. Try looking at similar model definitions for alternative values.

## How can I contribute?

Every contribution to this project is highly appreciated! Don't fear to create issues to report possible bugs or feature request. Pull requests which enhance or fix ESPAltherma are also greatly appreciated for everybody!

If this project is useful to you, and if you want, <b>[you can buy me a beer](https://www.buymeacoffee.com/raomin)</b>! It feels good and really helps improving ESPAltherma. Thanks :)

You can also [sponsor this project](https://github.com/sponsors/raomin/) (ie regular beers :)) and become an official supporter of ESPAltherma and get your badge on this page!

## ❤ Regular Sponsors ❤

<a href="https://github.com/gerione">@gerione</a><br/>
<a href="https://github.com/kloni">@retrack (Antoine Coetsier)</a><br/>
<a href="https://github.com/EvertJob">@EvertJob (toppe)</a><br/>
<a href="https://github.com/FusisCaesar">@FusisCaesar</a><br/>
<a href="https://github.com/Mychel60">Michael</a><br/>

# License
ESPAltherma is licensed under ![MIT Licence](https://img.shields.io/github/license/raomin/ESPAltherma.svg?style=for-the-badge)
