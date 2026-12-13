# VEML7700 driver (C)

A small driver for the Vishay VEML7700 ambient light sensor, with a Linux
`i2c-dev` transport and a CSV command-line reader.

## Wiring (Raspberry Pi)

| Sensor | Pi pin |
|---|---|
| VIN / VDD | 1 (3.3 V) |
| GND | 6 |
| SDA | 3 |
| SCL | 5 |

Enable I2C with `sudo raspi-config`, then check that `i2cdetect -y 1` shows `10`
(`sudo apt install i2c-tools`).

## Build and run

    make test                    # fake sensor, no hardware needed
    make                         # Linux only
    ./veml7700_read -n 10 -i 500

## How it works

- `veml7700.c` holds the logic and reaches hardware only through three
  functions: read register, write register, delay.
- Each measurement starts at gain 1/8 and 100 ms, then auto-ranges to keep the
  raw count between 100 and 10000, following the Vishay application note.
- The note's fourth-order correction is applied at gain 1/8 and 1/4.
- A reading takes about 0.2 s in office light and several seconds in near dark.

## Limits

- Tested against a fake sensor only, not yet on real hardware.
- Not calibrated: compare with a reference lux meter, especially with a diffuser.

## References

- [Datasheet](https://www.vishay.com/docs/84286/veml7700.pdf)
- [Application note](https://www.vishay.com/docs/84323/designingveml7700.pdf)
