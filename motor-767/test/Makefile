# Host tests. No target libraries, no HAL.
CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -Werror -Wshadow -I../motion
PANEL_SRCS = test_panel_motor.c ../motion/panel_motor.c ../motion/link_frame.c ../motion/motor_pwm.c
Z_SRCS     = test_gate_z.c ../motion/gate_z.c
MIT_SRCS   = test_cubemars_mit.c ../motion/cubemars_mit.c ../motion/can_cli_parse.c
ALM_SRCS   = test_alarm_cli.c ../motion/alarm_cli.c
LAMP_SRCS  = test_lamp_test.c ../motion/lamp_test.c

.PHONY: all clean

all: test_panel_motor test_panel_motor_linked test_gate_z test_cubemars_mit test_alarm_cli test_lamp_test
	./test_panel_motor
	./test_panel_motor_linked
	./test_gate_z
	./test_cubemars_mit
	./test_alarm_cli
	./test_lamp_test

test_panel_motor_linked: test_panel_motor_linked.c ../motion/panel_motor.c ../motion/link_frame.c ../motion/motor_pwm.c
	$(CC) $(CFLAGS) -DREEL_ALARMS_LINKED=1 test_panel_motor_linked.c ../motion/panel_motor.c ../motion/link_frame.c ../motion/motor_pwm.c -o $@

test_alarm_cli: $(ALM_SRCS)
	$(CC) $(CFLAGS) $(ALM_SRCS) -o $@

test_lamp_test: $(LAMP_SRCS)
	$(CC) $(CFLAGS) $(LAMP_SRCS) -o $@

test_panel_motor: $(PANEL_SRCS)
	$(CC) $(CFLAGS) $(PANEL_SRCS) -o $@

test_gate_z: $(Z_SRCS)
	$(CC) $(CFLAGS) $(Z_SRCS) -o $@

test_cubemars_mit: $(MIT_SRCS)
	$(CC) $(CFLAGS) $(MIT_SRCS) -o $@

clean:
	rm -f test_panel_motor test_panel_motor_linked test_gate_z test_cubemars_mit test_alarm_cli test_lamp_test
