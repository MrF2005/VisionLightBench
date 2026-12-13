/*
 * Portable driver for the Vishay VEML7700 ambient light sensor.
 *
 * References:
 *   Datasheet         https://www.vishay.com/docs/84286/veml7700.pdf
 *   Application note  https://www.vishay.com/docs/84323/designingveml7700.pdf
 *
 * The driver never touches hardware directly: the caller supplies the bus
 * functions, so the same code runs on Linux, a microcontroller or a test fake.
 */
#ifndef VEML7700_H
#define VEML7700_H

#include <stdbool.h>
#include <stdint.h>

#define VEML7700_I2C_ADDR   0x10u
#define VEML7700_DEVICE_ID  0x81u   /* low byte of the ID register */

/* Command codes. All registers are 16 bits, least significant byte first. */
#define VEML7700_REG_ALS_CONF   0x00u
#define VEML7700_REG_POWER_SAVE 0x03u
#define VEML7700_REG_ALS        0x04u
#define VEML7700_REG_ID         0x07u

/* Error codes. Bus functions return their own negative values unchanged. */
#define VEML7700_OK            0
#define VEML7700_ERR_BAD_ID  (-1000)
#define VEML7700_ERR_ARG     (-1001)

/* Ordered from least to most sensitive, so "more gain" is "+1". */
typedef enum {
    VEML7700_GAIN_1_8 = 0,
    VEML7700_GAIN_1_4,
    VEML7700_GAIN_1,
    VEML7700_GAIN_2,
    VEML7700_GAIN_COUNT
} veml7700_gain;

/* Ordered from shortest to longest, so "more time" is "+1". */
typedef enum {
    VEML7700_IT_25MS = 0,
    VEML7700_IT_50MS,
    VEML7700_IT_100MS,
    VEML7700_IT_200MS,
    VEML7700_IT_400MS,
    VEML7700_IT_800MS,
    VEML7700_IT_COUNT
} veml7700_it;

typedef struct {
    /* Return 0 on success or a negative error code. */
    int  (*read_reg)(void *ctx, uint8_t reg, uint16_t *value);
    int  (*write_reg)(void *ctx, uint8_t reg, uint16_t value);
    void (*delay_ms)(void *ctx, unsigned ms);
    void *ctx;
} veml7700_bus;

typedef struct {
    double        lux;        /* corrected where the app note requires it */
    uint16_t      raw;        /* ALS counts behind the reading */
    veml7700_gain gain;
    veml7700_it   it;
    bool          saturated;  /* true: light is above the measurable range */
} veml7700_reading;

/* Check the device ID, disable power saving and leave the sensor shut down. */
int veml7700_init(const veml7700_bus *bus);

/* One auto-ranged measurement. The sensor is shut down again afterwards. */
int veml7700_measure(const veml7700_bus *bus, veml7700_reading *out);

/* Pure helpers, exposed for testing and logging. */
uint16_t veml7700_config_word(veml7700_gain gain, veml7700_it it, bool shutdown);
unsigned veml7700_it_ms(veml7700_it it);
double   veml7700_gain_value(veml7700_gain gain);
double   veml7700_lux_per_count(veml7700_gain gain, veml7700_it it);
double   veml7700_correct_lux(double lux);

#endif
