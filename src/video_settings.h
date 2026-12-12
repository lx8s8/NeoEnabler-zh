/* GPL-3.0-only. ps-patch-system-zh reads the per-game whitelist before
   the game starts. Manual entries are empty files and belong to the user. */
#pragma once
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#ifndef HZ120_DIR
#define HZ120_DIR "/data/user/patches/videoout_120hz"
#endif

/* Only remove markers created here. An existing manual setting always wins.
   Returns 1 for a change, 0 for a no-op and -1 for a failed write. */
static int hz120_sync(const char *tid, int enabled) {
    static const char owner[] = "NeoEnabler-zh\n";
    char path[sizeof HZ120_DIR + 10];
    if (!game_tid(tid)) return -1;
    snprintf(path, sizeof path, HZ120_DIR "/%.9s", tid);
    if (enabled) {
        if (mkdir(HZ120_DIR, 0777) && errno != EEXIST) return -1;
        int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
        if (fd < 0) {
            struct stat st;
            return errno == EEXIST && !stat(path, &st) && S_ISREG(st.st_mode) ? 0 : -1;
        }
        int ok = write(fd, owner, sizeof owner - 1) == (ssize_t)(sizeof owner - 1);
        if (close(fd)) ok = 0;
        if (!ok) { unlink(path); return -1; }
        return 1;
    }

    struct stat st;
    if (stat(path, &st)) return errno == ENOENT ? 0 : -1;
    if (!S_ISREG(st.st_mode) || st.st_size != sizeof owner - 1) return 0;
    int fd = open(path, O_RDONLY);
    if (fd < 0) return -1;
    char buf[sizeof owner];
    ssize_t count = read(fd, buf, sizeof buf);
    close(fd);
    if (count < 0) return -1;
    if (count != (ssize_t)(sizeof owner - 1) || memcmp(buf, owner, sizeof owner - 1)) return 0;
    return unlink(path) ? -1 : 1;
}
