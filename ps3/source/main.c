#include <ppu-types.h>
#include <sys/process.h>
#include <sysutil/sysutil.h>
#include <io/pad.h>
#include <stdio.h>
#include <unistd.h>

SYS_PROCESS_PARAM(1001, 0x100000);

static volatile int running = 1;

static void exit_callback(u64 status, u64 param, void *userdata)
{
    (void)param;
    (void)userdata;
    if (status == SYSUTIL_EXIT_GAME)
        running = 0;
}

int main(void)
{
    padInfo pads;
    padData data;

    sysUtilRegisterCallback(SYSUTIL_EVENT_SLOT0, exit_callback, NULL);
    ioPadInit(7);

    /* Native GameOS bootstrap: wait for XMB exit or CROSS on a connected pad.
       The RSX desktop renderer is a separate milestone; this target deliberately
       validates the real PPU/SELF/PKG launch path first. */
    while (running) {
        sysUtilCheckCallback();
        ioPadGetInfo(&pads);
        for (int i = 0; i < MAX_PADS; ++i) {
            if (!pads.status[i])
                continue;
            if (ioPadGetData(i, &data) == 0 && data.BTN_CROSS)
                running = 0;
        }
        usleep(16000);
    }

    sysUtilUnregisterCallback(SYSUTIL_EVENT_SLOT0);
    return 0;
}
