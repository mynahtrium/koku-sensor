# Puck firmware — step 1: read the sensors

The puck reads temperature, humidity and the smell sensor every 10 s and prints one CSV line over USB.
There is no radio and no sleep yet. Those come in steps 3 and 5 of [PLAN.md](../../PLAN.md).

## Wiring

Both sensors share the same two I2C wires.

| Sensor pin | ESP32-C3 pin |
|---|---|
| VCC / VIN | 3V3 |
| GND | GND |
| SDA | GPIO 6 |
| SCL | GPIO 7 |

- Use 3.3 V, **not 5 V**.
- GPIO 8 and 9 were avoided on purpose. On SuperMini boards, GPIO 8 drives the on-board LED and GPIO 9 is the BOOT button.
- To use other pins, change `I2C_SDA_PIN` / `I2C_SCL_PIN` at the top of `src/main.cpp`.

## Build and upload

1. Install [PlatformIO](https://platformio.org/install/ide?install=vscode) (the VS Code extension is easiest).
2. Open the `firmware/puck` folder.
3. Click **Upload**, then **Monitor**.

From the command line:

```
pio run -t upload && pio device monitor
```

## What you should see

```
# SGP40 self-test: OK
# VOC index is 0 for the first ~45 s while the sensor warms up.
seconds,temp_c,humidity_pct,sraw_voc,voc_index
13,23.41,48.12,29874,0
...
93,23.45,48.05,29910,100
```

## How it works

1. **SHT40 → temperature and humidity.** The smell sensor's reading changes with humidity, so we measure it and pass it on.
2. **SGP40 low-power reading.**
   - The first command switches its tiny heater on and its result is ignored.
   - After 170 ms the code reads for real, then switches the heater off.
   - The heater is on for only ~2 % of the time. This is the mode Sensirion tested for 10 s sampling ([source](https://github.com/Sensirion/gas-index-algorithm#algorithm-usage-with-sgp40-in-low-power-mode)), and it is what makes months on one battery possible.
3. **Gas Index Algorithm → VOC index.** Sensirion's algorithm learns what *normal* air is for this place. 100 means normal, above 100 means worse than usual, and the scale goes up to 500. It must be told the sample interval (10 s), and samples must stay evenly spaced.
4. **CSV line.** You can paste it straight into a spreadsheet to draw graphs.

## Check (PLAN step 1)

- [ ] The self-test prints `OK`.
- [ ] After a few minutes, `voc_index` settles near 100.
- [ ] Breathe on the sensor, or hold an open marker near it. `voc_index` should rise within 1–2 readings and fall back slowly.

Then go to **step 2**, the smell test in a closed box:
- Log the output to a file with `pio device monitor | tee test.csv`.
- Let the sensor sit in clean air for at least 30 minutes first, so the algorithm learns "normal".
