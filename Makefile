CC = arm-none-eabi-gcc
SDK = .tools/node_modules/nwlink
NWLINK = node tools/nwlink.cjs
TARGET = output/Geo3DTerm
SOURCES = main exact_math geo3d ui render3d
OBJECTS = $(addprefix output/,$(addsuffix .o,$(SOURCES)))
CFLAGS = -std=c99 -Os -Wall -Wextra -ffunction-sections -fdata-sections -fstack-usage
LDFLAGS = -nostartfiles --specs=nano.specs -Wl,--relocatable,--gc-sections,-e,main
LDFLAGS += -Wl,-u,eadk_app_name,-u,eadk_api_level,-u,eadk_app_icon

.PHONY: build run check clean test test-arm
build: $(TARGET).nwa
check: build
	$(NWLINK) nwa-name $(TARGET).nwa
	$(NWLINK) nwa-bin --ram-length 64K $(TARGET).nwa $(TARGET).bin
	arm-none-eabi-size $(TARGET).nwa

run: build
	$(NWLINK) install-nwa $(TARGET).nwa

$(SDK)/dist/eadk/eadk.h:
	npm install --no-fund --no-audit --prefix .tools nwlink@0.0.16

output:
	node -e "require('fs').mkdirSync('output',{recursive:true})"

output/flags.rsp: $(SDK)/dist/eadk/eadk.h tools/nwlink.cjs Makefile | output
	$(NWLINK) flags $@

output/%.o: src/%.c output/flags.rsp
	$(CC) @output/flags.rsp $(CFLAGS) -MMD -MP -c $< -o $@

output/icon.o: src/icon.png output/flags.rsp
	$(NWLINK) png-icon-o $< $@

$(TARGET).nwa: $(OBJECTS) output/icon.o
	$(CC) @output/flags.rsp $(LDFLAGS) $^ -lm -o $@

test: $(SDK)/dist/eadk/eadk.h | output
	$(HOSTCC) -std=c99 -Wall -Wextra -Isrc -I$(SDK)/dist/eadk tests/test.c src/exact_math.c src/geo3d.c src/render3d.c src/ui.c -lm -o output/test
	./output/test

HOSTCC ?= cc
PYTHON ?= python
test-arm: check
	$(NWLINK) nwa-elf --ram-length 64K $(TARGET).nwa $(TARGET).elf
	$(CC) @output/flags.rsp $(CFLAGS) -Isrc -DARM_TEST -c tests/test.c -o output/test-arm.o
	$(CC) @output/flags.rsp -nostartfiles --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections,-e,main,-Ttext=0x90000000,-Tdata=0x20000000 output/test-arm.o $(filter-out output/main.o,$(OBJECTS)) -lm -o output/test-arm.elf
	$(PYTHON) tests/arm.py
	$(PYTHON) tests/unit.py

clean:
	node -e "require('fs').rmSync('output',{recursive:true,force:true})"

-include $(OBJECTS:.o=.d)
