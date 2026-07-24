CXX ?= g++
AR ?= ar
OUT_DIR ?= /opt/perfectworld/vendor/licenseclient/vm
CXXFLAGS ?= -O2 -std=gnu++20 -fPIC

.PHONY: all clean

all: $(OUT_DIR)/liblicense.h $(OUT_DIR)/LicenseCli.a $(OUT_DIR)/FAIL_CLOSED

$(OUT_DIR):
	mkdir -p $@

license_fallback.o: license_fallback.cpp liblicense.h
	$(CXX) $(CXXFLAGS) -c license_fallback.cpp -o $@

$(OUT_DIR)/liblicense.h: liblicense.h | $(OUT_DIR)
	install -m 0644 $< $@

$(OUT_DIR)/LicenseCli.a: license_fallback.o | $(OUT_DIR)
	$(AR) crs $@ $<

$(OUT_DIR)/FAIL_CLOSED: README.md | $(OUT_DIR)
	install -m 0644 $< $@

clean:
	rm -f license_fallback.o
