#ifndef __VECTOR_TREE_H__
#define __VECTOR_TREE_H__

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/array.h"

/* ---------- types */

struct vector_tree_node
{
	long vector_index;
	long small_child;
	long equal_child;
	long large_child;
};

struct vector_tree
{
	long root_node_index;
	struct dynamic_array nodes;
	short component_count;
	void *user_data;
	void const *(*get_vector)(void *user_data, long vector_index);
	long (*compare_component)(void *user_data, void const *vector0, void const *vector1, short component_index);
};

/* ---------- prototypes */

void vector_tree_new(struct vector_tree *tree, short component_count, void *user_data,
	void const *(*get_vector)(void *, long), long (*compare_component)(void *, void const *, void const *, short));
void vector_tree_delete(struct vector_tree *tree);
boolean vector_tree_find(struct vector_tree *tree, void const *vector, struct vector_tree_node **index_reference);

#endif
