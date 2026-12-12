# Host tests for StartOrder's c.eeprom (the Pi 5 bootloader image and its
# configuration): "gmake test" in the directory above runs them.
WORK := work

.PHONY: all test clean
all test: $(WORK)/eepromtest
	$(WORK)/eepromtest

$(WORK)/eepromtest: eepromtest.c ../c/eeprom ../h/eeprom
	@mkdir -p $(WORK)
	ln -sf ../../h/eeprom $(WORK)/eeprom.h
	cc -std=c11 -Wall -Wextra -O1 -I$(WORK) -o $@ eepromtest.c -x c ../c/eeprom

clean:
	rm -rf $(WORK)
