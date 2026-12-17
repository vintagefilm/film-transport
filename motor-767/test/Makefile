# Host tests. No target libraries, no HAL.
CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -Wshadow -I../motion
SRCS    = test_motor_cycle.c ../motion/motor_cycle.c ../motion/motor_pwm.c

.PHONY: all clean

all: test_motor_cycle
	./test_motor_cycle

test_motor_cycle: $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $@

clean:
	rm -f test_motor_cycle
