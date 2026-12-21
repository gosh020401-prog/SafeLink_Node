#include "ring_buffer.h"

// init 에는 head와 tail 0으로 만들기

//is_empty 에는 비었는지 확인

// is_full 에는 찼는지 확인

void ring_buffer_init(ring_buffer_t *rb)
{
    rb->head = 0;
    rb->tail = 0;
}

bool ring_buffer_is_empty(const ring_buffer_t *rb)
{
    if (rb->head == rb->tail)
        return true;
    else
        return false;
}

bool ring_buffer_is_full(const ring_buffer_t *rb)
{
    if (rb->tail == (rb->head + 1) % RING_BUFFER_SIZE)
        return true;
    else
        return false;
}

bool ring_buffer_push(ring_buffer_t *rb, uint8_t data)
{
    if (ring_buffer_is_full(rb))
        return false;
    rb->buffer[rb->head] = data;
    rb->head = (rb->head + 1) % RING_BUFFER_SIZE;
    return true;
}

bool ring_buffer_pop(ring_buffer_t *rb, uint8_t *data)
{
    if (ring_buffer_is_empty(rb))
    {
        return false;
    }

    *data = rb->buffer[rb->tail];
    rb->tail = (rb->tail + 1) % RING_BUFFER_SIZE;
    return true;
}