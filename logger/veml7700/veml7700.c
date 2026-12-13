#include "veml7700.h"

#include <stddef.h>

/* Auto-range window from the application note's flow chart. */
#define COUNTS_TOO_LOW   100u
#define COUNTS_TOO_HIGH  10000u

/* Resolution at the most sensitive setting (gain x2, 800 ms). */
#define BEST_LUX_PER_COUNT 0.0042

/* The datasheet asks for at least 2.5 ms after leaving shutdown. */
#define WAKE_MS 5u

/* ALS_GAIN field (bits 12:11), indexed by veml7700_gain. */
static const uint16_t gain_bits[VEML7700_GAIN_COUNT] = { 0x2, 0x3, 0x0, 0x1 };
/* ALS_IT field (bits 9:6), indexed by veml7700_it. */
static const uint16_t it_bits[VEML7700_IT_COUNT] = { 0xC, 0x8, 0x0, 0x1, 0x2, 0x3 };

static const double gain_values[VEML7700_GAIN_COUNT] = { 0.125, 0.25, 1.0, 2.0 };
static const unsigned it_millis[VEML7700_IT_COUNT] = { 25, 50, 100, 200, 400, 800 };

uint16_t veml7700_config_word(veml7700_gain gain, veml7700_it it, bool shutdown)
{
    return (uint16_t)((gain_bits[gain] << 11) | (it_bits[it] << 6) |
                      (shutdown ? 1u : 0u));
}

unsigned veml7700_it_ms(veml7700_it it)
{
    return it_millis[it];
}

double veml7700_gain_value(veml7700_gain gain)
{
    return gain_values[gain];
}

double veml7700_lux_per_count(veml7700_gain gain, veml7700_it it)
{
    /* Halving either the gain or the integration time doubles the step size. */
    return BEST_LUX_PER_COUNT * (800.0 / it_millis[it]) * (2.0 / gain_values[gain]);
}

double veml7700_correct_lux(double x)
{
    /* Fourth-order non-linearity correction, in Horner form. */
    return (((6.0135e-13 * x - 9.3924e-09) * x + 8.1488e-05) * x + 1.0023) * x;
}

int veml7700_init(const veml7700_bus *bus)
{
    uint16_t id = 0;
    int rc;

    if (bus == NULL || bus->read_reg == NULL || bus->write_reg == NULL ||
        bus->delay_ms == NULL)
        return VEML7700_ERR_ARG;

    rc = bus->read_reg(bus->ctx, VEML7700_REG_ID, &id);
    if (rc < 0)
        return rc;
    if ((id & 0xFFu) != VEML7700_DEVICE_ID)
        return VEML7700_ERR_BAD_ID;

    rc = bus->write_reg(bus->ctx, VEML7700_REG_POWER_SAVE, 0);
    if (rc < 0)
        return rc;

    return bus->write_reg(bus->ctx, VEML7700_REG_ALS_CONF,
                          veml7700_config_word(VEML7700_GAIN_1_8,
                                               VEML7700_IT_100MS, true));
}

/* Apply a setting, wait for a fresh conversion, read it, then shut down. */
static int sample(const veml7700_bus *bus, veml7700_gain gain, veml7700_it it,
                  uint16_t *counts)
{
    int rc, off;

    /* Change settings while shut down so no conversion mixes the two. */
    rc = bus->write_reg(bus->ctx, VEML7700_REG_ALS_CONF,
                        veml7700_config_word(gain, it, true));
    if (rc < 0)
        return rc;
    rc = bus->write_reg(bus->ctx, VEML7700_REG_ALS_CONF,
                        veml7700_config_word(gain, it, false));
    if (rc < 0)
        return rc;

    /* Two integration periods is a deliberate safety margin. */
    bus->delay_ms(bus->ctx, WAKE_MS + 2u * it_millis[it]);

    rc = bus->read_reg(bus->ctx, VEML7700_REG_ALS, counts);
    off = bus->write_reg(bus->ctx, VEML7700_REG_ALS_CONF,
                         veml7700_config_word(gain, it, true));
    return rc < 0 ? rc : off;
}

int veml7700_measure(const veml7700_bus *bus, veml7700_reading *out)
{
    /* Start insensitive so a bright scene cannot saturate the first sample. */
    veml7700_gain gain = VEML7700_GAIN_1_8;
    veml7700_it it = VEML7700_IT_100MS;
    uint16_t counts = 0;
    double lux;
    int rc;

    if (bus == NULL || out == NULL)
        return VEML7700_ERR_ARG;

    rc = sample(bus, gain, it, &counts);
    if (rc < 0)
        return rc;

    if (counts <= COUNTS_TOO_LOW) {
        /* Dim: raise gain first, then integration time. */
        while (counts <= COUNTS_TOO_LOW) {
            if (gain < VEML7700_GAIN_2)
                gain = (veml7700_gain)(gain + 1);
            else if (it < VEML7700_IT_800MS)
                it = (veml7700_it)(it + 1);
            else
                break;
            rc = sample(bus, gain, it, &counts);
            if (rc < 0)
                return rc;
        }
    } else {
        /* Bright: shorten the integration time. */
        while (counts > COUNTS_TOO_HIGH && it > VEML7700_IT_25MS) {
            it = (veml7700_it)(it - 1);
            rc = sample(bus, gain, it, &counts);
            if (rc < 0)
                return rc;
        }
    }

    lux = counts * veml7700_lux_per_count(gain, it);
    if (gain <= VEML7700_GAIN_1_4)
        lux = veml7700_correct_lux(lux);

    out->lux = lux;
    out->raw = counts;
    out->gain = gain;
    out->it = it;
    out->saturated = counts == UINT16_MAX;
    return VEML7700_OK;
}
