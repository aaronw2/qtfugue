/*************************************************************************
 *  TinyFugue - programmable mud client
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* The terminal program's side of engine/tfqt.h: what the engine asks of
 * the program around it. */

#include "tfconfig.h"
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <signal.h>
#ifdef __APPLE__
# include <mach-o/dyld.h>	/* _NSGetExecutablePath() */
#endif
#include "port.h"
#include "tf.h"
#include "util.h"
#include "pattern.h"
#include "search.h"
#include "tfio.h"
#include "variable.h"
#include "output.h"	/* dobell() */
#include "signals.h"	/* close_all() */
#include "tfqt.h"

long tfq_pid(void)
{
    return (long)getpid();
}

void tfq_hostname(char *buf, int size)
{
    if (gethostname(buf, size - 1) < 0) *buf = '\0';
    buf[size - 1] = '\0';	/* gethostname() might not terminate */
}

const char *find_libdir(void)
{
    static const char *const places[] = { "tf-lib", "../share/qtfugue/tf-lib" };
    static char dir[PATH_MAX + 64];
    char exe[PATH_MAX + 1], *slash;
    struct stat st;
    int i, n;

#ifdef __APPLE__
    uint32_t size = sizeof(exe);
    if (_NSGetExecutablePath(exe, &size) != 0) return NULL;
#else
    if ((n = readlink("/proc/self/exe", exe, sizeof(exe) - 1)) <= 0)
	return NULL;
    exe[n] = '\0';
#endif
    if (!(slash = strrchr(exe, '/'))) return NULL;
    *slash = '\0';
    for (i = 0; i < 2; i++) {
	n = snprintf(dir, sizeof(dir), "%s/%s/stdlib.tf", exe, places[i]);
	if (n >= (int)sizeof(dir) || stat(dir, &st) < 0) continue;
	dir[n - strlen("/stdlib.tf")] = '\0';
	return dir;
    }
    return NULL;
}

int tfq_utf8(void)
{
    return utf8mode;
}

/* Only the Qt program shows worlds by themselves, or keeps logins. */
void tfq_world_event(const char *world, int event)
{
}

/* /play: there is no Qt here to play sounds.  Run the user's %sound_player
 * on the file in %sound_dir, one at a time and without a shell; beep if they
 * aren't set. */
static pid_t player = -1;

static int is_playing(void)
{
    if (player > 0 && waitpid(player, NULL, WNOHANG) != 0) player = -1;
    return player > 0;
}

int tfq_play(const char *name, int volume)
{
    const char *command = getvar("sound_player"), *dir = getvar("sound_dir");
    static char path[PATH_MAX + 1], words[1024];
    char *argv[18], *p;
    struct stat st;
    int argc = 0, fd;

    if (!command || !*command || !dir || !*dir) {
	dobell(1);
	return 1;
    }
    snprintf(words, sizeof(words), "%s", command);
    for (p = strtok(words, " "); p && argc < 16; p = strtok(NULL, " "))
	argv[argc++] = p;
    if (!argc) return 0;
    if (snprintf(path, sizeof(path), "%s/%s", expand_filename(dir), name) >=
	(int)sizeof(path) || stat(path, &st) < 0 || !S_ISREG(st.st_mode))
    {
	eprintf("there is no sound %s in %s", name, dir);
	return 0;
    }
    argv[argc++] = path;
    argv[argc] = NULL;
    if (is_playing()) return 1;		/* let it finish */

    if ((player = fork()) < 0) {
	eprintf("fork: %s", strerror(errno));
	return 0;
    }
    if (player == 0) {
	setsid();
	if ((fd = open("/dev/null", O_RDWR)) >= 0) {
	    dup2(fd, 0);
	    dup2(fd, 1);
	    dup2(fd, 2);
	}
	close_all();
	execvp(argv[0], argv);
	_exit(127);
    }
    return 1;
}

void tfq_stop_sounds(void)
{
    if (is_playing()) kill(-player, SIGTERM);
}

int tfq_credentials(const char *world, const char **character, const char **pass)
{
    return 0;
}
