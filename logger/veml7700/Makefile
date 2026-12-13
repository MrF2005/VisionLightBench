CC ?= cc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic

.PHONY: all test clean

# The command-line tool needs Linux (i2c-dev). The tests run anywhere.
all: veml7700_read

veml7700_read: main.c veml7700.c veml7700_linux.c veml7700.h veml7700_linux.h
	$(CC) $(CFLAGS) -o $@ main.c veml7700.c veml7700_linux.c

test_veml7700: test_veml7700.c veml7700.c veml7700.h
	$(CC) $(CFLAGS) -o $@ test_veml7700.c veml7700.c

test: test_veml7700
	./test_veml7700

clean:
	rm -f veml7700_read test_veml7700
