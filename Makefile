NODE ?= node
CORE := Sources/HexCore/HexCore.c
HEADER := Sources/HexCore/include/HexCore.h
MAP := Sources/HexCore/map.inc
ROSTER := Sources/HexCore/WestRoster.inc
DATA := $(MAP) $(ROSTER) Sources/HexCore/WestGroups.def Sources/HexCore/Western.inc \
	Sources/HexCore/Battles.inc Sources/HexCore/Operations.inc
CFLAGS := -std=c11 -Wall -Wextra -Werror -ISources/HexCore/include
WASM_CC ?= $(firstword $(wildcard /opt/homebrew/opt/llvm/bin/clang) clang)
WASM_LD ?= $(firstword $(shell command -v wasm-ld) $(wildcard $(HOME)/.rustup/toolchains/*/lib/rustlib/*/bin/gcc-ld/wasm-ld) wasm-ld)
CACHE ?= .cache
SCALE ?= 32
JPEG ?= dist/Western-Front-print.jpg

.PHONY: all mac web sim playtest check test browser history check-web print geography
all: mac web playtest battles

.build dist:
	mkdir -p $@

$(ROSTER): $(MAP) tools/west.c tools/WestUnits.def | .build
	$(CC) $(CFLAGS) -O2 tools/west.c -o .build/west
	.build/west > .build/WestRoster.inc && mv .build/WestRoster.inc $@

mac: $(DATA)
	swift build -c release --scratch-path .build/swift
	sh tools/macos.sh

.build/hexsim: $(CORE) $(HEADER) $(DATA) Sources/HexSim/main.c Sources/HexSim/Trace.h Sources/HexSim/Battles.h | .build
	$(CC) $(CFLAGS) -O2 $(CORE) Sources/HexSim/main.c -o $@

sim: .build/hexsim

.PHONY: battles
battles: sim web | dist
	.build/hexsim battles linked > dist/battles-linked.csv
	.build/hexsim battles fresh > dist/battles-fresh.csv
	.build/hexsim battles hold > dist/battles-hold.csv
	.build/hexsim battles report > dist/HexWar-Results.html
	zip -q -j dist/HexWar-Battles.zip dist/HexWar-Battles.html dist/HexWar-Results.html dist/battles-linked.csv dist/battles-fresh.csv dist/battles-hold.csv BATTLES.md LICENSE

playtest: sim | dist
	.build/hexsim all all 1 > dist/playtests.csv
	.build/hexsim west all 1 all > dist/western-campaign.csv
	.build/hexsim west roster > dist/starting-positions.csv

history: sim
	mkdir -p dist/history
	cd dist/history && ../../.build/hexsim west trace > balanced-run.csv

check: playtest
	$(CC) $(CFLAGS) -O1 -g -fsanitize=address,undefined $(CORE) tests/orders.c -o .build/orders
	.build/orders

test: check
	swift test --scratch-path .build/swift

# WebAssembly is the only target using JavaScript. Both browser views use
# the map arrays from the same C module. No browser is needed for printing.
board.js: tools/web_board.c tools/art.h tools/art.inc $(MAP) | .build
	$(CC) $(CFLAGS) -O2 tools/web_board.c -o .build/web-board
	.build/web-board > $@

dist/hexcore.wasm: Makefile $(CORE) $(HEADER) $(DATA) | .build dist
	$(WASM_CC) --target=wasm32 -std=c11 -ffreestanding -fno-builtin -Oz -ISources/HexCore/include -c $(CORE) -o .build/wasm.o
	$(WASM_LD) --no-entry --export-memory --strip-all --export-all .build/wasm.o -o $@

web: board.js dist/hexcore.wasm
	$(CC) $(CFLAGS) tools/pack_web.c -o .build/pack-web
	.build/pack-web

check-web: web sim
	$(NODE) tests/verify.js
	$(NODE) tests/parity.js .build/hexsim

browser: battles
	$(NODE) tests/wasm_browser.js

print: tools/print_map.c tools/art.h tools/art.inc $(MAP) | .build dist
	$(CC) $(CFLAGS) -O2 tools/print_map.c -o .build/print_map $$(pkg-config --cflags --libs cairo libjpeg) -lm
	.build/print_map $(SCALE) "$(JPEG)"

include tools/geography.mk
