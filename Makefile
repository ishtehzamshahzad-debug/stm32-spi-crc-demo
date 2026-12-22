CC ?= gcc
CFLAGS ?= -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow
BUILD = build
COMMON = protocol.c simulation.c

.PHONY: all test demo clean
all: $(BUILD)/test_protocol $(BUILD)/demo

$(BUILD):
	mkdir -p $(BUILD)
$(BUILD)/test_protocol: test_protocol.c $(COMMON) protocol.h simulation.h | $(BUILD)
	$(CC) $(CFLAGS) test_protocol.c $(COMMON) -o $@
$(BUILD)/demo: demo.c $(COMMON) protocol.h simulation.h | $(BUILD)
	$(CC) $(CFLAGS) demo.c $(COMMON) -o $@
test: $(BUILD)/test_protocol
	./$(BUILD)/test_protocol
demo: $(BUILD)/demo
	./$(BUILD)/demo
clean:
	rm -f $(BUILD)/test_protocol $(BUILD)/demo
