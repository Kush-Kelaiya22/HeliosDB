/**
 * @file    test_disktree.c
 * @brief   Unit tests for DiskTree node and bucket header layout/serialization.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2027-01-02 00:44:36 +05:30
 * @version 0.1.0
 */

#include "test_util.h"
#include <storage/disktree.h>

#include <string.h>

static int test_layout_and_alignment(void)
{
	EXPECT(sizeof(dt_node_t) == DT_NODE_SIZE);
	EXPECT(sizeof(bt_header_t) == DT_NODE_SIZE);
	EXPECT(alignof(bt_header_t) == DT_NODE_SIZE);
	return PASS;
}

static int test_node_init_leaf(void)
{
	dt_node_t node;
	EXPECT(dt_node_init(&node, dt_node_leaf_t, 5, 2) == DT_OK);
	EXPECT(node.node_id == 5);
	EXPECT(node.parent_id == 2);
	EXPECT(node.type == dt_node_leaf_t);
	EXPECT(node.key_count == 0);
	EXPECT(node.flags == 0);
	EXPECT(node.node_leaf_t.prev == DT_INVALID_NODE_ID);
	EXPECT(node.node_leaf_t.next == DT_INVALID_NODE_ID);
	return PASS;
}

static int test_node_init_internal(void)
{
	dt_node_t node;
	EXPECT(dt_node_init(&node, dt_node_internal_t, 7, 1) == DT_OK);
	EXPECT(node.node_id == 7);
	EXPECT(node.parent_id == 1);
	EXPECT(node.type == dt_node_internal_t);
	EXPECT(node.key_count == 0);
	EXPECT(node.flags == 0);
	return PASS;
}

static int test_node_init_root(void)
{
	dt_node_t node;
	EXPECT(dt_node_init(&node, dt_node_root_t, 0, DT_INVALID_NODE_ID) == DT_OK);
	EXPECT(node.type == dt_node_root_t);
	EXPECT((node.flags & DT_FLAG_ROOT_LEAF) != 0);
	EXPECT(node.node_leaf_t.prev == DT_INVALID_NODE_ID);
	EXPECT(node.node_leaf_t.next == DT_INVALID_NODE_ID);
	return PASS;
}

static int test_node_init_errors(void)
{
	dt_node_t node;
	EXPECT(dt_node_init(NULL, dt_node_leaf_t, 0, DT_INVALID_NODE_ID) == DT_ERR_NULL);
	EXPECT(dt_node_init(&node, (dt_node_type_t)99, 0, DT_INVALID_NODE_ID) == DT_ERR_INVALID_TYPE);
	return PASS;
}

static int test_node_roundtrip_empty_leaf(void)
{
	uint8_t buf[DT_NODE_SIZE];
	dt_node_t src;
	dt_node_t dst;

	EXPECT(dt_node_init(&src, dt_node_leaf_t, 10, 3) == DT_OK);
	EXPECT(dt_node_serialize(&src, buf) == DT_OK);
	EXPECT(dt_node_deserialize(buf, &dst) == DT_OK);
	EXPECT(dst.node_id == 10 && dst.parent_id == 3);
	EXPECT(dst.type == dt_node_leaf_t && dst.key_count == 0);
	EXPECT(dst.node_leaf_t.prev == DT_INVALID_NODE_ID);
	EXPECT(dst.node_leaf_t.next == DT_INVALID_NODE_ID);
	return PASS;
}

static int test_node_roundtrip_full_leaf(void)
{
	uint8_t buf[DT_NODE_SIZE];
	dt_node_t src;
	dt_node_t dst;

	EXPECT(dt_node_init(&src, dt_node_leaf_t, 11, 4) == DT_OK);
	src.node_leaf_t.prev = 9;
	src.node_leaf_t.next = 12;
	src.key_count = DT_MAX_KEYS;
	for (uint16_t i = 0; i < DT_MAX_KEYS; i++)
	{
		src.node_leaf_t.keys[i] = 1000ULL + ((uint64_t)i * 7ULL);
		src.node_leaf_t.r_id[i] = ((uint64_t)(i + 1) << 16) | (uint64_t)(i * 3);
	}

	EXPECT(dt_node_serialize(&src, buf) == DT_OK);
	EXPECT(dt_node_deserialize(buf, &dst) == DT_OK);
	EXPECT(dst.node_leaf_t.prev == 9 && dst.node_leaf_t.next == 12);
	EXPECT(dst.key_count == DT_MAX_KEYS);
	for (uint16_t i = 0; i < DT_MAX_KEYS; i++)
	{
		EXPECT(dst.node_leaf_t.keys[i] == src.node_leaf_t.keys[i]);
		EXPECT(dst.node_leaf_t.r_id[i] == src.node_leaf_t.r_id[i]);
	}
	return PASS;
}

