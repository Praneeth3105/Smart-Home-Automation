# Hardware connections — HomeLight
## Components
- NodeMCU 1.0 ESP8266 (ESP-12E/ESP-12F board).
- Four-channel relay module (assumed 5 V coil supply and explicitly 3.3 V-compatible control inputs).
- Four common-cathode traffic-light LED modules marked R, Y, G, GND, each with built-in current-limiting resistors.
- USB data cable for NodeMCU; regulated supplies and distribution connectors as needed.

## 1. NodeMCU → relay input header

| NodeMCU label | ESP8266 GPIO | 4-channel relay |
| --- | --- | --- |
| D1 | 5 | IN1 |
| D2 | 4 | IN2 |
| D5 | 14 | IN3 |
| D6 | 12 | IN4 |
| GND | Ground | GND |
| Separate regulated 5 V supply positive | Power, not GPIO | VCC (5 V relay only) |
| 5 V supply negative | Ground | Relay GND and NodeMCU GND |

Power the NodeMCU via USB and, preferably, power the 5 V relay board from a separate regulated 5 V supply with sufficient current for four energized coils. The previously mentioned 5 V 2 A adapter may be usable if it is regulated and its wiring and the relay rating are verified. Do not feed the relay coil supply with the 3V3 pin.

If you have verified that your particular NodeMCU VIN/VU pin supplies USB 5 V and the USB cable/board power path can safely supply all coil current, the previous VIN → relay VCC wiring may work. A separate relay supply is preferred. Avoid connecting an external 5 V supply to the NodeMCU VIN while the board is also USB powered unless the board's power-path documentation specifically allows it.

Do not connect GPIO directly to a relay input that pulls up to 5 V, or to a 5 V logic signal. ESP8266 GPIO is 3.3 V logic; a suitable level interface or a compatible relay module is required if the relay is not compatible. Do not assume compatibility from the relay coil rating alone.

If your board has separate JD-VCC/VCC and a jumper, follow its board-specific instructions rather than guessing the jumper configuration.

## 2. All three LED colors per room

This retains the previous ground-switching topology with relay normally-open contacts.

| Module | R | Y | G | GND |
| --- | --- | --- | --- | --- |
| 1 | LED +3.3 V | LED +3.3 V | LED +3.3 V | Relay 1 NO |
| 2 | LED +3.3 V | LED +3.3 V | LED +3.3 V | Relay 2 NO |
| 3 | LED +3.3 V | LED +3.3 V | LED +3.3 V | Relay 3 NO |
| 4 | LED +3.3 V | LED +3.3 V | LED +3.3 V | Relay 4 NO |

| Relay terminal | Connection |
| --- | --- |
| COM1 | LED supply negative / common GND |
| COM2 | LED supply negative / common GND |
| COM3 | LED supply negative / common GND |
| COM4 | LED supply negative / common GND |
| NC1–NC4 | Not connected |

When the relay contacts close, the selected module's GND connects to the LED supply negative. Red, yellow and green turn on together.

Repeat this same circuit for each module:

```text
LED regulated +3.3 V
   |       |       |
   R       Y       G
 +-------------------+
 | Traffic LED module|
 +-------------------+
          | GND
          |
         NOx
           /   Normally-open relay contact
         COMx
          |
LED supply GND ---------------- NodeMCU GND (common reference)
```

**Important:** Module GND connects only to its own NO terminal, not directly to common GND. Directly grounding the module bypasses relay control.

## 3. Power and safety

- This project is for low-voltage LEDs only. Do not connect household 230 V AC to these demonstration connections.
- Confirm built-in current-limiting resistors and the modules' voltage rating before applying power. Bare LEDs without resistors must not be connected directly.
- Use NodeMCU 3V3 for the LED supply only if the board's regulator and USB supply have sufficient spare current for the ESP8266 plus all energized LEDs. Otherwise use a separate regulated 3.3 V LED supply, rated for the measured total LED current. Some colors may be dim at 3.3 V depending on the LED module.
- Distribute supply and ground safely with suitable terminal blocks or a breadboard power rail; do not force multiple loose jumper pins into one port or screw terminal.
- Disconnect power before moving wires; use insulated, secure connections. Verify the printed NO/COM/NC labels instead of assuming terminal order.
- Test one module at a time, then test all-on after checking current and supply stability.
- The firmware assumes active-LOW relay logic. If your relay is active-HIGH, swap RELAY_ON and RELAY_OFF in both Arduino sketches.
- During boot/reset, GPIOs may temporarily be high impedance. Software alone cannot guarantee glitch-free relay behavior. The relay hardware must default to OFF for safe reset behavior.

## 4. Hardware check (no Wi-Fi required)

Upload firmware/Relay_Test/Relay_Test.ino, select NodeMCU 1.0 (ESP-12E Module), and open Serial Monitor at 115200 baud. Send 1, 2, 3, or 4 to toggle an individual module; 0 switches all OFF. After verifying power capacity, a switches all ON. The four module groups must operate independently.

## 5. Mapping

| Room | Relay | GPIO | Firebase |
| --- | --- | --- | --- |
| Living room | 1 | D1 / GPIO5 | /smart_home/room1 |
| Bedroom | 2 | D2 / GPIO4 | /smart_home/room2 |
| Kitchen | 3 | D5 / GPIO14 | /smart_home/room3 |
| Bathroom | 4 | D6 / GPIO12 | /smart_home/room4 |

Four relay channels can control four groups of three LEDs. They cannot provide independent control of all twelve individual LEDs.
