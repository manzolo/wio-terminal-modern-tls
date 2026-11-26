# Wio Terminal modern-TLS Wi-Fi firmware: build on Linux, flash, verify.
.PHONY: help setup build flash restore-official test check-public clean
help: ## this list
	@grep -E '^[a-z-]+:.*## ' $(MAKEFILE_LIST) | sed 's/:.*## /\t/' | column -t -s "$$(printf '\t')"
setup: ## download and verify sources, SDK, toolchain and Mbed TLS into ./work
	scripts/setup.sh
build: ## build the three firmware images into work/firmware/images
	scripts/build.sh
flash: ## write the built images to the Wio Terminal (asks for confirmation)
	scripts/flash.sh
restore-official: ## write Seeed's stock 2.1.3 Wi-Fi firmware back
	scripts/flash.sh --official
test: ## unit tests of the example code on the PC
	@mkdir -p work/tests
	g++ -std=c++17 -Wall -Wextra -Iexamples/ham-dashboard tests/test_time.cpp -o work/tests/test_time && work/tests/test_time
	cd tests && g++ -std=c++17 -Wall -Wextra -I../examples/ham-dashboard test_hamqsl.cpp -o ../work/tests/test_hamqsl && ../work/tests/test_hamqsl
	python3 -I tests/test_gen_channels.py
check-public: ## refuse to publish private words listed in .check-public.local
	scripts/check-public.sh
clean: ## remove ./work (downloads included)
	rm -rf work
