#include "emulator_core.h"

int main(int argc, char* argv[])
{
    int error = core_init();
    if (error == 0)
    {
        core_run();
        core_shutdown();
    }

    return error;
}
