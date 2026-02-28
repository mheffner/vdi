/*
 * $Id: uck_string.h 4292 2005-08-16 01:15:35Z mheffner $
 */

#ifndef __UCK_STRING_H__
#define __UCK_STRING_H__

#include <ctypes.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uck_ioutils.h>

/* decides between strlen() and the max length specified */
static inline size_t
uck_strnlen(const char *s, size_t max_len)
{
	size_t len;
	const char* p;
	
	for(len=0, p = s; len < max_len && '\0' != *p; len++, p++); 
	
	return len;
}

static inline char *
uck_strncpy(char *dest, const char *src, size_t n)
{

	dest = strncpy(dest, src, n);
	dest[n - 1] = '\0';

	return dest;
}

static inline char *
uck_strdup(const char *s)
{

	return strdup(s);
}

static inline char *
uck_strndup(const char *s, size_t n)
{
	size_t len;
	char *ret;

	len = uck_strnlen(s, n);

	ret = malloc(len + 1);

	if (NULL == ret){
		errno = ENOMEM;
		goto exit;
	}

	uck_strncpy(ret, s, len + 1);

exit:
	return ret;
}

/*
 * Read a NULL terminated string of unknown size from a file. Requires
 * a maximum length to read in the case that the string in the file was
 * not NULL terminated
 */
static inline ssize_t 
uck_strnread(int fd, const char* dest, size_t max_len)
{
	size_t i;
	char *ch;
	ssize_t n;
	
	ch = (char *) dest;
	*ch = 'a';
	/* read character stream one byte at a time */
	for (i = 0; i<max_len; i++, ch++){
		n = read(fd, ch, sizeof(*ch));
		
		/* On EOF truncate the string */
		if(0 == n || *ch == '\0')
			break;

		/* if not EOF then it had better have read a char */
		if(0 > n || (ssize_t)sizeof(*ch) > n ){
			*ch = '\0';
			return -1;
		}
	}

	/* Make sure the string is null terminated */
	*ch = '\0';
	
	return i;
}

/*
 * Unbuffered write a NULL terminated string to a file, including the 
 * NULL char. Prevents common bug of write(fd, str, strlen(str));
 */
static inline ssize_t
uck_strnwrite(int fd, const char* src, size_t max_len)
{
	size_t n;
	ssize_t wr1, wr2;
	char null_ch;
	
	/* determine the size of the string to write */
	n = uck_strnlen(src, max_len);

	/* write the string */
	if(0 > (wr1 = uck_writen(fd, src, n)))
		goto STR_ERR;

	/* write the NULL */
	null_ch = '\0';
	if(0 > (wr2 = uck_writen(fd, &null_ch, sizeof(null_ch))))
		goto STR_ERR;

	return wr1+wr2;

STR_ERR:
	return -1;
}

/*
 * Trim any chars in 'trim_chars' off the beginning and end of 'str'.
 *
 * Works in-place on 'str'.
 */
static inline char *
uck_strtrim(char *str, const char *trim_chars)
{
	size_t len;
	char *cp;

	len = strlen(str);

	for (cp = str; *cp != '\0' && strchr(trim_chars, *cp) != NULL; cp++);

	if (cp != str)
		memmove(str, cp, len - (cp - str) + 1);

	len -= (cp - str);

	if (len == 0)
		return str;

	for (cp = str + len - 1; strchr(trim_chars, *cp) != NULL &&
		 cp >= str; cp--)
		*cp = '\0';

	return str;
}

/* Appends a number and a string to a an existing buffer with max
 * length of 'i'. Each successful call adds a comma seperation from
 * any previous string in the buffer.
 *
 * Result always is \0 terminated.
 */
static inline void
uck_num_str_cat(char *buf, int buf_len, long i, char *str)
{
  	char buf2[BUFSIZ];

	assert(buf != NULL);
	assert(buf_len > 0);

	if (buf[0] == '\0') {
		snprintf(buf2, sizeof(buf2), "%ld %s", i, str);
	} else {
		snprintf(buf2, sizeof(buf2), "%s, %ld %s", buf, i, str);
	}
	strncpy(buf, buf2, buf_len);
}

/* Non-zero variant of the above. Only write for non-zero. */
static inline void
uck_num_str_cat_nz(char *buf, int buf_len, long i, char *str)
{
	if (i > 0) {
		uck_num_str_cat(buf, buf_len, i, str);
	}
}

/* inplace string reverse of a buffer of size buf_len */
static inline void
uck_strnrev(char *buf, int buf_len)
{
	char *fp, *rp, tmp;

	if (buf_len <= 0)
		return;

	for(fp = buf, rp = buf + buf_len - 1; fp < rp; rp--, fp++) {
		tmp = *fp;
		*fp = *rp;
		*rp = tmp;
	}
}

/*
 * Return a char ** argv array of the elements from cmd.
 *
 * If dupptrs is set, call strdup() on the elements, else they
 * are just set from cmd (NOTE: cmd will have NIL's set within
 * it).
 *
 * XXX: Doesn't handle arguments with spaces (i.e., in quotes).
 */
static inline char **
uck_string_to_argv(char *cmd, uck_bool_t dupptrs)
{
	int count, i;
	char *cp, *ptr;
	char **args;

	/* count number of elements */
	for (i = 0, count = 0; i < (int)strlen(cmd); i++)
		if (cmd[i] == ' ')
			count++;

	/* NULL */
	count++;

	args = (char **)malloc(sizeof(char *) * count);
	if (args == NULL)
		return NULL;

	for (cp = strtok_r(cmd, " ", &ptr), i = 0;
	     cp != NULL;
	     cp = strtok_r(NULL, " ", &ptr), i++) {
		if (dupptrs)
			args[i] = strdup(cp);
		else
			args[i] = cp;
	}
	args[i] = NULL;

	return args;
}

#endif /* !__UCK_STRING_H__ */
