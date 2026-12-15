/*
 * PS Vita POSIX compatibility stubs.
 *
 * The Vita's newlib has no processes, user accounts or descriptor
 * duplication. Ruby references these functions; each stub fails the same
 * way the real call would when the feature is unavailable, so Ruby raises
 * a normal exception (Errno::ENOSYS etc.) instead of crashing.
 */
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stddef.h>
#include <pwd.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/stat.h>

#include "vita_compat.h"

int dup2(int oldfd, int newfd)
{
	(void)oldfd; (void)newfd;
	errno = ENOSYS;
	return -1;
}

mode_t umask(mode_t mask)
{
	/* No permission bits on Vita filesystems; report the conventional default. */
	(void)mask;
	return 022;
}

struct passwd *getpwnam(const char *name)
{
	(void)name;
	errno = ENOENT;
	return NULL;
}

void endpwent(void) {}

char *getlogin(void)
{
	errno = ENOSYS;
	return NULL;
}

FILE *popen(const char *command, const char *type)
{
	(void)command; (void)type;
	errno = ENOSYS;
	return NULL;
}

int pclose(FILE *stream)
{
	(void)stream;
	errno = ECHILD;
	return -1;
}

pid_t waitpid(pid_t pid, int *status, int options)
{
	(void)pid; (void)status; (void)options;
	errno = ECHILD;
	return -1;
}

pid_t getppid(void) { return 0; }
pid_t getpgrp(void) { return 0; }
int getpagesize(void) { return 4096; }

int execv(const char *path, char *const argv[])
{
	(void)path; (void)argv;
	errno = ENOSYS;
	return -1;
}

int execl(const char *path, const char *arg, ...)
{
	(void)path; (void)arg;
	errno = ENOSYS;
	return -1;
}

int execle(const char *path, const char *arg, ...)
{
	(void)path; (void)arg;
	errno = ENOSYS;
	return -1;
}