static int test_node_roundtrip_full_internal(void)
{
	uint8_t buf[DT_NODE_SIZE];
	dt_node_t src;
	dt_node_t dst;

	EXPECT(dt_node_init(&src, dt_node_internal_t, 2, DT_INVALID_NODE_ID) == DT_OK);
	src.key_count = DT_MAX_KEYS;
	for (uint16_t i = 0; i < DT_MAX_KEYS; i++)
	{
		src.node_internal_t.keys[i] = 5000ULL + ((uint64_t)i * 10ULL);
	}
	for (uint16_t i = 0; i < DT_MAX_CHILD; i++)
	{
		src.node_internal_t.child[i] = 200ULL + (uint64_t)i;
	}

	EXPECT(dt_node_serialize(&src, buf) == DT_OK);
	for (size_t i = 26; i < 32; i++)
	{
		EXPECT(buf[i] == 0);
	}
	for (size_t i = 504; i < 512; i++)
	{
		EXPECT(buf[i] == 0);
	}

	EXPECT(dt_node_deserialize(buf, &dst) == DT_OK);
	EXPECT(dst.type == dt_node_internal_t && dst.key_count == DT_MAX_KEYS);
	for (uint16_t i = 0; i < DT_MAX_KEYS; i++)
	{
		EXPECT(dst.node_internal_t.keys[i] == src.node_internal_t.keys[i]);
	}
	for (uint16_t i = 0; i < DT_MAX_CHILD; i++)
	{
		EXPECT(dst.node_internal_t.child[i] == src.node_internal_t.child[i]);
	}
	return PASS;
}

static int test_node_roundtrip_root_leaf_and_internal(void)
{
	uint8_t buf[DT_NODE_SIZE];
	dt_node_t src;
	dt_node_t dst;

	/* Root as leaf */
	EXPECT(dt_node_init(&src, dt_node_root_t, 0, DT_INVALID_NODE_ID) == DT_OK);
	src.key_count = 2;
	src.node_leaf_t.keys[0] = 42;
	src.node_leaf_t.r_id[0] = (10ULL << 16) | 1ULL;
	src.node_leaf_t.keys[1] = 84;
	src.node_leaf_t.r_id[1] = (10ULL << 16) | 2ULL;

	EXPECT(dt_node_serialize(&src, buf) == DT_OK);
	EXPECT(dt_node_deserialize(buf, &dst) == DT_OK);
	EXPECT(dst.type == dt_node_root_t);
	EXPECT((dst.flags & DT_FLAG_ROOT_LEAF) != 0);
	EXPECT(dst.node_leaf_t.keys[0] == 42 && dst.node_leaf_t.keys[1] == 84);
	EXPECT(dst.node_leaf_t.r_id[0] == src.node_leaf_t.r_id[0]);
	EXPECT(dst.node_leaf_t.r_id[1] == src.node_leaf_t.r_id[1]);

	/* Root as internal */
	EXPECT(dt_node_init(&src, dt_node_root_t, 0, DT_INVALID_NODE_ID) == DT_OK);
	src.flags = 0;
	src.key_count = 3;
	src.node_internal_t.keys[0] = 10;
	src.node_internal_t.keys[1] = 20;
	src.node_internal_t.keys[2] = 30;
	src.node_internal_t.child[0] = 1;
	src.node_internal_t.child[1] = 2;
	src.node_internal_t.child[2] = 3;
	src.node_internal_t.child[3] = 4;

	EXPECT(dt_node_serialize(&src, buf) == DT_OK);
	EXPECT(dt_node_deserialize(buf, &dst) == DT_OK);
	EXPECT(dst.type == dt_node_root_t && dst.flags == 0);
	EXPECT(dst.key_count == 3);
	for (uint16_t i = 0; i < 3; i++)
	{
		EXPECT(dst.node_internal_t.keys[i] == src.node_internal_t.keys[i]);
	}
	for (uint16_t i = 0; i < 4; i++)
	{
		EXPECT(dst.node_internal_t.child[i] == src.node_internal_t.child[i]);
	}
	return PASS;
}

