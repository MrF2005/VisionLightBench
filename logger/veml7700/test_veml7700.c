/* Host tests: a fake sensor stands in for the I2C bus. */
#include "veml7700.h"

#include <stdio.h>

typedef struct {
    double   light;     /* uncorrected lux falling on the fake sensor */
    uint16_t id;
    uint16_t conf;
    int      fail_reg;  /* register whose reads fail, or -1 */
} fake;

static int failures;

#define CHECK(cond) do { if (!(cond)) { \
    printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

static int near_to(double a, double b, double tol)
{
    return a - b <= tol && b - a <= tol;
}

/* Turn the written config word back into gain and integration time. */
static void decode(uint16_t conf, veml7700_gain *gain, veml7700_it *it)
{
    for (int g = 0; g < VEML7700_GAIN_COUNT; g++)
        for (int t = 0; t < VEML7700_IT_COUNT; t++)
            if (veml7700_config_word((veml7700_gain)g, (veml7700_it)t, false) ==
                (conf & ~1u)) {
                *gain = (veml7700_gain)g;
                *it = (veml7700_it)t;
            }
}

static int fake_read(void *ctx, uint8_t reg, uint16_t *value)
{
    fake *f = ctx;

    if (reg == f->fail_reg)
        return -5;
    if (reg == VEML7700_REG_ID) {
        *value = f->id;
    } else {
        veml7700_gain gain = VEML7700_GAIN_1_8;
        veml7700_it it = VEML7700_IT_100MS;
        double counts;

        decode(f->conf, &gain, &it);
        counts = f->light / veml7700_lux_per_count(gain, it) + 0.5;
        *value = counts >= 65535.0 ? 65535 : (uint16_t)counts;
    }
    return 0;
}

static int fake_write(void *ctx, uint8_t reg, uint16_t value)
{
    fake *f = ctx;

    if (reg == VEML7700_REG_ALS_CONF)
        f->conf = value;
    return 0;
}

static void fake_delay(void *ctx, unsigned ms)
{
    (void)ctx;
    (void)ms;
}

static veml7700_reading measure(double light, fake *f)
{
    veml7700_bus bus = { fake_read, fake_write, fake_delay, f };
    veml7700_reading r = { 0 };

    *f = (fake){ .light = light, .id = 0xC481, .fail_reg = -1 };
    CHECK(veml7700_init(&bus) == VEML7700_OK);
    CHECK(veml7700_measure(&bus, &r) == VEML7700_OK);
    CHECK((f->conf & 1u) == 1u);  /* left shut down */
    return r;
}

int main(void)
{
    fake f;
    veml7700_reading r;
    veml7700_bus bus = { fake_read, fake_write, fake_delay, &f };

    /* Config words against the datasheet bit fields. */
    CHECK(veml7700_config_word(VEML7700_GAIN_1_8, VEML7700_IT_100MS, false) == 0x1000);
    CHECK(veml7700_config_word(VEML7700_GAIN_2, VEML7700_IT_800MS, false) == 0x08C0);
    CHECK(veml7700_config_word(VEML7700_GAIN_1_4, VEML7700_IT_25MS, true) == 0x1B01);

    /* Resolution table from the application note. */
    CHECK(near_to(veml7700_lux_per_count(VEML7700_GAIN_2, VEML7700_IT_800MS), 0.0042, 1e-9));
    CHECK(near_to(veml7700_lux_per_count(VEML7700_GAIN_1_8, VEML7700_IT_100MS), 0.5376, 1e-9));
    CHECK(near_to(veml7700_lux_per_count(VEML7700_GAIN_1_8, VEML7700_IT_25MS), 2.1504, 1e-9));

    /* Worked example: 1500 lux uncorrected is about 1658 lux corrected. */
    CHECK(near_to(veml7700_correct_lux(1500.0), 1658.0, 1.0));

    /* Office light: stays at the starting range. */
    r = measure(500.0, &f);
    CHECK(r.gain == VEML7700_GAIN_1_8 && r.it == VEML7700_IT_100MS);
    CHECK(near_to(r.lux, veml7700_correct_lux(500.0), 1.0));

    /* Dim room: gain goes up, no correction at high gain. */
    r = measure(20.0, &f);
    CHECK(r.gain == VEML7700_GAIN_1 && r.it == VEML7700_IT_100MS);
    CHECK(near_to(r.lux, 20.0, 0.1));

    /* Near dark: most sensitive setting. */
    r = measure(0.1, &f);
    CHECK(r.gain == VEML7700_GAIN_2 && r.it == VEML7700_IT_800MS);
    CHECK(near_to(r.lux, 0.1, 0.005));

    /* Bright: integration time comes down. */
    r = measure(20000.0, &f);
    CHECK(r.it == VEML7700_IT_25MS && !r.saturated);

    /* Beyond range is flagged. */
    r = measure(200000.0, &f);
    CHECK(r.saturated);

    /* Errors are reported. */
    f = (fake){ .id = 0x1234, .fail_reg = -1 };
    CHECK(veml7700_init(&bus) == VEML7700_ERR_BAD_ID);
    f = (fake){ .id = 0xC481, .fail_reg = VEML7700_REG_ALS };
    CHECK(veml7700_init(&bus) == VEML7700_OK);
    CHECK(veml7700_measure(&bus, &r) == -5);
    CHECK((f.conf & 1u) == 1u);

    printf(failures ? "%d check(s) failed\n" : "all checks passed\n", failures);
    return failures != 0;
}
