#ifndef __HAVOK_ARRAY_H__
#define __HAVOK_ARRAY_H__
#pragma once

/* The growing arrays of the physics engine, as far as the game uses them. */

/* ---------- headers */

#include "cseries/cseries.h"

/* ---------- constants */

enum
{
	k_havok_memory_class_array = 0x12
};

/* ---------- types */

class hkArrayMemory
{
public:
	virtual ~hkArrayMemory();
	virtual void slot08();
	virtual void slot10();
	virtual void slot18();
	virtual void *chunkAllocate(long numBytes, long memoryClass);
	virtual void chunkFree(void *p, long numBytes, long memoryClass);
	virtual void slot30();
	virtual void getStatSynopsis(void *statistics);
};

/* ---------- globals */

extern hkArrayMemory *g_visibility_query_memory;

/* ---------- inlines */

template<typename T>
inline void hkDeallocateChunk(T *chunk, long count, long memory_class)
{
	g_visibility_query_memory->chunkFree(chunk, count * (long)sizeof(T), memory_class);
}

/* ---------- types */

class hkArrayUtil
{
public:
	static void reserve(void *array, long capacity, long element_size);
	static void reserve_more(void *array, long element_size);
};

template<typename T>
class hkArray
{
public:
	enum
	{
		k_dont_deallocate_flag = 0x80000000,
		k_capacity_mask = 0x7FFFFFFF
	};

	hkArray() :
		m_data(NULL),
		m_size(0),
		m_capacity_and_flags(k_dont_deallocate_flag)
	{
	}

	~hkArray()
	{
		if (m_capacity_and_flags >= 0)
		{
			hkDeallocateChunk(m_data, getCapacity(), k_havok_memory_class_array);
		}
	}

	static void *operator new(size_t size)
	{
		return g_visibility_query_memory->chunkAllocate((long)size, k_havok_memory_class_array);
	}

	static void operator delete(void *array)
	{
		g_visibility_query_memory->chunkFree(array, (long)sizeof(hkArray), k_havok_memory_class_array);
	}

	long getSize() const
	{
		return m_size;
	}

	long getCapacity() const
	{
		return m_capacity_and_flags & k_capacity_mask;
	}

	T &operator[](long index)
	{
		return m_data[index];
	}

	T const &operator[](long index) const
	{
		return m_data[index];
	}

	void clear()
	{
		m_size = 0;
	}

	void removeAt(long index)
	{
		m_size--;
		m_data[index] = m_data[m_size];
	}

	void removeAtAndCopy(long index)
	{
		m_size--;
		for (long i = index; i < m_size; i++)
		{
			m_data[i] = m_data[i + 1];
		}
	}

	void setSize(long size, T const &fill)
	{
		long const old_size = m_size;
		if (size > old_size)
		{
			if (getCapacity() < size)
			{
				long const doubled_capacity = 2 * getCapacity();
				hkArrayUtil::reserve(this, size < doubled_capacity ? doubled_capacity : size, (long)sizeof(T));
			}
			for (long i = old_size; i < size; i++)
			{
				m_data[i] = fill;
			}
		}
		m_size = size;
	}

	void setSize(long size)
	{
		if (getCapacity() < size)
		{
			hkArrayUtil::reserve(this, size < 2 * getCapacity() ? 2 * getCapacity() : size, (long)sizeof(T));
		}
		m_size = size;
	}

	void reserveExactly(long capacity)
	{
		if (getCapacity() < capacity)
		{
			hkArrayUtil::reserve(this, capacity, (long)sizeof(T));
		}
	}

	T &expandOne()
	{
		if (m_size == getCapacity())
		{
			hkArrayUtil::reserve_more(this, (long)sizeof(T));
		}
		return m_data[m_size++];
	}

	T *expandBy(long count)
	{
		long const old_size = m_size;
		long const size = old_size + count;
		if (getCapacity() < size)
		{
			long const doubled_capacity = 2 * getCapacity();
			hkArrayUtil::reserve(this, size < doubled_capacity ? doubled_capacity : size, (long)sizeof(T));
		}
		m_size = size;
		return m_data + old_size;
	}

	void pushBack(T const &element)
	{
		if (m_size == getCapacity())
		{
			hkArrayUtil::reserve_more(this, (long)sizeof(T));
		}
		m_data[m_size++] = element;
	}

protected:
	hkArray(T *data, long size, long capacity_and_flags) :
		m_data(data),
		m_size(size),
		m_capacity_and_flags(capacity_and_flags)
	{
	}

	T *m_data;
	long m_size;
	long m_capacity_and_flags;
};

template<typename T, long k_capacity>
class hkInplaceArray : public hkArray<T>
{
public:
	hkInplaceArray(long size = 0) :
		hkArray<T>(m_storage, size, k_capacity | hkArray<T>::k_dont_deallocate_flag)
	{
	}

private:
	T m_storage[k_capacity];
};

#endif // __HAVOK_ARRAY_H__
