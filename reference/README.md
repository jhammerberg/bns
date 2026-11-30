Hardware reference
==================

Primary sources for our hardware.
  xmc4700/       main MCU: datasheet, reference manual, Relax Kit manual, errata
  xmc1400/       wand MCU: KIT_XMC14_2GO manual
  xmc4200/       (not used): datasheet, reference manual, Platform2Go manual, errata (steps AA, BA)
  bno055/        wand IMU: Bosch datasheet
  xiao-esp32c6/  radio: ESP32-C6 datasheet, XIAO schematic/pinout/wiki, ESP-NOW guide
  hub75-panel/   P3 64x64 panel: FM6124 driver datasheet (Chinese)
  pcm5102/       audio DAC: TI datasheet, Adafruit guide and schematic, wiring


- Panels: generic HUB75, FM6124 drivers, no init sequence. We can chain both for
  (128x64). Own 5 V supply, ~4 A each, common ground.