static int test_node_serialize_deserialize_errors(void)
{
	uint8_t buf[DT_NODE_SIZE];
	dt_node_t src;
	dt_node_t dst;

	EXPECT(dt_node_init(&src, dt_node_leaf_t, 1, DT_INVALID_NODE_ID) == DT_OK);
	EXPECT(dt_node_serialize(NULL, buf) == DT_ERR_NULL);
	EXPECT(dt_node_serialize(&src, NULL) == DT_ERR_NULL);
	EXPECT(dt_node_deserialize(NULL, &dst) == DT_ERR_NULL);
	EXPECT(dt_node_deserialize(buf, NULL) == DT_ERR_NULL);

	src.key_count = DT_MAX_KEYS + 1;
	EXPECT(dt_node_serialize(&src, buf) == DT_ERR_KEY_OVERFLOW);

	src.key_count = 0;
	src.type = (dt_node_type_t)99;
	EXPECT(dt_node_serialize(&src, buf) == DT_ERR_INVALID_TYPE);

	/* Corrupt stored checksum byte — dst must remain untouched */
	EXPECT(dt_node_init(&src, dt_node_leaf_t, 1, DT_INVALID_NODE_ID) == DT_OK);
	EXPECT(dt_node_serialize(&src, buf) == DT_OK);
	EXPECT(dt_node_init(&dst, dt_node_leaf_t, 0xCAFEBABEULL, 77) == DT_OK);
	buf[16] ^= 0x01;
	EXPECT(dt_node_deserialize(buf, &dst) == DT_ERR_CORRUPT_CHECKSUM);
	EXPECT(dst.node_id == 0xCAFEBABEULL && dst.parent_id == 77);

	/* Invalid type inside serialized buffer with matching checksum — dst untouched */
	EXPECT(dt_node_serialize(&src, buf) == DT_OK);
	buf[20] = 99;
	buf[21] = 0;
	uint32_t crc = dt_crc32c(buf, DT_NODE_SIZE);
	buf[16] = (uint8_t)(crc & 0xFFu);
	buf[17] = (uint8_t)((crc >> 8) & 0xFFu);
	buf[18] = (uint8_t)((crc >> 16) & 0xFFu);
	buf[19] = (uint8_t)((crc >> 24) & 0xFFu);
	EXPECT(dt_node_init(&dst, dt_node_leaf_t, 0xCAFEBABEULL, 77) == DT_OK);
	EXPECT(dt_node_deserialize(buf, &dst) == DT_ERR_INVALID_TYPE);
	EXPECT(dst.node_id == 0xCAFEBABEULL && dst.parent_id == 77);

	/* Key count overflow inside serialized buffer with matching checksum — dst untouched */
	EXPECT(dt_node_serialize(&src, buf) == DT_OK);
	buf[22] = DT_MAX_KEYS + 1;
	buf[23] = 0;
	crc = dt_crc32c(buf, DT_NODE_SIZE);
	buf[16] = (uint8_t)(crc & 0xFFu);
	buf[17] = (uint8_t)((crc >> 8) & 0xFFu);
	buf[18] = (uint8_t)((crc >> 16) & 0xFFu);
	buf[19] = (uint8_t)((crc >> 24) & 0xFFu);
	EXPECT(dt_node_init(&dst, dt_node_leaf_t, 0xCAFEBABEULL, 77) == DT_OK);
	EXPECT(dt_node_deserialize(buf, &dst) == DT_ERR_KEY_OVERFLOW);
	EXPECT(dst.node_id == 0xCAFEBABEULL && dst.parent_id == 77);
	return PASS;
}

