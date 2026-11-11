CC:= gcc
STD:= -std=c17
WARN:= -Wall -Wextra -Wpedantic -Werror -Wconversion -Wshadow
DEBUG := -O0 -g -fsanitize=address,undefined -fno-omit-frame-pointer
INC:= -Isrc

CORE  := src/cache.c
HDRS  := src/cache.h

msim : src/main.c $(CORE) $(HDRS)
	$(CC) $(STD) $(WARN) -O2 -DNDEBUG $(INC)  $(filter %.c,$^) -o $@

test_cache : tests/test_cache.c $(CORE) $(HDRS)
	$(CC) $(STD) $(WARN) $(DEBUG) $(INC) $(filter %c,$^) -o $@

test : test_cache
	./test_cache

clean :
	rm -rf msim test_cache

.PHONY : test clean


