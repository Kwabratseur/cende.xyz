# make         build every page into _site
# make data    refresh the Mastodon posts and repository activity in data/
# make serve   and look at it on http://localhost:8000
CC     ?= cc
CLANG  ?= clang
PAGES  := $(notdir $(wildcard pages/*.html))
WASM   := $(patsubst src/wasm/%.c,build/%.wasm,$(wildcard src/wasm/*.c))
WFLAGS := --target=wasm32 -O3 -ffast-math -mbulk-memory -ffreestanding -nostdlib -Wall -Wextra -Wl,--no-entry -Wl,--strip-all

_site: build/site $(WASM) $(wildcard pages/* static/* static/font/* files/* data/*)
	@mkdir -p $@
	build/site pages build static data $@ $(PAGES)
	cp -r files $@/
	@touch $@

build/site: src/site.c content/content.h
	@mkdir -p build
	$(CC) -std=c11 -O2 -Wall -Wextra -Wno-missing-field-initializers -o $@ $<

build/%.wasm: src/wasm/%.c src/wasm/lab.h
	@mkdir -p build
	$(CLANG) $(WFLAGS) -o $@ $<

serve: _site
	python3 -m http.server -d _site

data:
	tools/fetch.sh

clean:
	rm -rf build _site

.PHONY: data serve clean
