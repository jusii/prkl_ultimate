#
# Host test of the keyboard light effects (u64/led_effects.h), which use no hardware.
#
#   make          build
#   make test     build and run
#
RESULT  = result
PATH_SW = ../../../../software
CXX     = g++
CXXOPTIONS = -std=c++11 -O2
INC     = -I$(PATH_SW)/u64
SRC     = $(PATH_SW)/test/led_effects/test_effects.cc

.PHONY: all test clean

all: $(RESULT)/ledeffects

$(RESULT)/ledeffects: $(SRC) $(PATH_SW)/u64/led_effects.h $(PATH_SW)/u64/power_led.h
	@mkdir -p $(RESULT)
	$(CXX) $(CXXOPTIONS) $(INC) -o $@ $(SRC)

test: all
	@$(RESULT)/ledeffects

clean:
	@rm -rf $(RESULT)
