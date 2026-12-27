#define CSERIES_ASSERT_ACTION_LOOP
#include "cseries/cseries.h"
#include "memory/rockall_heap.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\memory\\rockall_heap.cpp"

// Only the virtual slots used by the game are identified here.
// The Rockall library itself is external.
class ROCKALL_FRONT_END
{
public:
	virtual bool Delete(void *pointer, int size = -1);
	virtual bool Details(void *pointer, int *size);
	virtual bool KnownArea(void *pointer);
	virtual bool MultipleDelete(int actual, void *pointers[], int size = -1);
	virtual bool MultipleNew(int *actual, void *pointers[], int requested, int size, int *space = NULL, bool zero = false);
	virtual void *New(int size, int *space = NULL, bool zero = false);
	virtual void *Resize(void *pointer, int size, int move, int *space = NULL, bool no_delete = false, bool zero = false);
	virtual bool Verify(void *pointer, int *space = NULL);
	virtual void DeleteAll(bool recycle = true);
	virtual void LockAll();
	virtual bool Truncate(int size = 0);
	virtual void UnlockAll();
	virtual bool Walk(bool *active, void **address, int *space = NULL);
	virtual ~ROCKALL_FRONT_END();
};

inline void *operator new(size_t, void *pointer) noexcept
{
	return pointer;
}

void profile_enter(wchar_t const *name);
void profile_exit(void);

class c_profile_section_scoped
{
public:
	explicit c_profile_section_scoped(wchar_t const *name)
	{
		profile_enter(name);
	}

	~c_profile_section_scoped()
	{
		profile_exit();
	}
};

inline size_t align_address(size_t address, long alignment_bits)
{
	size_t mask = (long)((1ULL << alignment_bits) - 1);

	return (address + mask) & ~mask;
}

inline void *align_pointer(void *pointer, long alignment_bits)
{
	return (void *)align_address((size_t)pointer, alignment_bits);
}

inline void *offset_pointer(void *pointer, long offset)
{
	return (byte *)pointer + offset;
}

inline long pointer_difference(void const *start, void const *end)
{
	return (long)((byte const *)end - (byte const *)start);
}

inline bool pointer_is_aligned(void const *pointer, long alignment_bits)
{
	return ((size_t)pointer & (long)((1ULL << alignment_bits) - 1)) == 0;
}

enum
{
	k_rockall_page_size_bits = 12,
	k_rockall_page_size = 1 << k_rockall_page_size_bits,
	k_rockall_maximum_debug_heap_alignment_bits = 5
};

typedef unsigned long t_pointer_offset;

class c_heap_pointer;

class c_user_pointer
{
public:
	c_heap_pointer *get_heap_pointer()
	{
		return (c_heap_pointer *)offset_pointer(this, -(long)((t_pointer_offset *)this)[-1]);
	}
};

class c_heap_pointer
{
public:
	static long calculate_heap_size(long size, long alignment_bits)
	{
		long maximum_offset = MAX((1ULL << alignment_bits), 2 * sizeof(t_pointer_offset));

		return size + maximum_offset;
	}

	c_heap_pointer(long alignment_bits)
	{
		c_user_pointer *user_pointer;
		long offset;

		match_assert(THIS_FILE, 305, alignment_bits>k_rockall_maximum_debug_heap_alignment_bits);

		user_pointer = get_user_pointer(alignment_bits);
		offset = pointer_difference(this, user_pointer);
		match_assert(THIS_FILE, 310, offset>=sizeof(t_pointer_offset));

		*(t_pointer_offset *)offset_pointer(user_pointer, -(long)sizeof(t_pointer_offset)) = offset;
	}

	c_user_pointer *get_user_pointer(long alignment_bits)
	{
		return (c_user_pointer *)align_pointer(this, alignment_bits);
	}
};

/* ---------- public code */

c_rockall_heap::c_rockall_heap(ROCKALL_FRONT_END *rockall_front_end, bool is_debug_heap) :
	m_rockall_front_end(rockall_front_end),
	m_extant_allocation_count(0),
	m_is_debug_heap(is_debug_heap)
{
	match_assert(THIS_FILE, 341, m_rockall_front_end);
}

c_rockall_heap::~c_rockall_heap()
{
	if (m_rockall_front_end)
	{
		delete m_rockall_front_end;
		m_rockall_front_end = NULL;
	}
}

void *c_rockall_heap::allocate(size_t size)
{
	void *block = NULL;

	match_assert(THIS_FILE, 361, m_rockall_front_end);

	c_profile_section_scoped scope(L"rockall_heap_frontend");

	block = m_rockall_front_end->New((int)size);

	if (!block)
	{
		m_rockall_front_end->Truncate();
		block = m_rockall_front_end->New((int)size);
	}

	if (block)
	{
		m_extant_allocation_count++;
	}

	return block;
}

void c_rockall_heap::deallocate(void *pointer)
{

	match_assert(THIS_FILE, 383, m_rockall_front_end);

	c_profile_section_scoped scope(L"rockall_heap_frontend");

	m_rockall_front_end->Delete(pointer);

	if (pointer)
	{
		m_extant_allocation_count--;
	}
}

