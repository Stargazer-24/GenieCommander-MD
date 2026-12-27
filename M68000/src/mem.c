# include "mem.h"

# define RAM_START_ADDR 0xFF0300

void *g_next_free_ptr;

void *align_pointer(void *ptr)
{
    return ((u32)ptr & 1) ? ((u8*)ptr + 1) : ptr;
}

void *get_free_buffer()
{
    return g_next_free_ptr;
}

void *push_memory(u16 size)
{
    void * ptr = g_next_free_ptr;
    if (size & 1)
        size++;
    u16 *p_size = (u16*)g_next_free_ptr + size / 2;
    *p_size++ = size;
    g_next_free_ptr = p_size;

    return ptr;
}

void pop_memory()
{
    if (g_next_free_ptr == (void*)RAM_START_ADDR)
        return;
    u16 size = *((u16*)g_next_free_ptr - 1);
    g_next_free_ptr = (u8*)g_next_free_ptr - (size + sizeof(u16));
}

void init_memory()
{
    g_next_free_ptr = (void *)RAM_START_ADDR;
}
