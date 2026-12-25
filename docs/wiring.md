# Wiring (v0.2)

Everything connects through the right module slot (H1) of the ESP-Mosaico, using the 2x10 header hidden in the ear of the dock.

> **Check before powering.** The pin numbers below come from the Espressif ESP-Mosaico V1.2 user guide. This project has not confirmed which end of the slot is pin 1. Pins 17 to 20 are the power end of the connector. Find GND (pin 20) with a multimeter, by continuity with the USB-C shell, before you solder anything. A wrong 5 V connection can damage the board.

## H1 pins used

| Pin | Signal | Used for |
|---|---|---|
| 2 | GPIO46 | Servo bus RX |
| 4 | GPIO47 | Servo bus TX, through 1 kOhm |
| 6 | GPIO11 | PN532 IRQ (optional) |
| 8 | GPIO10 | APDS-9960 INT (optional) |
| 11 | GPIO38 | MPR121 IRQ (optional) |
| 14 | GPIO1 | I2C SCL |
| 16 | GPIO0 | I2C SDA |
| 17 | 5V_IN | 5 V from the boost module, powers the Mosaico |
| 19 | VCC_3V3 | 3.3 V for the sensors |
| 20 | GND | Common ground |

Leave pins 1, 3, 5, 7 and 9 unconnected. They are shared with the audio codec. Pins 13 and 15 are UART0 and stay free for logs.

The 3.3 V and 5 V outputs of the slot are switched: the firmware has to drive GPIO60 low to enable them.

## Servo bus

The SCS0009 uses one data wire for both directions.

```
GPIO47 (TX) --[ 1 kOhm ]--+
                          +---- DATA of both servos, pin 3 of the base connector
GPIO46 (RX) --------------+

5 V boost ----+---- V+ of both servos
              |
          [1000 uF]
              |
GND ----------+---- GND of both servos, GND of the Mosaico
```

- Servo ID 1 is the pan axis (feet), ID 2 is the tilt axis (face), as in Stack-chan. Servos in an add-on start at ID 3.
- Power the servos straight from the boost module, not from the Mosaico.
- Place the capacitor close to the servos, and respect its polarity.

## I2C sensors

All on SDA (pin 16) and SCL (pin 14), powered from 3.3 V (pin 19).

| Device | Address | Notes |
|---|---|---|
| PN532 NFC V3 | 0x24 | Set the mode switches to I2C |
| APDS-9960 | 0x39 | |
| MPR121 | 0x5A | 3.3 V only |
| SD3078 RTC | 0x32 | |

If the PN532 causes resets when it transmits, power it from the 5 V rail instead. Its board has its own regulator.

## Power

```
18650 --> charge + 5 V boost module --> slide switch --> 5 V rail
                                                          |-- servos (with 1000 uF)
                                                          |-- H1 pin 17 (Mosaico)
```

The cell, the boost module and the switch are in the base. The 5 V rail goes up to the head through the base connector.

## Base connector

One 3-pin JST XH pair joins the base and the head. The pins are in the same order as on the plug of the SCS0009.

| Pin | Signal | Used for |
|---|---|---|
| 1 | GND | Common ground |
| 2 | 5 V | From the boost module to the servos and the Mosaico |
| 3 | DATA | Servo bus, for servos in an add-on base |

- Wire all three pins in the head. A base without servos, like the battery base, leaves pin 3 unconnected.
- Pin 3 joins the bus after the 1 kOhm resistor, at the same point as the two head servos.
- Use 22 AWG wire for GND and 5 V. XH contacts are rated for [3 A with that wire](https://www.digikey.co.uk/en/product-highlight/j/jst/xh-series-connectors), and for less with thinner wire.
- If an add-on has its own motor supply, join its GND to pin 1 and keep its positive wire away from pin 2.
- The cable crosses the pan joint. Limit the pan to 90 degrees each side so it does not wind up. Its path through the feet and the bracket is not modelled yet.
