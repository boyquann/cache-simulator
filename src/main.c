#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <limits.h>
#include <inttypes.h>
#include <unistd.h>
#include <stdlib.h>
#include <string.h>

#include "cache.h"
#include "trace.h"

static void usage(const char *prog)
{
	fprintf(stderr, "usage %s -s <set bits> -E <ways> -b <block bytes> -t <trace> [-w wb|wt] [-v]\n", prog);
}

/* Whole string must be a decimal number that fits in unsigned. */
static bool parse_uint(const char *s, unsigned *out)
{
	char *end;

	errno = 0;
	unsigned long v = strtoul(s, &end, 10);
	if (errno != 0 || end == s || *end != '\0' || v > UINT_MAX) {
		return false;
	}
	*out = (unsigned)v;
	return true;
}

int main(int argc, char **argv)
{
	static const char * const result_name[] = { "hit", "miss", "miss eviction" };

	cache_config cfg = {0};
	const char *path = NULL;
	bool have_s = false, have_E= false, have_b = false,  verbose = false;
	int opt;
	while ((opt = getopt(argc, argv, "s:E:b:t:w:v")) != -1) {
		switch(opt) {
			case 's': have_s = parse_uint(optarg, &cfg.s); break;
			case 'E': have_E = parse_uint(optarg, &cfg.E); break;
			case 'b': have_b = parse_uint(optarg, &cfg.b); break;
			case 't': path = optarg; break;
			case 'v': verbose = true; break;
			case 'w':
				  if (strcmp(optarg, "wb") == 0) {
					  cfg.write = POLICY_WB_WA;
				  }
				  else if (strcmp(optarg, "wt") == 0) {
					  cfg.write = POLICY_WT_NWA;
				  }
				  else {
					  usage(argv[0]);
					  return 1;
				  }
				  break;
			default: usage(argv[0]); return 1;
		}
	}

	if (!have_s || !have_E || !have_b || path == NULL) {
		usage(argv[0]);
		return 1;
	}

	FILE *f = fopen(path, "r");
	if (f == NULL) {
		perror(path);
		return 1;
	}

	cache c;
	if (cache_init(&c, cfg) != 0) {
		fprintf(stderr, "invalid cache configuration or out of memory\n");
		fclose(f);
		return 1;
	}

	trace_record rec;
	unsigned long line_no = 0;
	uint64_t accesses = 0, line_refs = 0;
	int rc;

	while ((rc = trace_next(f, &rec, &line_no)) == 1) {
		accesses++;

		uint64_t first = rec.addr >> cfg.b;
		uint64_t last = (rec.addr + rec.size - 1) >> cfg.b;
		uint64_t end = rec.addr + rec.size; /* one past the last byte */
		int passes = (rec.operation == OP_MODIFY) ? 2 : 1;

		for (int p = 0; p < passes; p++) {
			/* L = load, S = store, M = load on pass 0 then store on pass 1 */
			access_type type = (rec.operation == OP_STORE || (rec.operation == OP_MODIFY && p == 1))? ACCESS_STORE : ACCESS_LOAD;
			for (uint64_t line = first; line <= last; line++) {
				/* How many of this access's bytes fall inside this line? */
                		uint64_t line_start = line << cfg.b;
               			uint64_t line_end   = line_start + (1ULL << cfg.b);   /* one past the line */
                		uint64_t lo = rec.addr > line_start ? rec.addr : line_start;
                		uint64_t hi = end < line_end ? end : line_end;

				access_result r = cache_access(&c, line_start, type, hi - lo);
				line_refs++;
				if (verbose) {
					printf("%c %" PRIx64 ",%"PRIu64 " %s\n",
							"LSM"[rec.operation], rec.addr, rec.size, result_name[r]);
				}
			}
		}
	}

	if (rc < 0) {
		fprintf(stderr, "%s:%lu: malformed trace line\n", path, line_no);
		cache_free(&c);
		fclose(f);
		return 2;
	}

	fclose(f);

	printf("accesses=%" PRIu64 " line_refs=%" PRIu64 " hits=%" PRIu64 " misses=%" PRIu64 " evictions=%" PRIu64 " writebacks=%" PRIu64 " bytes_written=%" PRIu64
           " dirty_at_end=%" PRIu64 "\n",
           accesses, line_refs, c.stats.hits, c.stats.misses, c.stats.evictions, c.stats.writebacks, c.stats.bytes_written, cache_dirty_lines(&c));

	cache_free(&c);
	return 0;
}
