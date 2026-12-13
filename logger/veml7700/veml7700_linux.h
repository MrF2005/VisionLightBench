/* Linux i2c-dev transport for the VEML7700 driver. */
#ifndef VEML7700_LINUX_H
#define VEML7700_LINUX_H

#include "veml7700.h"

typedef struct {
    int fd;
} veml7700_linux;

/* Open e.g. "/dev/i2c-1" and fill in the bus. Returns 0 or -errno. */
int  veml7700_linux_open(veml7700_linux *dev, const char *path, veml7700_bus *bus);
void veml7700_linux_close(veml7700_linux *dev);

#endif
