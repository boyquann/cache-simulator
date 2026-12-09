#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "cache.h"

static cache make(unsigned s, unsigned E, unsigned b, write_policy w)
{
    cache c;
    cache_config cfg = { .s = s, .E = E, .b = b, .write = w };
    if (cache_init(&c, cfg) != 0) {
        fprintf(stderr, "init failed\n");
        exit(1);
    }
    return c;
}

/* LRU trace: 200, 207, 72, 136 on S=4 E=2 B=16. */
static void test_lru(void)
{
    cache c = make(2, 2, 4, POLICY_WB_WA);
    assert(cache_access(&c, 200, ACCESS_LOAD, 1) == ACCESS_MISS);
    assert(cache_access(&c, 207, ACCESS_LOAD, 1) == ACCESS_HIT);
    assert(cache_access(&c, 72,  ACCESS_LOAD, 1) == ACCESS_MISS);
    assert(cache_access(&c, 136, ACCESS_LOAD, 1) == ACCESS_MISS_EVICT);
    assert(c.stats.hits == 1 && c.stats.misses == 3 && c.stats.evictions == 1);
    assert(c.lines[0].tag == 2 && c.lines[0].stamp == 4);
    assert(c.lines[1].tag == 1 && c.lines[1].stamp == 3);
    cache_free(&c);
}

/* S 0,4 / L 40,4 / L 0,4 on S=4 E=1 B=16 */
static void test_store_then_conflict(void)
{
    cache wb = make(2, 1, 4, POLICY_WB_WA);
    assert(cache_access(&wb, 0x00, ACCESS_STORE, 4) == ACCESS_MISS);       /* line 0 loaded, dirty */
    assert(cache_access(&wb, 0x40, ACCESS_LOAD,  4) == ACCESS_MISS_EVICT); /* dirty line 0 out     */
    assert(cache_access(&wb, 0x00, ACCESS_LOAD,  4) == ACCESS_MISS_EVICT); /* clean line 4 out     */
    assert(wb.stats.hits == 0 && wb.stats.misses == 3 && wb.stats.evictions == 2);
    assert(wb.stats.writebacks == 1 && wb.stats.bytes_written == 16);
    cache_free(&wb);

    cache wt = make(2, 1, 4, POLICY_WT_NWA);
    assert(cache_access(&wt, 0x00, ACCESS_STORE, 4) == ACCESS_MISS);       /* not loaded, 4 B down */
    assert(cache_access(&wt, 0x40, ACCESS_LOAD,  4) == ACCESS_MISS);       /* empty slot           */
    assert(cache_access(&wt, 0x00, ACCESS_LOAD,  4) == ACCESS_MISS_EVICT); /* clean, nothing sent  */
    assert(wt.stats.hits == 0 && wt.stats.misses == 3 && wt.stats.evictions == 1);
    assert(wt.stats.writebacks == 0 && wt.stats.bytes_written == 4);
    cache_free(&wt);
}

/* S 0,4 / L 0,4: case where the hit and miss counts differ. */
static void test_write_then_read(void)
{
    cache wb = make(2, 1, 4, POLICY_WB_WA);
    assert(cache_access(&wb, 0x00, ACCESS_STORE, 4) == ACCESS_MISS);
    assert(cache_access(&wb, 0x00, ACCESS_LOAD,  4) == ACCESS_HIT);
    assert(cache_dirty_lines(&wb) == 1 && wb.stats.bytes_written == 0);
    cache_free(&wb);

    cache wt = make(2, 1, 4, POLICY_WT_NWA);
    assert(cache_access(&wt, 0x00, ACCESS_STORE, 4) == ACCESS_MISS);
    assert(cache_access(&wt, 0x00, ACCESS_LOAD,  4) == ACCESS_MISS);
    assert(cache_dirty_lines(&wt) == 0 && wt.stats.bytes_written == 4);
    cache_free(&wt);
}

static void test_bad_policy(void)
{
    cache c;
    cache_config cfg = { .s = 2, .E = 1, .b = 4, .write = (write_policy)7 };
    assert(cache_init(&c, cfg) == -1);
    cache_free(&c);          /* safe: cache_init set c.lines = NULL first */
}

int main(void)
{
    test_lru();
    test_store_then_conflict();
    test_write_then_read();
    test_bad_policy();
    puts("ok");
    return 0;
}
