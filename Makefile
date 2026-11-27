# Firebrat: common tasks. `make test` runs everything that needs no hardware.

ENVS = t-display-s3 t-display-s3-headless esp32s3-headless

.PHONY: test test-native test-js test-py test-hw build flash monitor serve help

help:
	@echo "make test        host tests: C++ imaging core, JS painter/protocol/site/consistency, Python host tool"
	@echo "make test-hw     smoke test against a Firebrat on USB (needs pyserial)"
	@echo "make build       build all three firmware targets"
	@echo "make flash       build and flash t-display-s3"
	@echo "make monitor     USB console (115200)"
	@echo "make serve       preview the website from docs/ at http://localhost:8000/"

test: test-native test-js test-py

test-native:
	pio test -e native

test-js:
	node --test tests/js/*.test.mjs

test-py:
	python3 -m unittest discover -s tests/py

test-hw:
	python3 -m unittest discover -s tests/hw -v

build:
	pio run $(addprefix -e ,$(ENVS))

flash:
	pio run -e t-display-s3 -t upload

monitor:
	pio device monitor

serve:
	cd docs && python3 -m http.server 8000
