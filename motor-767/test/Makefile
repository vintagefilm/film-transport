# Host tests. No target libraries, no HAL.
CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -Wshadow -I../motion
SRCS    = test_panel_motor.c ../motion/panel_motor.c ../motion/link_frame.c ../motion/motor_pwm.c

.PHONY: all clean

all: test_panel_motor
	./test_panel_motor

test_panel_motor: $(SRCS)
	$(CC) $(CFLAGS) $(SRCS) -o $@

clean:
	rm -f test_panel_motor
