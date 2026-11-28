CC      := gcc
CFLAGS  := -std=c11 -Wall -Wextra -pthread -O2 -D_POSIX_C_SOURCE=200809L -Isrc
LDLIBS  := -pthread -lm

SRCS := $(wildcard src/*.c sched/*.c sync/*.c deadlock/*.c mem/*.c run/*.c)
BIN  := minios

.PHONY: all clean test asan tsan

all: $(BIN)

$(BIN): $(SRCS) $(wildcard src/*.h sched/*.h sync/*.h deadlock/*.h mem/*.h run/*.h)
	$(CC) $(CFLAGS) -o $@ $(SRCS) $(LDLIBS)

test: $(BIN)
	@sh tests/run_tests.sh

asan: CFLAGS := $(filter-out -O2,$(CFLAGS)) -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer
asan: LDLIBS += -fsanitize=address,undefined
asan: clean $(BIN)

tsan: CFLAGS := $(filter-out -O2,$(CFLAGS)) -g -O1 -fsanitize=thread
tsan: LDLIBS += -fsanitize=thread
tsan: clean $(BIN)

clean:
	rm -f $(BIN)
