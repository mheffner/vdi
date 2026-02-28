/* string_validator.h
 *
 * WORK IN PROGRESS
 *
 * String handling for JobID's and the like. User-input verification.
 * $Id: string_validator.h 976 2005-01-24 17:25:29Z mheffner $
 */

#include "uck_config.h"

#define MAX_IDENTIFIER_LENGTH 60
#define VALID_NON_ALNUM_CHARACTER_SET " -~!@#$%^&*()_+=/.,;:[]{}"
#define VALID_FILENAME_CHARACTER_SET  " -_+/."

/* Non-NULL and contains anything */
int is_an_empty_string(char *str) {
	if(str  == NULL) { return TRUE; }
	if(*str == '\0') { return TRUE; }
	return FALSE;
}

int is_alphanum(char c) {
	if((c >= 'a') && (c <= 'z')) { return TRUE; }
	if((c >= 'A') && (c <= 'Z')) { return TRUE; }
	if((c >= '0') && (c <= '9')) { return TRUE; }
	return FALSE;
}

int is_in_character_set(char c, const char *c_set) {
	char *ptr;

	if(is_alphanum(c)) { return TRUE; }
	for(ptr = (char*)c_set; *ptr != '\0'; ptr++) {
		if(c == *ptr)    { return TRUE; }
	}
	
	return FALSE;
}

int is_in_filename_character_set(char c) {
	return is_in_character_set(c, VALID_FILENAME_CHARACTER_SET);
}

int is_in_valid_character_set(char c) {
	return is_in_character_set(c, VALID_NON_ALNUM_CHARACTER_SET);
}

/* char is in [a-zA-Z] */
int starts_with_alphanum(char *str) {
	assert(str != NULL);
	return is_alphanum(*str);
}

/* char is in [a-zA-Z] */
int ends_with_alphanum(char *str) {
	char *ptr;
	
	assert(str != NULL);
	ptr = str + strlen(str) - 1; /* Move to last char */
	
	if((*ptr >= 'a') && (*ptr <= 'z')) { return TRUE; }
	if((*ptr >= 'A') && (*ptr <= 'Z')) { return TRUE; }
	if((*ptr >= '0') && (*ptr <= '9')) { return TRUE; }
	return FALSE;
}

int valid_character_set(char *str) {
	char *ptr;
	
	assert(str != NULL);
	for(ptr = str; *ptr != '\0'; ptr++) {
		if(is_alphanum(*ptr))               { continue; }
		if(is_in_valid_character_set(*ptr)) { continue; }
		return FALSE;
	}
	
	return TRUE;
}


/* Starts with alpha, ends with alphanum. */
int is_valid_identifier_string(char *str)
{
	if(is_an_empty_string(str))             { fprintf(stderr,"1\n"); return FALSE; }
	if(starts_with_alphanum(str) == FALSE)  { fprintf(stderr,"2\n"); return FALSE; }
	if(ends_with_alphanum(str)   == FALSE)  { fprintf(stderr,"3\n"); return FALSE; }
	if(strlen(str) > MAX_IDENTIFIER_LENGTH) { fprintf(stderr,"4\n"); return FALSE; }
	if(valid_character_set(str)  == FALSE)  { fprintf(stderr,"5\n"); return FALSE; }
	
	return TRUE;
}

int is_valid_filename(char *path)
{
	/* XXX */
	return TRUE;
}

