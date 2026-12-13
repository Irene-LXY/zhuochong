# Run from repository root after pio run -e catmate_n16r2. No USB or network.
FW := Chappie-Core/5.Firmware/SourceCode/ChappieCore
TEST := DeskPetBringup/sim/catmate
OUT := DeskPetBringup/build/catmate-test
DEPS := $(FW)/.pio/libdeps/catmate_n16r2
LV := $(DEPS)/lvgl-8.3.1
CPPFLAGS = -DARDUINO=10800 -DDESKPET_CATMATE -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE \
    -I$(LV) -I$(TEST) -IDeskPetBringup/sim/drivers/mocks -I$(FW)/include -I$(FW)/src \
    -ICatMate/src -I$(DEPS)/ArduinoJson/src -DARDUINOJSON_ENABLE_ARDUINO_STRING=0 \
    -DARDUINOJSON_ENABLE_ARDUINO_STREAM=0 -DARDUINOJSON_ENABLE_ARDUINO_PRINT=0 -DARDUINOJSON_ENABLE_PROGMEM=0
CFILES := $(shell find $(LV)/src -name '*.c') $(wildcard CatMate/assets/*.c)
CORE := $(FW)/src/ChappieCore
CPPFILES := $(wildcard $(CORE)/HARDWARE-PORT/*/*.cpp $(CORE)/lv_porting/*.cpp) \
    CatMate/src/ui.cpp $(FW)/src/catmate/app.cpp $(TEST)/test.cpp
OBJ := $(patsubst %.c,$(OUT)/%.o,$(CFILES)) $(patsubst %.cpp,$(OUT)/%.o,$(CPPFILES))
.PHONY: test
test: $(OUT)/run
	$< no-power
	$< bad-display
	$< no-touch
	$< psram
	$< internal
$(OUT)/run: $(OBJ)
	$(CXX) $^ -o $@
$(OUT)/%.o: %.c
	@mkdir -p "$(@D)"
	$(CC) -MMD -MP $(CPPFLAGS) -c "$<" -o "$@"
$(OUT)/%.o: %.cpp
	@mkdir -p "$(@D)"
	$(CXX) -std=c++17 -MMD -MP $(CPPFLAGS) -c "$<" -o "$@"
-include $(OBJ:.o=.d)
