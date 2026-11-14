/* The device tools include "core.h" as if it sat next to them (they are built with -Iengine). This forwarder
 * lets an editor or any tool resolve that include without knowing the build flags; the real header is unchanged. */
#include "../../engine/core.h"
