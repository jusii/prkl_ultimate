#
# Host tests of the keyboard light effects (u64/led_effects.h), which use no hardware.
#
#   make          build
#   make test     build and run: Don Namron's test, and that the tables of effects draw the same
#                 frames as the original code
#
RESULT  = result
PATH_SW = ../../../../software
PATH_T  = $(PATH_SW)/test/led_effects
CXX     = g++
CXXOPTIONS = -std=c++11 -O2
INC     = -I$(PATH_SW)/u64 -I$(PATH_T)
HEADERS = $(PATH_SW)/u64/led_effects.h $(PATH_SW)/u64/power_led.h $(PATH_T)/original/led_effects.h

.PHONY: all test clean

all: $(RESULT)/ledeffects $(RESULT)/ledtable

$(RESULT)/ledeffects: $(PATH_T)/test_effects.cc $(HEADERS)
	@mkdir -p $(RESULT)
	$(CXX) $(CXXOPTIONS) $(INC) -o $@ $<

$(RESULT)/ledtable: $(PATH_T)/test_table.cc $(HEADERS)
	@mkdir -p $(RESULT)
	$(CXX) $(CXXOPTIONS) $(INC) -o $@ $<

test: all
	@$(RESULT)/ledeffects
	@$(RESULT)/ledtable 1 & one=$$!; $(RESULT)/ledtable 2; two=$$?; wait $$one && exit $$two

clean:
	@rm -rf $(RESULT)
