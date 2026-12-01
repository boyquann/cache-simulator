#include <ctype.h>
#include <errno.h>
#include <string.h>
#include <stdlib.h>

#include "trace.h"

#define MAX_LINE 256 /* lackey lines are ~20 chars, anything near this is garbage */

/* Parse one line. Returns 0 if not a data line, -1 if malformed, 1 if a data record */
static int parse_line(const char *s, trace_record *rec)
{
	if (s[0] == '=' || s[0] == '\n' || s[0] == '\0') {
		return 0;	/* Valgrind log line or blank line */
	}

	if (s[0] == 'I') {
		return 0;	/* Instruction fetch: only model data */
	}
	
	if (s[0] != ' ') {
		return -1;	/* a data line starts with exactly one space */
	}

	switch(s[1]) {
		case 'L': rec->operation = OP_LOAD; break;
		case 'S': rec->operation = OP_STORE; break;
		case 'M': rec->operation = OP_MODIFY; break;
		default: return -1;
	}

	if (s[2] != ' ') {
		return -1;
	}

	const char *p = s + 3;
	char *end;

	/* strtoull quietly accepts leading spaces and a minus sign */
	if (!isxdigit((unsigned char)*p)) {
		return -1;
	}

	errno = 0;
	rec->addr = strtoull(p, &end, 16);
	if (errno == ERANGE || *end != ',') {
		return -1;
	}
	
	errno = 0;
	p = end + 1; 
	rec->size = strtoull(p, &end, 10);
	if (errno == ERANGE || rec->size == 0) {
		return -1;
	}

	while (*end == '\r' || *end == '\n') {
		end++;
	}

	return *end == '\0'? 1 : -1;
}

int trace_next(FILE *f, trace_record *rec, unsigned long *line_no)
{
	char buf[MAX_LINE];

	while (fgets(buf, (int)(sizeof(buf)), f) != NULL) {
		(*line_no)++;
		if (strchr(buf, '\n') == NULL && (!feof(f))) {
			return -1;	/* line did not fit in the buffer */
		}
		int r = parse_line(buf, rec);
		if (r != 0) {
			return r;	/* a record (1) or an error (-1) */
		}
	}
	return 0;	/* for end of file */
}
