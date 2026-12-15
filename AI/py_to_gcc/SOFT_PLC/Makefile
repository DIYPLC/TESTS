# Makefile for SOFT_PLC (ported from Python to C, Linux/Debian)
# Targets: all (build soft_plc), unit (run unit tests), clean

CC       ?= gcc
CFLAGS   ?= -std=c11 -D_POSIX_C_SOURCE=200809L -Wall -Wextra -O2
# CFLAGS += -g           # uncomment for debug symbols
# CFLAGS += -fsanitize=address,undefined   # uncomment for sanitizers

# ---- application ----
APP_TARGET := soft_plc.out
APP_SOURCES := main.c Task1.c Write_to_Error_file.c src/rtc.c
APP_OBJECTS := $(patsubst %.c,%.o,$(APP_SOURCES))

# -pthread not required here (no threads used); kept harmless note-free.

all: $(APP_TARGET)

$(APP_TARGET): $(APP_OBJECTS)
	$(CC) $(CFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

# ---- unit tests ----
UNIT_SOURCES := src/rtc.c Write_to_Error_file.c Task1.c
UNIT_TARGETS := 

# Each module builds its own test binary when its *_UNIT_TEST macro is set.
build_unit_tests:
	@echo "== building unit tests =="
	$(CC) $(CFLAGS) -DSOFT_PLC_RTC_UNIT_TEST       -o /tmp/soft_plc_test_rtc    src/rtc.c
	$(CC) $(CFLAGS) -DSOFT_PLC_ERROR_FILE_UNIT_TEST -o /tmp/soft_plc_test_error Write_to_Error_file.c
	$(CC) $(CFLAGS) -DSOFT_PLC_TASK1_UNIT_TEST     -o /tmp/soft_plc_test_task  Task1.c src/rtc.c Write_to_Error_file.c

unit: build_unit_tests
	@echo "== running unit tests =="
	@cd /tmp && ./soft_plc_test_rtc
	@echo "----"
	@cd /tmp && ./soft_plc_test_error
	@echo "----"
	@cd /tmp && ./soft_plc_test_task
	@echo "== unit tests done =="

clean:
	rm -f $(APP_TARGET) $(APP_OBJECTS)
	rm -f /tmp/soft_plc_test_rtc /tmp/soft_plc_test_error /tmp/soft_plc_test_task
	rm -f Error.txt