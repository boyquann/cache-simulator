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

	/* Check write policy */
	if (cfg.write != POLICY_WB_WA && cfg.write != POLICY_WT_NWA) {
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

access_result cache_access(cache *c, uint64_t addr, access_type type, uint64_t bytes)
{
	const bool store = (type == ACCESS_STORE);
	const bool wt = (c->cfg.write == POLICY_WT_NWA);

	uint64_t set = field(addr, c->cfg.b, c->cfg.s);
	uint64_t tag = addr >> (c->cfg.b + c->cfg.s);
	cache_line *ways = &c->lines[set * c->cfg.E];

	c->clock++;

	/* Write through: goes straight to next level regardless of hit or miss */
	if (store && wt) {
		c->stats.bytes_written += bytes;
	}

	/* Looks for the line; a valid slot holding the tag. */
	for (unsigned w = 0; w < c->cfg.E; w++) {
		if (ways[w].valid && ways[w].tag == tag) {
			if (store && !wt) {
				ways[w].dirty = true; /* WB: the copy is now newer than memory */
			}
			ways[w].stamp = c->clock;
			c->stats.hits++;
			return ACCESS_HIT;
		}
	}

	/* Miss. Choose the slot: the first empty one if any,
          otherwise the least recently used (smallest stamp). */
	c->stats.misses++;

	 /* No-write-allocate: a store miss leaves the cache untouched. */
	if (store && wt) {
		return ACCESS_MISS;
	}

	/* Choose the slot: first empty way, otherwise least recently used. */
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

	 /* Evict, writing the old line back if it was modified. */
	access_result result = ACCESS_MISS;
	if (victim->valid) {
		if (victim->dirty) {
			c->stats.writebacks++;
			c->stats.bytes_written += 1ULL << c->cfg.b; /* the whole line */
		}

		c->stats.evictions++;
		result = ACCESS_MISS_EVICT;
	}

   	 /* Fill. Under WB + WA, a store miss loads the line then writes it. */
	victim->valid = true;
	victim->tag = tag;
	victim->stamp = c->clock;
	victim->dirty = store && !wt;
	return result;
}

uint64_t cache_dirty_lines(const cache *c) {
	uint64_t n = 0;
	uint64_t total = c->num_sets * c->cfg.E;
	for (uint64_t i = 0; i < total; i++) {
		if (c->lines[i].valid && c->lines[i].dirty) {
			n++;
		}
	}

	return n;
}
