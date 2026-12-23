# Host tests. No target libraries, no HAL.
CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -Wshadow -I../motion
PANEL_SRCS = test_panel_motor.c ../motion/panel_motor.c ../motion/link_frame.c ../motion/motor_pwm.c
Z_SRCS     = test_gate_z.c ../motion/gate_z.c
MIT_SRCS   = test_cubemars_mit.c ../motion/cubemars_mit.c ../motion/can_cli_parse.c

.PHONY: all clean

all: test_panel_motor test_gate_z test_cubemars_mit
	./test_panel_motor
	./test_gate_z
	./test_cubemars_mit

test_panel_motor: $(PANEL_SRCS)
	$(CC) $(CFLAGS) $(PANEL_SRCS) -o $@

test_gate_z: $(Z_SRCS)
	$(CC) $(CFLAGS) $(Z_SRCS) -o $@

test_cubemars_mit: $(MIT_SRCS)
	$(CC) $(CFLAGS) $(MIT_SRCS) -o $@

clean:
	rm -f test_panel_motor test_gate_z test_cubemars_mit
