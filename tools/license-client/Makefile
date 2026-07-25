CXX ?= g++
AR ?= ar
PW_SOURCE ?= $(abspath ../..)
OUT_DIR ?= .
CXXFLAGS ?= -O2 -std=gnu++20 -fPIC
CPPFLAGS += -I. -I$(PW_SOURCE)/share -I$(PW_SOURCE)/share/io -I$(PW_SOURCE)/share/common

.PHONY: all check clean copy-header

all: $(OUT_DIR)/LicenseCli.a copy-header

$(OUT_DIR):
	mkdir -p $@

$(OUT_DIR)/LicenseCli.a: $(OUT_DIR)/licenseclient.o | $(OUT_DIR)
	$(AR) crs $@ $^

$(OUT_DIR)/licenseclient.o: licenseclient.cpp liblicense.h | $(OUT_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c $< -o $@

copy-header: | $(OUT_DIR)
	@if [ "$(abspath .)" != "$(abspath $(OUT_DIR))" ]; then cp liblicense.h $(OUT_DIR)/liblicense.h; fi

check: $(OUT_DIR)/licenseclient-check
	$(OUT_DIR)/licenseclient-check

$(OUT_DIR)/licenseclient-check: licenseclient.cpp liblicense.h $(PW_SOURCE)/share/common/octets.cpp | $(OUT_DIR)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -DLICENSECLIENT_SELF_TEST $^ -o $@

clean:
	rm -f $(OUT_DIR)/licenseclient.o $(OUT_DIR)/LicenseCli.a $(OUT_DIR)/licenseclient-check
	@if [ "$(abspath .)" != "$(abspath $(OUT_DIR))" ]; then rm -f $(OUT_DIR)/liblicense.h; fi
