# Command-line build of both firmwares with XC8 (the same files also build in MPLAB X).
#   make            both .hex files into build/
#   (the internal oscillator is the default here; see USE_INTOSC in each board.h)
#   make test       PC tests of the compiler, VM and tape format
XC8 ?= /opt/microchip/xc8/v4.00/bin/xc8-cc
DFP ?= $(HOME)/.mchp_packs/Microchip/PIC18Fxxxx_DFP/1.8.178/xc8
FLAGS = -mcpu=18F4520 -mdfp=$(DFP) -std=c99 -O2 -Wall $(EXTRA)

COMMON1 = common/tape.c common/compiler.c common/vm.c common/lcd.c common/serial.c common/fmt.c
COMMON2 = common/tape.c common/reader.c common/cells.c common/vm.c common/lcd.c common/serial.c common/fmt.c
SRC1 = pic1_compiler.X/main.c pic1_compiler.X/motion.c $(COMMON1)
SRC2 = pic2_reader.X/main.c $(COMMON2)
HDRS = $(wildcard common/*.h pic1_compiler.X/*.h pic2_reader.X/*.h)

all: build/pic1/pic1_compiler.hex build/pic2/pic2_reader.hex

build/pic1/pic1_compiler.hex: $(SRC1) $(HDRS)
	mkdir -p build/pic1
	cd build/pic1 && $(XC8) $(FLAGS) -I../../common -I../../pic1_compiler.X -o pic1_compiler.hex $(addprefix ../../,$(SRC1))

build/pic2/pic2_reader.hex: $(SRC2) $(HDRS)
	mkdir -p build/pic2
	cd build/pic2 && $(XC8) $(FLAGS) -I../../common -I../../pic2_reader.X -o pic2_reader.hex $(addprefix ../../,$(SRC2))

test:
	$(MAKE) -C host test

clean:
	rm -rf build
	$(MAKE) -C host clean

.PHONY: all test clean
