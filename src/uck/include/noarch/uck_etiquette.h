#ifndef __UCK_ETIQUETTE_H__
#define __UCK_ETIQUETTE_H__

# ifndef WITHOUT_ETIQUETTE

/*
 * uck_etiquette_use:
 *
 * 	This function provides a minimum level of signal handling to prevent
 * 	an application from being terminated accidentally by the user or
 * 	terminated abnormally by an internal error. The signal is caught and
 * 	an informative message is displayed on the console prior to
 * 	termination.
 */
int uck_etiquette_use(void);

/*
 * uck_etiquette_exit:
 *
 * 	This function displays a friendly error message before exiting. This
 * 	is useful when an internal error is caught and further execution is
 * 	not possible.
 */
void uck_etiquette_exit(const char *fmt, ...) __attribute__ ((noreturn));

# else /* !WITHOUT_ETIQUETTE */

static inline int
uck_etiquette_use(void)
{
	return 0;
}

static inline void
uck_etiquette_exit(const char *fmt __attribute__ ((unused)), ...)
{
	return;
}

# endif /* !WITHOUT_ETIQUETTE */

#endif /* __UCK_ETIQUETTE_H__ */
