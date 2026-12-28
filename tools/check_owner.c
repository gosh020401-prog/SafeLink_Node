#include "arbitration.h"
#include <assert.h>
#include <stdio.h>

int main(void)
{
    host_id_t host;
    packet_t out;
    packet_t can = {.len = 1, .cmd = RELAY_CMD, .seq = 21};
    packet_t pi = {.len = 1, .cmd = RELAY_CMD, .seq = 32};
    for (int level = 0; level <= 1; ++level)
    {
        can.payload[0] = level;
        pi.payload[0] = 1 - level;
        for (int first = 0; first <= 1; ++first)
        {
            assert(arbitration_submit(first ? HOST_STM : HOST_RASPBERRY_PI, first ? &can : &pi));
            assert(arbitration_submit(first ? HOST_RASPBERRY_PI : HOST_STM, first ? &pi : &can));
            assert(arbitration_select(&host, &out, true, true));
            assert(host == HOST_STM && out.seq == can.seq && out.payload[0] == level);
            assert(!arbitration_select(&host, &out, true, true));
            printf("PASS first=%s CAN=%d Pi=%d selected=CAN pending=empty\n", first ? "CAN" : "Pi", level, 1-level);
        }
    }
    assert(arbitration_submit(HOST_RASPBERRY_PI, &pi));
    assert(!arbitration_select(&host, &out, true, true));
    assert(!arbitration_select(&host, &out, false, true));
    puts("PASS blocked Pi discarded at takeover");
    assert(arbitration_submit(HOST_RASPBERRY_PI, &pi));
    assert(arbitration_select(&host, &out, false, true));
    assert(host == HOST_RASPBERRY_PI && out.seq == pi.seq);
    puts("PASS fresh Pi command");
    assert(arbitration_submit(HOST_STM, &can));
    assert(!arbitration_select(&host, &out, false, false));
    assert(!arbitration_select(&host, &out, true, false));
    puts("PASS offline and no stale command");
    return 0;
}
