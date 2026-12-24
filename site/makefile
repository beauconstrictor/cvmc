IN   := site/
OUT  := build/
VARS :=

.PHONY: all
all:
	@./all

.PHONY: clean
clean:
	rm -rf "$(OUT)"

.PHONY: run
run: all
	@python -m http.server -d "$(OUT)/html/"
