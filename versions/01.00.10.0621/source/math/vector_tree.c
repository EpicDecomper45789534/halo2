/*
VECTOR_TREE.C
*/

/* ---------- headers */

#include "cseries/cseries.h"
#include "math/vector_tree.h"

/* ---------- constants */

#ifdef SAPIEN_BUILD
#define THIS_FILE "d:\\p4\\halo1\\source\\math\\vector_tree.c"
#else
#define THIS_FILE "math\\vector_tree.c"
#endif

/* ---------- prototypes */

static boolean vectors_equal(struct vector_tree *tree, void const *vector0, void const *vector1, short component_index);
static void vector_tree_add_node(struct vector_tree *tree, struct vector_tree_node **index_reference);

/* ---------- public code */

void vector_tree_new(
	struct vector_tree *tree,
	short component_count,
	void *user_data,
	void const *(*get_vector)(void *, long),
	long (*compare_component)(void *, void const *, void const *, short))
{
	match_assert(THIS_FILE, 41, tree);
	match_assert(THIS_FILE, 42, get_vector);
	match_assert(THIS_FILE, 43, compare_component);
	match_assert(THIS_FILE, 44, component_count>0);

	dynamic_array_new(&tree->nodes, sizeof(struct vector_tree_node));
	tree->root_node_index = NONE;
	tree->component_count = component_count;
	tree->user_data = user_data;
	tree->get_vector = get_vector;
	tree->compare_component = compare_component;
}

void vector_tree_delete(struct vector_tree *tree)
{
	dynamic_array_delete(&tree->nodes);
}

/* ---------- private code */

static boolean vectors_equal(
	struct vector_tree *tree,
	void const *vector0,
	void const *vector1,
	short component_index)
{
	for (; component_index < tree->component_count; component_index++)
	{
		if (tree->compare_component(tree->user_data, vector0, vector1, component_index))
		{
			return FALSE;
		}
	}

	return TRUE;
}

static void vector_tree_add_node(struct vector_tree *tree, struct vector_tree_node **index_reference)
{
	long node_index = dynamic_array_add_element(&tree->nodes);

	if (node_index != NONE)
	{
		struct vector_tree_node *node = DYNAMIC_ARRAY_GET_ELEMENT(&tree->nodes, node_index, struct vector_tree_node);

		node->small_child = NONE;
		node->equal_child = NONE;
		node->large_child = NONE;
		*index_reference = node;
	}
	else
	{
		*index_reference = NULL;
	}
}

boolean vector_tree_find(struct vector_tree *tree, void const *vector, struct vector_tree_node **index_reference)
{
	long *node_reference = &tree->root_node_index;
	short component_index = 0;

	match_assert(THIS_FILE, 72, tree);
	match_assert(THIS_FILE, 73, vector);
	match_assert(THIS_FILE, 74, index_reference);

	while (*node_reference != NONE)
	{
		struct vector_tree_node *node = DYNAMIC_ARRAY_GET_ELEMENT(&tree->nodes, *node_reference, struct vector_tree_node);
		void const *node_vector = tree->get_vector(tree->user_data, node->vector_index);
		long comparison = tree->compare_component(tree->user_data, vector, node_vector, component_index);

		if (comparison < 0)
		{
			node_reference = &node->small_child;
		}
		else if (comparison > 0)
		{
			node_reference = &node->large_child;
		}
		else
		{
			component_index++;
			if (vectors_equal(tree, vector, node_vector, component_index))
			{
				*index_reference = node;

				return TRUE;
			}

			node_reference = &node->equal_child;
		}
	}

	*node_reference = tree->nodes.count;
	vector_tree_add_node(tree, index_reference);

	return FALSE;
}
