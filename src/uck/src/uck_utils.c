/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 */

#include <ctypes.h>
__RCSID("$Id: uck_utils.c 2214 2005-04-13 01:39:51Z jruscio $");

#include <stdio.h>

#include <uck_ioutils.h>
#include <uck_utils.h>


#define HEX_DUMP_WIDTH	16	/* Byte width */

/*
 * Print a hex dump of start --> start+len. Useful for debugging
 * purposes. Output is made to resemble bvi(1) without ASCII character
 * dump.
 */
void
uck_hexdump(int fd, void *start, size_t len)
{
	size_t i;
	unsigned char *buf;

	fdprintf(fd, "\n\t<begin hex dump %p --> %p>",
	    start, (char *)start + len);

	for (i = 0, buf = (char *)start; i < len; i++) {
		if ((i % HEX_DUMP_WIDTH) == 0)
			fdprintf(fd, "\n%8.8lx ", (unsigned long)i);

		fdprintf(fd, " %2.2x", buf[i]);
	}

	fdprintf(fd, "\n\t<end hex dump>\n");
}

