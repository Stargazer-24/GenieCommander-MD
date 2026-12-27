# ifndef _MEM_H_
# define _MEM_H_

# include <types.h>

void init_memory();

void *align_pointer(void *ptr);
void *get_free_buffer();
void *push_memory(u16 size);
void pop_memory();

# endif /* _MEMORY_H_ */
