# Host tests (Linux, SDL 1.2): make -C test
CXX ?= g++
SDL_FLAGS = -I/usr/include/SDL -lSDL -lSDL_image -lSDL_ttf -ldl
SAN = -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1
FONT ?= $(shell fc-match -f '%{file}' sans)
RUN = SDL_VIDEODRIVER=dummy KB_TEST_FONT="$(FONT)" ASAN_OPTIONS=detect_leaks=0

.PHONY: all clean test-exit test-input test-render test-centre test-skip

all: test-exit test-input test-render test-centre test-skip

# kbinput's exit code: 1 when cancelled, read without touching freed memory
test-exit:
	$(CXX) $(SAN) -o kbinput_exit_test kbinput_exit_test.cpp ../src/kbinput/main.cpp -I../src/common $(SDL_FLAGS)
	@$(RUN) ./kbinput_exit_test -i "Pokémon" -t "TEST" > /dev/null 2> exit_test.log; \
	code=$$?; \
	if grep -q "ERROR: AddressSanitizer" exit_test.log; then \
		grep -m1 "ERROR: AddressSanitizer" exit_test.log; echo "[FAIL] test-exit: memory error"; exit 1; \
	elif [ $$code -ne 1 ]; then \
		echo "[FAIL] test-exit: exit code $$code, expected 1 (cancelled)"; exit 1; \
	else echo "[PASS] test-exit"; fi

# The input field moves and deletes whole UTF-8 letters, not bytes
test-input:
	$(CXX) $(SAN) -o inputfield_test inputfield_test.cpp $(SDL_FLAGS)
	@$(RUN) ./inputfield_test

# A text that can't be rendered (NULL surface) doesn't crash
test-render:
	$(CXX) $(SAN) -o render_null_test render_null_test.cpp $(SDL_FLAGS)
	@$(RUN) ./render_null_test

clean:
	rm -f kbinput_exit_test inputfield_test render_null_test config_skip_test exit_test.log

# The search field's selected text centred in the field
test-centre:
	$(CXX) $(SAN) -o field_centre_test field_centre_test.cpp $(SDL_FLAGS)
	@$(RUN) ./field_centre_test

# Search leaves out hidden consoles and All games
test-skip:
	$(CXX) $(SAN) -o config_skip_test config_skip_test.cpp ../include/jsoncpp.cpp -I../include -I../src/common
	@./config_skip_test
