/* Internal timezone-file replacement, shared with dvobjs system tests.
 * Copyright (C) 2026 FMSoft. SPDX-License-Identifier: LGPL-3.0-or-later */
#ifndef PURC_DVOBJS_TIMEZONE_FILE_H
#define PURC_DVOBJS_TIMEZONE_FILE_H

#include "purc/purc-helpers.h"
#include "purc/purc-errors.h"

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <time.h>

/* Empty TZ is libc's UTC selection; bound other expressions without
 * excluding POSIX rules or absolute zonefile paths. */
static inline bool pcdvobjs_valid_timezone_expression(const char *value)
{
    size_t n = strnlen(value, PATH_MAX + 1);
    if (n > PATH_MAX)
        return false;
    for (size_t i = 0; i < n; ++i) {
        unsigned char ch = (unsigned char)value[i];
        if (ch < 0x20 || ch == 0x7f || ch == '=')
            return false;
    }
    return true;
}

/* The target must already be validated. Stage beside the destination so
 * rename is atomic; a private directory prevents temporary-link races. */
static inline int pcdvobjs_replace_timezone_link(const char *target,
        const char *destination)
{
    char staging[PATH_MAX + 1];
    char linkpath[PATH_MAX + 1];
    int n = snprintf(staging, sizeof(staging), "%s.XXXXXX", destination);
    if (n < 0 || (size_t)n + sizeof("/localtime") > sizeof(linkpath)) {
        errno = ENAMETOOLONG;
        return -1;
    }
    if (!mkdtemp(staging))
        return -1;
    snprintf(linkpath, sizeof(linkpath), "%s/localtime", staging);
    if (symlink(target, linkpath) || rename(linkpath, destination)) {
        int saved_errno = errno;
        if (unlink(linkpath) && errno != ENOENT)
            purc_log_error("cannot remove timezone staging link: %s\n", strerror(errno));
        if (rmdir(staging))
            purc_log_error("cannot remove timezone staging directory: %s\n", strerror(errno));
        errno = saved_errno;
        return -1;
    }
    if (rmdir(staging))
        purc_log_error("timezone committed but staging cleanup failed: %s\n", strerror(errno));
    return 0;
}

/* Keep the public setter's errno mapping covered without writing /etc. */
static inline int pcdvobjs_timezone_error(int error)
{
    switch (error) {
    case ENOMEM: return PURC_ERROR_OUT_OF_MEMORY;
    case EINVAL: return PURC_ERROR_INVALID_VALUE;
    case EACCES:
    case EPERM: return PURC_ERROR_ACCESS_DENIED;
    default: return PURC_ERROR_BAD_SYSTEM_CALL;
    }
}

/* Shared transaction used by the setter and tests with a private destination.
 * A NULL destination means a process-only change. Inputs are validated by the
 * setter; no environment-controlled production path override is provided. */
static inline int pcdvobjs_commit_timezone(const char *expression,
        const char *zonefile, const char *destination)
{
    const char *old_tz = getenv("TZ");
    char *saved_tz = NULL;
    if (destination && old_tz && !(saved_tz = strdup(old_tz))) {
        errno = ENOMEM;
        return -1;
    }
    if (setenv("TZ", expression, 1)) {
        int saved_errno = errno;
        free(saved_tz);
        errno = saved_errno;
        return -1;
    }
    if (destination && pcdvobjs_replace_timezone_link(zonefile, destination)) {
        int saved_errno = errno;
        int restored = saved_tz ? setenv("TZ", saved_tz, 1) : unsetenv("TZ");
        if (restored) {
            int restore_errno = errno;
            purc_log_error("timezone commit failed (errno=%d); restore also failed (errno=%d).\n",
                    saved_errno, restore_errno);
        }
        free(saved_tz);
        tzset();
        errno = saved_errno;
        return -1;
    }
    free(saved_tz);
    tzset();
    return 0;
}

#endif
