CC ?= cc
CFLAGS ?= -O2 -g
CPPFLAGS ?=
WARNINGS := -Wall -Wextra -Werror

BIN := enospc-retry
FIXTURES := \
	fixtures/enospc_stdio \
	fixtures/enospc_write

SRC := \
	src/main.c \
	src/cli.c \
	src/supervisor.c \
	src/arch.c \
	src/util.c

OBJ := $(SRC:.c=.o)

.PHONY: all clean smoke integration test

all: $(BIN) $(FIXTURES)

$(BIN): $(OBJ)
	$(CC) $(CFLAGS) $(WARNINGS) $(CPPFLAGS) -o $@ $(OBJ)

src/%.o: src/%.c
	$(CC) $(CFLAGS) $(WARNINGS) $(CPPFLAGS) -std=c11 -Isrc -c $< -o $@

fixtures/%: fixtures/%.c
	@mkdir -p fixtures
	$(CC) $(CFLAGS) $(WARNINGS) $(CPPFLAGS) -std=c11 -o $@ $<

smoke: all
	./$(BIN) --help >/dev/null
	./fixtures/enospc_stdio --help >/dev/null
	./fixtures/enospc_write --help >/dev/null

integration: all
	sh ./tests/integration_linux.sh

test: smoke integration

clean:
	rm -f $(BIN) $(OBJ) $(FIXTURES)
