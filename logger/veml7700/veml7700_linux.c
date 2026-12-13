#define _POSIX_C_SOURCE 200809L

#include "veml7700_linux.h"

#include <errno.h>
#include <fcntl.h>
#include <linux/i2c-dev.h>
#include <linux/i2c.h>
#include <sys/ioctl.h>
#include <time.h>
#include <unistd.h>

static int transfer(int fd, struct i2c_msg *msgs, unsigned count)
{
    struct i2c_rdwr_ioctl_data data = { .msgs = msgs, .nmsgs = count };

    return ioctl(fd, I2C_RDWR, &data) < 0 ? -errno : 0;
}

static int linux_read_reg(void *ctx, uint8_t reg, uint16_t *value)
{
    const veml7700_linux *dev = ctx;
    uint8_t data[2] = { 0, 0 };
    /* One transaction with a repeated start, as the datasheet requires. */
    struct i2c_msg msgs[2] = {
        { .addr = VEML7700_I2C_ADDR, .flags = 0, .len = 1, .buf = &reg },
        { .addr = VEML7700_I2C_ADDR, .flags = I2C_M_RD, .len = 2, .buf = data },
    };
    int rc = transfer(dev->fd, msgs, 2);

    if (rc == 0)
        *value = (uint16_t)(data[0] | (data[1] << 8));
    return rc;
}

static int linux_write_reg(void *ctx, uint8_t reg, uint16_t value)
{
    const veml7700_linux *dev = ctx;
    uint8_t data[3] = { reg, (uint8_t)(value & 0xFF), (uint8_t)(value >> 8) };
    struct i2c_msg msg = {
        .addr = VEML7700_I2C_ADDR, .flags = 0, .len = sizeof data, .buf = data,
    };

    return transfer(dev->fd, &msg, 1);
}

static void linux_delay_ms(void *ctx, unsigned ms)
{
    struct timespec ts = { .tv_sec = ms / 1000, .tv_nsec = (ms % 1000) * 1000000L };

    (void)ctx;
    while (nanosleep(&ts, &ts) == -1 && errno == EINTR)
        ;
}

int veml7700_linux_open(veml7700_linux *dev, const char *path, veml7700_bus *bus)
{
    dev->fd = open(path, O_RDWR | O_CLOEXEC);
    if (dev->fd < 0)
        return -errno;

    bus->read_reg = linux_read_reg;
    bus->write_reg = linux_write_reg;
    bus->delay_ms = linux_delay_ms;
    bus->ctx = dev;
    return 0;
}

void veml7700_linux_close(veml7700_linux *dev)
{
    if (dev->fd >= 0)
        close(dev->fd);
    dev->fd = -1;
}
