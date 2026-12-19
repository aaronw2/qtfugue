/*************************************************************************
 *  TinyFugue - programmable mud client
 *
 *  TinyFugue (aka "tf") is protected under the terms of the GNU
 *  General Public License.  See the file "COPYING" for details.
 ************************************************************************/

/* The terminal program's side of engine/tfqt.h: what the engine asks of
 * the program around it. */

#include "tfconfig.h"
#include "port.h"
#include "tf.h"
#include "util.h"
#include "pattern.h"
#include "search.h"
#include "tfio.h"
#include "variable.h"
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

int tfq_utf8(void)
{
    return utf8mode;
}

/* Only the Qt program shows worlds by themselves, or keeps logins. */
void tfq_world_event(const char *world, int event)
{
}

int tfq_credentials(const char *world, const char **character, const char **pass)
{
    return 0;
}
