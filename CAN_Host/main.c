#include "main.h"
#include "can_host.h"

int main(void)
{
    if (mx_system_init() == SYSTEM_OK)
    {
        can_host_run();
    }
    for (;;)
    {
        /* Remain silent on initialization failure. */
    }
}
