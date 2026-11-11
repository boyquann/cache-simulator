#include <assert.h>
#include <stdio.h>

#include "cache.h"

int main(void)
{
	cache c;
	cache_config cfg = { .s = 2, .E = 2, .b = 4 };
	if (cache_init(&c, cfg) != 0) {
		fprintf(stderr, "cache_init failed\n");
		return 1;
	}

	assert(cache_access(&c, 200) == ACCESS_MISS);
	assert(cache_access(&c, 207) == ACCESS_HIT);
	assert(cache_access(&c, 72) == ACCESS_MISS);
	assert(cache_access(&c, 136) == ACCESS_MISS_EVICT);

	assert(c.stats.hits == 1 && c.stats.misses == 3 && c.stats.evictions == 1);
	assert(c.lines[1].tag == 1 && c.lines[1].stamp == 3);
	assert(c.lines[0].tag == 2 && c.lines[0].stamp == 4);

	cache_free(&c);
	puts("ok");
	return 0;
}
