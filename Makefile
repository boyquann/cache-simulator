CC:= gcc
STD:= -std=c17
WARN:= -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow
DEBUG := -O0 -g -fsanitize=address,undefined -fno-omit-frame-pointer
INC:= -Isrc

CORE  := src/cache.c src/trace.c
HDRS  := src/cache.h src/trace.h

msim : src/main.c $(CORE) $(HDRS)
	$(CC) $(STD) $(WARN) -O2 -DNDEBUG $(INC)  $(filter %.c,$^) -o $@

test_cache : tests/test_cache.c $(CORE) $(HDRS)
	$(CC) $(STD) $(WARN) $(DEBUG) $(INC) $(filter %c,$^) -o $@

test : test_cache msim
	./test_cache
	./msim -s 2 -E 1 -b 4 -t tests/directed/walk.trace | diff - tests/directed/walk.expected
	zcat tests/real/hello.lackey.gz | ./msim -s 6 -E 8 -b 6 -t /dev/stdin | grep -q 'misses=1479 '
	@echo "all tests passed"

clean :
	rm -rf msim test_cache

.PHONY : test clean


