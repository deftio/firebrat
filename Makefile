# Firebrat: common tasks. `make test` runs everything that needs no hardware.

ENVS = t-display-s3 t-display-s3-headless esp32s3-headless

.PHONY: test test-native test-js test-py test-hw build flash monitor serve release-images site-images version help

help:
	@echo "make test        host tests: C++ imaging core, JS painter/protocol/site/consistency, Python host tool"
	@echo "make version     write VERSION into the README, website, llms.txt (tools/version.py)"
	@echo "make test-hw     smoke test against a Firebrat on USB (needs pyserial)"
	@echo "make build       build all three firmware targets"
	@echo "make flash       build and flash t-display-s3"
	@echo "make monitor     USB console (115200)"
	@echo "make serve       preview the website from docs/ at http://localhost:8000/"
	@echo "make release-images  dist/: upgrade image (keeps WiFi + settings) and full image (fresh install)"
	@echo "make site-images firmware for the website's Flash page: docs/firmware/ and its manifest (tools/site_images.py)"

test: test-native test-js test-py

test-native:
	pio test -e native

test-js:
	node --test tests/js/*.test.mjs

test-py:
	python3 -m unittest discover -s tests/py
	python3 tools/site_images.py --check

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

# Release images for the t-display-s3 build, in dist/ with SHA-256 sums.
#   -upgrade.bin  the app only. Flash at 0x10000. Keeps saved WiFi and settings (NVS at 0x9000 is untouched).
#   -full.bin     bootloader + partitions + app, merged. Flash at 0x0 on a new board. merge_bin pads the gaps
#                 with 0xFF, so this image ERASES NVS (saved WiFi and settings). Never use it to upgrade.
VERSION = $(shell cat VERSION)
BUILD = .pio/build/t-display-s3
BOOT_APP0 = $(HOME)/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin
release-images:
	pio run -e t-display-s3
	mkdir -p dist
	cp $(BUILD)/firmware.bin dist/firebrat-v$(VERSION)-t-display-s3-upgrade.bin
	pio pkg exec --package tool-esptoolpy -- esptool.py --chip esp32s3 merge_bin \
	  -o dist/firebrat-v$(VERSION)-t-display-s3-full.bin --flash_mode dio --flash_freq 80m --flash_size 16MB \
	  0x0 $(BUILD)/bootloader.bin 0x8000 $(BUILD)/partitions.bin 0xe000 $(BOOT_APP0) 0x10000 $(BUILD)/firmware.bin
	python3 tools/notices.py dist/firebrat-v$(VERSION)-LICENSES.txt
	cd dist && shasum -a 256 firebrat-v$(VERSION)-t-display-s3-upgrade.bin firebrat-v$(VERSION)-t-display-s3-full.bin firebrat-v$(VERSION)-LICENSES.txt > firebrat-v$(VERSION)-SHA256SUMS.txt
	@cat dist/firebrat-v$(VERSION)-SHA256SUMS.txt

# The Flash page's image: the same full image as the release's, for the boards Firebrat has run on.
site-images:
	pio run -e t-display-s3
	python3 tools/site_images.py

version:
	python3 tools/version.py
