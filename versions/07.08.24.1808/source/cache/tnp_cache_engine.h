#ifndef __TNP_CACHE_ENGINE_H__
#define __TNP_CACHE_ENGINE_H__
#pragma once

/* "Tray and Play": the game runs from the disc while a process of its own, TnPCacheEngine.exe, copies the files to the hard disk.
   The client of that process is a library of Microsoft in halo2.exe (0x7fe200 to 0x804000); only what the game calls is declared here.
   The library has no names, all of them are ours. */

/* ---------- types */

class c_tnp_cache_engine
{
public:
	/* how many files have been moved to their place since the start */
	long get_moved_file_count(void);

	long get_cache_directory(wchar_t **out_directory);
	long get_source_directory(wchar_t **out_directory);
	long add_bytes_copied(__int64 byte_count);
	long file_copy_done(void);
	long get_percent_done(long *out_percent);

	/* the files of the disc in the order in which they are to be copied */
	long get_next_file(wchar_t *out_file_name);
	long skip_next_file(void);

	/* where a file is on the disc; compressed ones have another extension there */
	long get_source_path(wchar_t *out_path, wchar_t const *path, unsigned int path_length);
	long get_file_size(wchar_t const *file_name, long *out_size_high, unsigned long *out_size);
	long move_file(wchar_t const *source_path, wchar_t const *destination_path);

private:
	wchar_t m_cache_directory[260];
	wchar_t m_source_directory[260];
	byte m_unknown410[0x344];
};

/* ---------- globals */

extern c_tnp_cache_engine g_tnp_cache_engine;

#endif // __TNP_CACHE_ENGINE_H__
