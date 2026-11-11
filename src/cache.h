#ifndef CACHE_H
#define CACHE_H

#include <stdbool.h>
#include <stdint.h>

/* How the cache is shaped: Sizes are stored as bit counts as the address split works in bits: 
 * Number of sets (S) = 2^s sets, Bytes per line (B) = 2^b bytes. */
typedef struct {
	unsigned s; /* index bits: number of sets S = 2^s */
	unsigned E; /* ways: slots per set */
	unsigned b; /* offset bits: bytes per line B = 2^b */
} cache_config;

/* One slot. No data bytes: the simulator only tracks WHICH line is
   where, not its contents. */
typedef struct {
	bool valid; /* does this slot hold a line yet? */
	uint64_t tag; /* which of the competing lines it holds */
	uint64_t stamp; /* when it was last used (for LRU) */
} cache_line;

typedef struct {
	uint64_t hits;
	uint64_t misses;
	uint64_t evictions;
} cache_stats;

typedef struct {
	cache_config cfg;
	uint64_t num_sets; /* S, worked out once from cfg.s */
	cache_line  *lines;     /* all S * E slots in one flat array */
	uint64_t clock; /* ticks once per access; gives stamps */
	cache_stats stats;
} cache;

/* What one access did. MISS and MISS_EVICT are separate so that
   tests can check evictions access by access, not only in total. */
typedef enum {
	ACCESS_HIT,
	ACCESS_MISS,
	ACCESS_MISS_EVICT,
} access_result;

int cache_init(cache *c, cache_config cfg); /* 0 for OK, -1 for bad config or no memory */
void cache_free(cache *c);
access_result cache_access(cache *c, uint64_t addr); /* addr = any byte in the line */

#endif /* cache.h */
