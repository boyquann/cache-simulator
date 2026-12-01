#ifndef TRACE_H
#define TRACE_H

#include <stdint.h>
#include <stdio.h>

typedef enum { OP_LOAD, OP_STORE, OP_MODIFY } trace_op;

/* One data access from the trace: " L 1fff000160,8" */
typedef struct {
	trace_op operation;
	uint64_t addr;	/* first byte touched */
	uint64_t size;	/* number of bytes >= 1 */
} trace_record;

/* Read the next data access from f into *rec.
   Returns 1 = got a record, 0 = end of file, -1 = malformed line.
   Skips instruction fetches ("I ...") and Valgrind log lines ("==...").
   *line_no counts lines read, so errors can say where they happened. */
int trace_next(FILE *f, trace_record *rec, unsigned long *line_no);

#endif /* trace.h */
