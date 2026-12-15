/* PS Vita POSIX compatibility shims for Ruby 2.5 / mkxp-oneshot.
 * Process-management calls do not exist on the Vita; they fail with ENOSYS/ECHILD. */
#ifndef VITA_COMPAT_H
#define VITA_COMPAT_H
#include <sys/types.h>
#ifdef __cplusplus
extern "C" {
#endif
pid_t waitpid(pid_t pid, int *status, int options);
#ifdef __cplusplus
}
#endif
#endif
