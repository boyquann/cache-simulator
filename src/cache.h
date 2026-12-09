#ifndef CACHE_H
#define CACHE_H

#include <stdbool.h>
#include <stdint.h>

/* WB_WA is initialised to 0 so a zero-initialised config defaults to  WB_WA */
typedef enum {
	POLICY_WB_WA = 0, /* write-back + write-allocate */
	POLICY_WT_NWA,    /* write-through + no-write-allocate */
} write_policy;

/* Kind of access this is, from the cache's point of view */
typedef enum { ACCESS_LOAD, ACCESS_STORE } access_type;

/* How the cache is shaped: Sizes are stored as bit counts as the address split works in bits: 
 * Number of sets (S) = 2^s sets, Bytes per line (B) = 2^b bytes. */
typedef struct {
	unsigned s; /* index bits: number of sets S = 2^s */
	unsigned E; /* ways: slots per set */
	unsigned b; /* offset bits: bytes per line B = 2^b */
	write_policy write; 
} cache_config;

/* One slot. No data bytes: the simulator only tracks WHICH line is
   where, not its contents. */
typedef struct {
	bool valid; /* does this slot hold a line yet? */
	bool dirty; /* determines whether a line has been written to if loaded */
	uint64_t tag; /* which of the competing lines it holds */
	uint64_t stamp; /* when it was last used (for LRU) */
} cache_line;

typedef struct {
	uint64_t hits;
	uint64_t misses;
	uint64_t evictions;
	uint64_t writebacks; /* number of dirty lines evicted */
	uint64_t bytes_written; /* bytes sent to "the next level" */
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
	ACCESS_MISS,/* missed; filled an empty slot, or a NWA store which filled nothing */
	ACCESS_MISS_EVICT, /* missed; every number of lines removed from the cache for a free slot */
} access_result;

int cache_init(cache *c, cache_config cfg); /* 0 for OK, -1 for bad config or no memory */
void cache_free(cache *c);

/* addr: any byte in the line. bytes: how many bytes of THIS line the
   access touches (only used to count write-through traffic). */
access_result cache_access(cache *c, uint64_t addr, access_type type, uint64_t bytes);

/* dirty lines still in the cache: writes not yet sent down. */
uint64_t cache_dirty_lines(const cache *c);

#endif /* cache.h */