static int test_bt_header_init_and_roundtrip(void)
{
	uint8_t buf[DT_NODE_SIZE];
	bt_header_t src;
	bt_header_t dst;

	EXPECT(bt_header_init(&src, 0) == DT_OK);
	EXPECT(src.magic == DT_BT_MAGIC);
	EXPECT(src.version == DT_BT_VERSION);
	EXPECT(src.bucket_id == 0);
	EXPECT(src.root_node_id == DT_INVALID_NODE_ID);
	EXPECT(src.free_list_head == DT_INVALID_NODE_ID);
	EXPECT(src.depth == 0 && src.entry_count == 0 && src.node_count == 0);

	EXPECT(bt_header_init(&src, 42) == DT_OK);
	src.root_node_id = 7;
	src.depth = 3;
	src.entry_count = 12345;
	src.node_count = 99;
	src.free_list_head = 12;

	EXPECT(bt_header_serialize(&src, buf) == DT_OK);
	for (size_t i = 96; i < DT_NODE_SIZE; i++)
	{
		EXPECT(buf[i] == 0);
	}

	EXPECT(bt_header_deserialize(buf, &dst) == DT_OK);
	EXPECT(dst.magic == DT_BT_MAGIC);
	EXPECT(dst.version == DT_BT_VERSION);
	EXPECT(dst.bucket_id == 42);
	EXPECT(dst.root_node_id == 7);
	EXPECT(dst.depth == 3);
	EXPECT(dst.entry_count == 12345);
	EXPECT(dst.node_count == 99);
	EXPECT(dst.free_list_head == 12);
	return PASS;
}

static int test_bt_header_errors(void)
{
	uint8_t buf[DT_NODE_SIZE];
	bt_header_t src;
	bt_header_t dst;

	EXPECT(bt_header_init(NULL, 0) == DT_ERR_NULL);
	EXPECT(bt_header_init(&src, 1) == DT_OK);
	EXPECT(bt_header_serialize(NULL, buf) == DT_ERR_NULL);
	EXPECT(bt_header_serialize(&src, NULL) == DT_ERR_NULL);
	EXPECT(bt_header_deserialize(NULL, &dst) == DT_ERR_NULL);
	EXPECT(bt_header_deserialize(buf, NULL) == DT_ERR_NULL);

	EXPECT(bt_header_serialize(&src, buf) == DT_OK);
	EXPECT(bt_header_init(&dst, 0xCAFEBABEULL) == DT_OK);
	buf[64] ^= 0xFF;
	EXPECT(bt_header_deserialize(buf, &dst) == DT_ERR_CORRUPT_CHECKSUM);
	EXPECT(dst.bucket_id == 0xCAFEBABEULL);

	src.magic = 0xDEADBEEFDEADBEEFULL;
	EXPECT(bt_header_serialize(&src, buf) == DT_OK);
	EXPECT(bt_header_init(&dst, 0xCAFEBABEULL) == DT_OK);
	EXPECT(bt_header_deserialize(buf, &dst) == DT_ERR_BAD_MAGIC);
	EXPECT(dst.bucket_id == 0xCAFEBABEULL);

	src.magic = DT_BT_MAGIC;
	src.version = 999;
	EXPECT(bt_header_serialize(&src, buf) == DT_OK);
	EXPECT(bt_header_init(&dst, 0xCAFEBABEULL) == DT_OK);
	EXPECT(bt_header_deserialize(buf, &dst) == DT_ERR_BAD_VERSION);
	EXPECT(dst.bucket_id == 0xCAFEBABEULL);
	return PASS;
}

