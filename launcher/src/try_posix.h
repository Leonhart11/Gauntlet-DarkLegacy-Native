/* the platform's part of "Try the controls" (trywin.c) for Linux and Mac; plat_linux.c and plat_headless.c take it in. The memory is a file
 * without a name, which the game opens through its own copy of the descriptor; the system frees it with its last user. */
#include <sys/mman.h>
#ifdef __APPLE__
static int memory_file(void) {                               /* a file in the user's own temporary folder, without its name again at once */
    char t[1024]; const char *d = getenv("TMPDIR"); snprintf(t, sizeof t, "%s/gauntlet-tryout-XXXXXX", d ? d : "/tmp");
    int fd = mkstemp(t); if (fd >= 0) { unlink(t); fcntl(fd, F_SETFD, FD_CLOEXEC); } return fd;
}
#define OWN_FD "/dev/fd/%d"
#else
#include <sys/prctl.h>
static int memory_file(void) { return memfd_create("gauntlet-tryout", MFD_CLOEXEC); }
#define OWN_FD "/proc/self/fd/%d"
#endif
static pid_t t_pid; static int t_fd = -1, t_size; static void *t_mem;
void *plat_try_memory(int size) {
    plat_try_end();
    if ((t_fd = memory_file()) < 0 || ftruncate(t_fd, size)) { plat_try_end(); return NULL; }
    t_mem = mmap(NULL, (size_t)size, PROT_READ | PROT_WRITE, MAP_SHARED, t_fd, 0); if (t_mem == MAP_FAILED) { t_mem = NULL; plat_try_end(); return NULL; }
    t_size = size; return t_mem;
}
int plat_try_run(const char *exe, const char *cwd, char *err, int cap) {
    char name[40]; snprintf(name, sizeof name, OWN_FD, t_fd); pid_t me = getpid();
    if (access(exe, X_OK)) { snprintf(err, (size_t)cap, "Couldn't start the game (%s).", strerror(errno)); return 0; }
    t_pid = fork(); if (t_pid < 0) { t_pid = 0; snprintf(err, (size_t)cap, "Couldn't start the game (%s).", strerror(errno)); return 0; }
    if (t_pid == 0) {
        setsid();
#ifndef __APPLE__                                             /* it never outlives the launcher; on a Mac the game looks itself (win_core.c) */
        prctl(PR_SET_PDEATHSIG, SIGKILL);
#endif
        if (getppid() != me) _exit(1);
        fcntl(t_fd, F_SETFD, 0); int z = open("/dev/null", O_RDWR); if (z >= 0) { dup2(z, 0); dup2(z, 1); dup2(z, 2); }
        if (!chdir(cwd)) execl(exe, exe, "-tryout", name, (char *)NULL);
        _exit(1); }
    return 1;
}
int plat_try_alive(int *code) {
    int st; if (!t_pid) return 0;
    if (waitpid(t_pid, &st, WNOHANG) != t_pid) return 1;
    *code = WIFEXITED(st) ? WEXITSTATUS(st) : -1; t_pid = 0; return 0;
}
void plat_try_end(void) {
    if (t_pid) { kill(t_pid, SIGKILL); waitpid(t_pid, NULL, 0); t_pid = 0; }
    if (t_mem) munmap(t_mem, (size_t)t_size); t_mem = NULL; if (t_fd >= 0) close(t_fd); t_fd = -1;
}
