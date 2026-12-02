#
# Host build of the MultiCore check of the patch loaders.
#
#   make          build
#   make test     build and run
#
PRJ     = multicoreguard
RESULT  = result

PATH_SW = ../../../../software

CXX     ?= g++
CXXOPTIONS = -std=c++11 -g -O1 -Wall -Wextra -fsanitize=address,undefined \
             -I$(PATH_SW)/application/update_u2p

.PHONY: all test clean

all: $(RESULT)/$(PRJ)

$(RESULT)/$(PRJ): $(PATH_SW)/test/multicore_guard/multicore_guard_test.cc $(PATH_SW)/application/update_u2p/multicore_guard.h
	@mkdir -p $(RESULT)
	$(CXX) $(CXXOPTIONS) -o $@ $<

test: all
	@$(RESULT)/$(PRJ)

clean:
	@rm -rf $(RESULT)
