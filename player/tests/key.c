/* key.c - press keys as a user would: key CODE [QUALIFIER], both in hex.
 * key 18 80 is right Amiga O; key 69 holds the right mouse button down at
 * the top of the screen, over the first menu. */
#include <stdlib.h>
#include <string.h>
#include <devices/input.h>
#include <devices/inputevent.h>
#include <exec/io.h>
#include <proto/exec.h>

int main(int argc, char **argv)
{
    struct MsgPort *port = CreateMsgPort();
    struct IOStdReq *r = (struct IOStdReq *)CreateIORequest(port, sizeof(*r));
    struct InputEvent e;
    int up, mouse;

    if (argc < 2 || !r || OpenDevice("input.device", 0, (struct IORequest *)r, 0))
        return 10;
    mouse = strtol(argv[1], NULL, 16) == IECODE_RBUTTON;
    for (up = 0; up < 2; up++) {
        memset(&e, 0, sizeof(e));
        e.ie_Class = IECLASS_RAWKEY;
        e.ie_Code = strtol(argv[1], NULL, 16) | (up ? IECODE_UP_PREFIX : 0);
        e.ie_Qualifier = argc > 2 ? strtol(argv[2], NULL, 16) : 0;
        if (mouse) {                    /* first the way there, then down */
            e.ie_Class = IECLASS_RAWMOUSE;
            e.ie_Code = up ? IECODE_RBUTTON : IECODE_NOBUTTON;
            e.ie_Qualifier = IEQUALIFIER_RELATIVEMOUSE
                             | (up ? IEQUALIFIER_RBUTTON : 0);
            e.ie_X = up ? 30 : -2000;
            e.ie_Y = up ? 2 : -2000;
        }
        r->io_Command = IND_WRITEEVENT;
        r->io_Data = &e;
        r->io_Length = sizeof(e);
        DoIO((struct IORequest *)r);
    }
    CloseDevice((struct IORequest *)r);
    DeleteIORequest((struct IORequest *)r);
    DeleteMsgPort(port);
    return 0;
}