static int test_in_memory_bt_image(void)
{
	/* Simulated bucket_07.bt in RAM: 1 header + 4 nodes (no OS file I/O) */
	static alignas(DT_NODE_SIZE) uint8_t mem_bt[DT_NODE_SIZE * 5];
	memset(mem_bt, 0, sizeof(mem_bt));

	bt_header_t hdr;
	EXPECT(bt_header_init(&hdr, 7) == DT_OK);
	hdr.root_node_id = 0;
	hdr.depth = 2;
	hdr.node_count = 4;
	hdr.entry_count = 6;
	EXPECT(bt_header_serialize(&hdr, mem_bt) == DT_OK);

	dt_node_t root;
	EXPECT(dt_node_init(&root, dt_node_root_t, 0, DT_INVALID_NODE_ID) == DT_OK);
	root.flags = 0;
	root.key_count = 2;
	root.node_internal_t.keys[0] = 20;
	root.node_internal_t.keys[1] = 40;
	root.node_internal_t.child[0] = 1;
	root.node_internal_t.child[1] = 2;
	root.node_internal_t.child[2] = 3;
	EXPECT(dt_node_serialize(&root, mem_bt + DT_NODE_SIZE + (0u * DT_NODE_SIZE)) == DT_OK);

	const uint64_t leaf_keys[3][2] = {{10, 15}, {20, 35}, {40, 55}};
	for (uint64_t n = 0; n < 3; n++)
	{
		uint64_t id = n + 1;
		dt_node_t leaf;
		EXPECT(dt_node_init(&leaf, dt_node_leaf_t, id, 0) == DT_OK);
		leaf.node_leaf_t.prev = (id == 1) ? DT_INVALID_NODE_ID : (id - 1);
		leaf.node_leaf_t.next = (id == 3) ? DT_INVALID_NODE_ID : (id + 1);
		leaf.key_count = 2;
		leaf.node_leaf_t.keys[0] = leaf_keys[n][0];
		leaf.node_leaf_t.r_id[0] = (id << 16) | 0u;
		leaf.node_leaf_t.keys[1] = leaf_keys[n][1];
		leaf.node_leaf_t.r_id[1] = (id << 16) | 1u;
		EXPECT(dt_node_serialize(&leaf, mem_bt + DT_NODE_SIZE + (id * DT_NODE_SIZE)) == DT_OK);
	}

	bt_header_t loaded_hdr;
	EXPECT(bt_header_deserialize(mem_bt, &loaded_hdr) == DT_OK);
	EXPECT(loaded_hdr.bucket_id == 7 && loaded_hdr.depth == 2 && loaded_hdr.node_count == 4);

	dt_node_t loaded_root;
	size_t root_off = DT_NODE_SIZE + ((size_t)loaded_hdr.root_node_id * DT_NODE_SIZE);
	EXPECT(dt_node_deserialize(mem_bt + root_off, &loaded_root) == DT_OK);
	EXPECT(loaded_root.type == dt_node_root_t && loaded_root.flags == 0);
	EXPECT(loaded_root.key_count == 2);

	for (uint16_t c = 0; c <= loaded_root.key_count; c++)
	{
		uint64_t child_id = loaded_root.node_internal_t.child[c];
		size_t child_off = DT_NODE_SIZE + ((size_t)child_id * DT_NODE_SIZE);
		dt_node_t leaf;
		EXPECT(dt_node_deserialize(mem_bt + child_off, &leaf) == DT_OK);
		EXPECT(leaf.node_id == child_id && leaf.parent_id == 0);
		EXPECT(leaf.node_leaf_t.keys[0] == leaf_keys[c][0]);
		EXPECT(leaf.node_leaf_t.keys[1] == leaf_keys[c][1]);
		EXPECT(leaf.node_leaf_t.r_id[0] == ((child_id << 16) | 0u));
		EXPECT(leaf.node_leaf_t.r_id[1] == ((child_id << 16) | 1u));
	}

	uint64_t cur = 1;
	uint64_t visited = 0;
	while (cur != DT_INVALID_NODE_ID)
	{
		size_t off = DT_NODE_SIZE + ((size_t)cur * DT_NODE_SIZE);
		dt_node_t leaf;
		EXPECT(dt_node_deserialize(mem_bt + off, &leaf) == DT_OK);
		EXPECT(leaf.node_id == cur);
		visited++;
		cur = leaf.node_leaf_t.next;
	}
	EXPECT(visited == 3);

	cur = 3;
	visited = 0;
	while (cur != DT_INVALID_NODE_ID)
	{
		size_t off = DT_NODE_SIZE + ((size_t)cur * DT_NODE_SIZE);
		dt_node_t leaf;
		EXPECT(dt_node_deserialize(mem_bt + off, &leaf) == DT_OK);
		EXPECT(leaf.node_id == cur);
		visited++;
		cur = leaf.node_leaf_t.prev;
	}
	EXPECT(visited == 3);
	return PASS;
}

int main(void)
{
	RUN_TEST(test_layout_and_alignment);
	RUN_TEST(test_node_init_leaf);
	RUN_TEST(test_node_init_internal);
	RUN_TEST(test_node_init_root);
	RUN_TEST(test_node_init_errors);
	RUN_TEST(test_node_roundtrip_empty_leaf);
	RUN_TEST(test_node_roundtrip_full_leaf);
	RUN_TEST(test_node_roundtrip_full_internal);
	RUN_TEST(test_node_roundtrip_root_leaf_and_internal);
	RUN_TEST(test_node_serialize_deserialize_errors);
	RUN_TEST(test_bt_header_init_and_roundtrip);
	RUN_TEST(test_bt_header_errors);
	RUN_TEST(test_in_memory_bt_image);
	return PASS;
}
