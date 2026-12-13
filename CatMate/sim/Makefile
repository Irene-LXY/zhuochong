# Run from CatMate with make -f sim/Makefile.
VENDOR = build/vendor/lvgl-8.3.1
CPPFLAGS = -DLV_CONF_INCLUDE_SIMPLE -DLV_LVGL_H_INCLUDE_SIMPLE -Isim -Isrc -I$(VENDOR)
CFLAGS = -O2 -MMD -MP
CXXFLAGS = $(CFLAGS) -std=c++17
LV_SRC := $(shell find $(VENDOR)/src -name '*.c')
OBJECTS := $(patsubst %.c,build/obj/%.o,$(LV_SRC) $(wildcard assets/*.c))
OBJECTS += build/obj/src/ui.o
UI_OBJECTS := $(OBJECTS)
OBJECTS += build/obj/sim/mac.o build/obj/sim/desktop_services.o build/obj/sim/https_mac.o
build/catmate: $(OBJECTS)
	$(CXX) $^ -framework Cocoa -lcurl -o $@
build/catmate-logic: $(UI_OBJECTS) build/obj/bench/logic.o
	$(CXX) $^ -o $@
build/obj/%.o: %.c
	@mkdir -p "$(@D)"
	@$(CC) $(CPPFLAGS) $(CFLAGS) -c "$<" -o "$@"
build/obj/%.o: %.cpp
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c "$<" -o "$@"
build/obj/%.o: %.mm
	@mkdir -p "$(@D)"
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -fobjc-arc -c "$<" -o "$@"
-include $(OBJECTS:.o=.d) build/obj/bench/logic.d