void *c_rockall_heap::reallocate(void *pointer, size_t new_size)
{
	void *new_pointer;

	match_assert(THIS_FILE, 400, m_rockall_front_end);

	new_pointer = NULL;

	if (new_size > 0)
	{
		new_pointer = m_rockall_front_end->Resize(pointer, (int)new_size, 1);
	}
	else
	{
		deallocate(pointer);
	}

	if (!pointer && new_pointer)
	{
		m_extant_allocation_count++;
	}

	return new_pointer;
}

bool c_rockall_heap::verify_pointer(void *pointer)
{
	return m_rockall_front_end->Verify(pointer);
}

void *c_rockall_heap::allocate_aligned(long size, long alignment_bits)
{
	void *new_pointer = NULL;

	match_assert(THIS_FILE, 435, alignment_bits>=0);

	if (can_use_default_allocation(alignment_bits))
	{
		long aligned_size = align_allocation_size(size, alignment_bits);

		new_pointer = allocate(aligned_size);
		match_assert(THIS_FILE, 443, pointer_is_aligned(new_pointer, alignment_bits));
	}
	else
	{
		long heap_size = c_heap_pointer::calculate_heap_size(size, alignment_bits);
		void *raw_pointer = allocate(heap_size);

		if (raw_pointer)
		{
			c_heap_pointer *heap_pointer = new (raw_pointer) c_heap_pointer(alignment_bits);
			c_user_pointer *user_pointer = heap_pointer->get_user_pointer(alignment_bits);

			match_assert(THIS_FILE, 455, user_pointer->get_heap_pointer()==heap_pointer);
			new_pointer = user_pointer;
		}

		match_assert(THIS_FILE, 460, pointer_is_aligned(new_pointer, alignment_bits));
	}

	if (new_pointer)
	{
		m_extant_allocation_count++;
	}

	return new_pointer;
}

void *c_rockall_heap::reallocate_aligned(void *pointer, long size, long alignment_bits)
{
	void *new_pointer = NULL;

	if (can_use_default_allocation(alignment_bits))
	{
		long aligned_size = align_allocation_size(size, alignment_bits);

		new_pointer = reallocate(pointer, aligned_size);
		match_assert(THIS_FILE, 483, pointer_is_aligned(new_pointer, alignment_bits));
	}
	else
	{
		if (size > 0)
		{
			if (pointer)
			{
				c_user_pointer *old_user_pointer = (c_user_pointer *)pointer;
				c_heap_pointer *old_heap_pointer = old_user_pointer->get_heap_pointer();
				long new_size = c_heap_pointer::calculate_heap_size(size, alignment_bits);
				c_heap_pointer *new_heap_pointer = (c_heap_pointer *)m_rockall_front_end->Resize(old_heap_pointer, new_size, 0);

				if (new_heap_pointer)
				{
					match_assert(THIS_FILE, 499, new_heap_pointer==old_heap_pointer);
					match_assert(THIS_FILE, 500, new_heap_pointer->get_user_pointer(alignment_bits)==pointer);
					new_pointer = pointer;
				}
				else
				{
					new_pointer = allocate_aligned(size, alignment_bits);

					if (new_pointer)
					{
						csmemcpy(new_pointer, old_user_pointer, size);
						deallocate_aligned(pointer, alignment_bits);
					}
				}
			}
			else
			{
				new_pointer = allocate_aligned(size, alignment_bits);
			}
		}
		else
		{
			deallocate_aligned(pointer, alignment_bits);
		}

		match_assert(THIS_FILE, 524, pointer_is_aligned(new_pointer, alignment_bits));
	}

	if (!pointer && new_pointer)
	{
		m_extant_allocation_count++;
	}

	return new_pointer;
}

void c_rockall_heap::deallocate_aligned(void *pointer, long alignment_bits)
{
	if (pointer)
	{
		if (can_use_default_allocation(alignment_bits))
		{
			deallocate(pointer);
		}
		else
		{
			c_user_pointer *user_pointer = (c_user_pointer *)pointer;
			c_heap_pointer *heap_pointer = user_pointer->get_heap_pointer();

			deallocate(heap_pointer);
		}
	}

	if (pointer)
	{
		m_extant_allocation_count--;
	}
}

bool c_rockall_heap::verify_pointer_aligned(void *pointer)
{
	c_user_pointer *user_pointer = (c_user_pointer *)pointer;

	return m_rockall_front_end->Verify(user_pointer->get_heap_pointer());
}

long c_rockall_heap::get_allocation_size(void *pointer)
{
	int size;

	if (!m_rockall_front_end->Details(pointer, &size))
	{
		size = NONE;
	}

	return size;
}

bool c_rockall_heap::can_use_default_allocation(long alignment_bits) const
{
	return !m_is_debug_heap || alignment_bits <= k_rockall_maximum_debug_heap_alignment_bits;
}

long c_rockall_heap::align_allocation_size(long size, long alignment_bits) const
{
	match_assert(THIS_FILE, 580, can_use_default_allocation(alignment_bits));

	return (long)(m_is_debug_heap ?
		align_address(size, MIN(alignment_bits + 1, k_rockall_maximum_debug_heap_alignment_bits)) :
		align_address(size, alignment_bits));
}

long c_capped_rockall_heap::get_backend_allocation_size() const
{
	return m_allocated_size_tracker;
}

long c_fixed_memory_rockall_heap::get_backend_allocation_size() const
{
	return m_allocated_page_count_tracker * k_rockall_page_size;
}
