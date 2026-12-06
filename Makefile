CC ?= gcc
BUILD_DIR ?= build
CPPFLAGS ?= -Icommon -Icontroller
CFLAGS ?= -std=c11 -Wall -Wextra -Wpedantic

DEVICE_SOURCES = device/main.c device/device.c device/command.c common/utils.c
CONTROLLER_SOURCES = controller/main.c controller/ui.c common/utils.c

.PHONY: all device controller clean

all: device controller

device: $(BUILD_DIR)/device_sim

controller: $(BUILD_DIR)/controller

$(BUILD_DIR):
	mkdir -p "$@"

$(BUILD_DIR)/device_sim: $(DEVICE_SOURCES) device/device.h common/utils.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(DEVICE_SOURCES) -o "$@"

$(BUILD_DIR)/controller: $(CONTROLLER_SOURCES) controller/controller.h common/utils.h | $(BUILD_DIR)
	$(CC) $(CPPFLAGS) $(CFLAGS) $(CONTROLLER_SOURCES) -o "$@"

clean:
	rm -f "$(BUILD_DIR)/device_sim" "$(BUILD_DIR)/controller"
