#include <stdlib.h>

#include "cache.h"

#define NUM_SET_OVERFLOW 31
#define BIT_LIMIT 64

/* Pull `width` bits out of x, starting at bit `pos`:
   move the field to the bottom then cut away everything above it.
   This is safe as cache_init guarantees pos < 64 and width < 64. */
static uint64_t field(uint64_t x, unsigned pos, unsigned width)
{
	return (x >> pos) & ((1ULL << width) - 1);
}

int cache_init(cache *c, cache_config cfg)
{
	c->lines = NULL; /* so cache_free is safe even if this fails */

	/* set with no slots is meaningless */
	if (cfg.E == 0) {
		return -1;
	}

	/* keeps S * E below 2^64 */
	if (cfg.s > NUM_SET_OVERFLOW) {
		return -1;
	}

	/* the tag shift must stay below 64 */
	if (cfg.s + cfg.b >= BIT_LIMIT) {
		return -1;
	}

	c->cfg = cfg;
	c->num_sets = 1ULL << cfg.s;
	c->clock = 0;
	c->stats = (cache_stats){0};

	c->lines = calloc(c->num_sets * cfg.E,  sizeof(*c->lines));
	if (c->lines == NULL) {
		return -1;
	}
	return 0;
}

void cache_free(cache *c)
{
	free(c->lines);
	c->lines = NULL;
}

access_result cache_access(cache *c, uint64_t addr)
{
	uint64_t set = field(addr, c->cfg.b, c->cfg.s);
	uint64_t tag = addr >> (c->cfg.b + c->cfg.s);
	cache_line *ways = &c->lines[set * c->cfg.E];

	c->clock++;

	/* Looks for the line; a valid slot holding the tag. */
	for (unsigned w = 0; w < c->cfg.E; w++) {
		if (ways[w].valid && ways[w].tag == tag) {
			ways[w].stamp = c->clock;
			c->stats.hits++;
			return ACCESS_HIT;
		}
	}

	/* 2. Miss. Choose the slot: the first empty one if any,
          otherwise the least recently used (smallest stamp). */
	c->stats.misses++;
	cache_line *victim = &ways[0];

	for (unsigned w = 0; w < c->cfg.E; w++) {
		if (!ways[w].valid) {
			victim = &ways[w];
			break;
		}

		if (ways[w].stamp < victim->stamp) {
			victim = &ways[w];
		}
	}

	access_result result = ACCESS_MISS;
	if (victim->valid) {
		c->stats.evictions++;
		result = ACCESS_MISS_EVICT;
	}

	victim->valid = true;
	victim->tag = tag;
	victim->stamp = c->clock;
	return result;
}
