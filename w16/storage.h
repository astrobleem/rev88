#ifndef REV88_STORAGE_H
#define REV88_STORAGE_H

#include "../builds.h"

/* Set defaults first. Failed reads never change the caller's values.
   Preferences use the same BUILD_* result codes as the garage. */
int prefs_read(int *metric, int *muted);
int prefs_write(int metric, int muted);

/* W16 backend for the shared .ENG codec. An old size of zero means
   the caller expects an empty slot. */
int storage_read(const char *path, unsigned char *data, int cap, int *len);
int storage_write(const char *path, const char *tmp, const char *bak,
                  const unsigned char *data, int len,
                  const unsigned char *old, int old_len);

#endif
