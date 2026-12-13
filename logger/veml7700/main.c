/* Print VEML7700 readings as CSV. */
#define _POSIX_C_SOURCE 200809L

#include "veml7700_linux.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static const char *error_text(int rc)
{
    if (rc == VEML7700_ERR_BAD_ID)
        return "device at 0x10 is not a VEML7700";
    if (rc == VEML7700_ERR_ARG)
        return "invalid argument";
    return strerror(-rc);
}

static int parse_count(const char *text, long *out)
{
    char *end;

    errno = 0;
    *out = strtol(text, &end, 10);
    return errno == 0 && end != text && *end == '\0' && *out >= 0 &&
           *out <= 86400000L;
}

int main(int argc, char **argv)
{
    const char *path = "/dev/i2c-1";
    long count = 1, interval_ms = 1000;
    veml7700_linux dev;
    veml7700_bus bus;
    int opt, rc;

    while ((opt = getopt(argc, argv, "d:n:i:")) != -1) {
        if (opt == 'd')
            path = optarg;
        else if (opt == 'n' && parse_count(optarg, &count))
            continue;
        else if (opt == 'i' && parse_count(optarg, &interval_ms))
            continue;
        else {
            fprintf(stderr, "usage: %s [-d /dev/i2c-1] [-n readings, 0 = forever]"
                            " [-i pause_ms]\n", argv[0]);
            return 2;
        }
    }

    rc = veml7700_linux_open(&dev, path, &bus);
    if (rc < 0) {
        fprintf(stderr, "cannot open %s: %s\n", path, strerror(-rc));
        return 1;
    }
    rc = veml7700_init(&bus);
    if (rc < 0) {
        fprintf(stderr, "init failed: %s\n", error_text(rc));
        veml7700_linux_close(&dev);
        return 1;
    }

    puts("timestamp_utc,lux,raw,gain,integration_ms,saturated");
    for (long i = 0; count == 0 || i < count; i++) {
        veml7700_reading r;
        struct timespec now;
        struct tm tm;
        char stamp[32];

        if (i > 0)
            bus.delay_ms(bus.ctx, (unsigned)interval_ms);

        rc = veml7700_measure(&bus, &r);
        if (rc < 0) {
            fprintf(stderr, "read failed: %s\n", error_text(rc));
            break;
        }

        clock_gettime(CLOCK_REALTIME, &now);
        gmtime_r(&now.tv_sec, &tm);
        strftime(stamp, sizeof stamp, "%Y-%m-%dT%H:%M:%S", &tm);
        printf("%s.%03ldZ,%.4f,%u,%g,%u,%d\n", stamp, now.tv_nsec / 1000000L,
               r.lux, (unsigned)r.raw, veml7700_gain_value(r.gain),
               veml7700_it_ms(r.it), r.saturated);
        fflush(stdout);
    }

    veml7700_linux_close(&dev);
    return rc < 0;
}
