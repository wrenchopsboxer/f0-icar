CC ?= cc
CFLAGS ?= -Wall -Wextra -g -fsanitize=address,undefined
LDFLAGS ?= -fsanitize=address,undefined
INC := -I.

PORTABLE := $(wildcard elm327/*.c obd/*.c simulation/*.c)
# ble_transport.c is portable (no Flipper headers); the rest of ble/ is not.
PORTABLE += ble/ble_transport.c
# commlog.c is a portable ring buffer + stats (no Flipper headers).
PORTABLE += commlog.c
# obdsim_cmd.c is the portable command-handling core shared with the host tests.
PORTABLE += obdsim_cmd.c
# storage config/profiles are portable text-based (no Flipper headers).
PORTABLE += storage/configuration.c storage/profiles.c
TESTS := $(wildcard tests/test_*.c)

BUILD := build

.PHONY: all test clean
all: $(BUILD)/obdsim-cli $(BUILD)/test_obdsim

$(BUILD)/obdsim-cli: tools/obdsim_cli.c $(PORTABLE) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -o $@ tools/obdsim_cli.c $(PORTABLE) $(LDFLAGS)

$(BUILD)/test_obdsim: $(TESTS) $(PORTABLE) | $(BUILD)
	$(CC) $(CFLAGS) $(INC) -o $@ $(TESTS) $(PORTABLE) $(LDFLAGS)

$(BUILD):
	mkdir -p $(BUILD)

test: $(BUILD)/test_obdsim
	./$(BUILD)/test_obdsim

clean:
	rm -rf $(BUILD)
