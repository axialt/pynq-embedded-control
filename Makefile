# Checks that run on a laptop, no board needed.
#   make check   compile every board program against the real libpynq headers
#   make test    run the tests the modules have
#   make websim  rebuild the web simulator (needs emcc), see sim/README.md
#
# libpynq is not in git. Unzip the course zip once:
#   unzip libpynq-5EWC0-2023-v0.2.6.zip -d vendor/

LIBPYNQ ?= vendor/libpynq-5EWC0-2023-v0.2.6
CFLAGS = -std=gnu11 -Wall -Wextra -fsyntax-only -I$(LIBPYNQ)/library -I$(LIBPYNQ)/platform

FIRMWARE = $(wildcard submodules/*/firmware submodules/*/simple submodules/*/tests/sender submodules/*/tests/sniffer submodules/*/tests/pwmtest)

.PHONY: check test libpynq websim

check: libpynq
	@for d in $(FIRMWARE); do \
		for f in $$d/*.c; do \
			[ -f "$$f" ] || continue; \
			echo "== $$f"; \
			gcc $(CFLAGS) -I$$d $$f || exit 1; \
		done; \
	done
	@echo "all programs compile"

test:
	$(MAKE) -C submodules/heartbeat/tests
	$(MAKE) -C submodules/decision-making/tests
	$(MAKE) -C submodules/motor-driver/tests
	$(MAKE) -C integration/tests
	sh submodules/crying/tests/run_tests.sh

websim:
	$(MAKE) -C sim

libpynq:
	@test -f $(LIBPYNQ)/library/libpynq.h || { \
		echo "libpynq not found in $(LIBPYNQ)"; \
		echo "unzip libpynq-5EWC0-2023-v0.2.6.zip -d vendor/"; exit 1; }
