/*
 * Author: Mike Heffner <mheffner@californiadigital.com>
 *
 * $Id: vdilog.h 3241 2005-06-01 23:05:14Z mheffner $
 */

#ifndef __VDILOG_H__
#define __VDILOG_H__

#ifdef DEBUG

/*
 * Debugging macro definitions.
 * Include full verbosity and include FILE and LINE numbers
 * in the binary.
 */

#define VDI_DEBUG(fmt, args...)					\
	vdi_log(__FILE__, __LINE__, "DEBUG", fmt , ##args)
#define VDI_LOG(fmt, args...) \
	vdi_log(__FILE__, __LINE__, "LOG", fmt , ##args)
#define VDI_VAPI_LOG(ret, fmt, args...) \
	vdi_vapi_log(__FILE__, __LINE__, ret, "LOG", fmt , ##args)

#if DEBUG >= 1
#define VDI_DEBUG1(fmt, args...)					\
	vdi_log(__FILE__, __LINE__, "DEBUG1", fmt , ##args)
#else
#define VDI_DEBUG1(fmt, args...)	EMPTY_MACRO
#endif

#else /* DEBUG */

/*
 * Non-debugging macro definitions.
 * Do not include debug messages at all. For log messages, strip
 * FILE and LINE numbers as to not bloat the binary.
 */

#define	VDI_DEBUG(fmt, args...)		EMPTY_MACRO
#define	VDI_DEBUG1(fmt, args...)	EMPTY_MACRO

#define VDI_LOG(fmt, args...) \
	vdi_log(NULL, -1, "LOG", fmt , ##args)

#define VDI_VAPI_LOG(ret, fmt, args...) \
	vdi_vapi_log(NULL, -1, ret, "LOG", fmt , ##args)


#endif /* !DEBUG */

/* Profiling messages. */
#if defined(WITH_PROFILE) && defined(DEBUG)
#define VDI_PROFILE(fmt, args...) \
	vdi_log(__FILE__, __LINE__, "PROF", fmt , ##args)
#elif defined(WITH_PROFILE)
#define VDI_PROFILE(fmt, args...) \
	vdi_log(NULL, -1, "PROF", fmt , ##args)
#else
#define VDI_PROFILE(fmt, args...)	EMPTY_MACRO
#endif

/* VDI_MSG is defined the same regardless of DEBUG mode */
#define VDI_MSG(fmt, args...) \
	vdi_log(NULL, 0, NULL, fmt , ##args)

#define VDI_VAPI_FAILED(a)	((a) != VAPI_OK)


int vdi_log(const char *file, int line, const char *type,
    const char *fmt, ...);
int vdi_vapi_log(const char *file, int line, VAPI_ret_t errcode,
    const char *type, const char *fmt, ...);

#endif /* !__VDILOG_H__ */
