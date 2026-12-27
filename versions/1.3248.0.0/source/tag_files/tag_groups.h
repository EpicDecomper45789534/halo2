#pragma once

struct tag_block
{
	long count;
	long offset_from_base_address;
};

void *tag_block_get_address(tag_block const *block);
