# BNS spell receiver

Flash this sketch to a XIAO ESP32-C6 and connect it over USB. It listens to existing Wireless_UART wand transmitters and prints each received spell to the USB serial console at 115200 baud. The receiver only needs USB power and data.

From the repository root, with the ESP32 Arduino core installed, run:

```sh
just esp flash BNS_Receiver /dev/ttyACM0
just esp monitor /dev/ttyACM0
```

Replace `/dev/ttyACM0` with your board's port. On each Wireless_UART transmitter's USB console, run `channel 2` and `subchannel 100`. For unicast, set the transmitter's `peer` to the MAC address printed by the receiver at startup. The Wireless_UART default broadcast address also works.

Cast a spell with either wand to see a line like `Received Fireball from wand 1 seq=7 shape=triangle`. The other shapes print Lightning (zigzag), Shield (circle), and Heal (V). Heartbeats are ignored.
