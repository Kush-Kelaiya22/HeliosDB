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
	memset(buf + 16, 0, 4);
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
	memset(buf + 16, 0, 4);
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
	for (size_t i = 100; i < DT_NODE_SIZE; i++)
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
	EXPECT(dst.crc32c != 0);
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

static int test_checksum_vectors(void)
{
	const uint8_t crc_input[] = "123456789";
	EXPECT(dt_crc32c(crc_input, 9) == 0xE3069283u);

	const uint8_t sha_input[] = "abc";
	const uint8_t expected_sha[32] = {
		0xba, 0x78, 0x16, 0xbf, 0x8f, 0x01, 0xcf, 0xea,
		0x41, 0x41, 0x40, 0xde, 0x5d, 0xae, 0x22, 0x23,
		0xb0, 0x03, 0x61, 0xa3, 0x96, 0x17, 0x7a, 0x9c,
		0xb4, 0x10, 0xff, 0x61, 0xf2, 0x00, 0x15, 0xad
	};
	uint8_t actual_sha[32];
	bt_sha256(sha_input, 3, actual_sha);
	EXPECT(memcmp(actual_sha, expected_sha, 32) == 0);
	return PASS;
}

static int test_node_body_and_tail_corruption(void)
{
	uint8_t clean[DT_NODE_SIZE];
	uint8_t buf[DT_NODE_SIZE];
	dt_node_t src;
	dt_node_t dst;

	EXPECT(dt_node_init(&src, dt_node_leaf_t, 33, 5) == DT_OK);
	src.key_count = DT_MAX_KEYS;
	for (uint16_t i = 0; i < DT_MAX_KEYS; i++)
	{
		src.node_leaf_t.keys[i] = 100ULL + (uint64_t)i * 13ULL;
		src.node_leaf_t.r_id[i] = ((uint64_t)(i + 7) << 16) | (uint64_t)i;
	}
	EXPECT(dt_node_serialize(&src, clean) == DT_OK);

	/* Single bit-flips in header, checksum, reserved, body, and tail all fail CRC-32C */
	const size_t flip_offsets[5] = {4, 16, 26, 200, 505};
	for (size_t i = 0; i < 5; i++)
	{
		memcpy(buf, clean, DT_NODE_SIZE);
		buf[flip_offsets[i]] ^= 0x04u;
		EXPECT(dt_node_init(&dst, dt_node_leaf_t, 0xCAFEBABEULL, 77) == DT_OK);
		EXPECT(dt_node_deserialize(buf, &dst) == DT_ERR_CORRUPT_CHECKSUM);
		EXPECT(dst.node_id == 0xCAFEBABEULL && dst.parent_id == 77);
	}
	return PASS;
}

static int test_bt_header_body_and_tail_corruption(void)
{
	uint8_t clean[DT_NODE_SIZE];
	uint8_t buf[DT_NODE_SIZE];
	bt_header_t src;
	bt_header_t dst;

	EXPECT(bt_header_init(&src, 19) == DT_OK);
	src.root_node_id = 1;
	src.depth = 3;
	src.entry_count = 4200;
	src.node_count = 64;
	EXPECT(bt_header_serialize(&src, clean) == DT_OK);

	const size_t flip_offsets[4] = {16, 64, 96, 511};
	for (size_t i = 0; i < 4; i++)
	{
		memcpy(buf, clean, DT_NODE_SIZE);
		buf[flip_offsets[i]] ^= 0x02u;
		EXPECT(bt_header_deserialize(buf, &dst) == DT_ERR_CORRUPT_CHECKSUM);
	}
	return PASS;
}

static int test_crc32c_edge_cases(void)
{
	/* NULL guards and empty input */
	EXPECT(dt_crc32c(NULL, 0) == 0);
	EXPECT(dt_crc32c(NULL, 10) == 0);
	EXPECT(dt_crc32c((const uint8_t*)"", 0) == 0);

	/* Leading and trailing zero bytes must change the checksum */
	const uint8_t base[1] = {5};
	const uint8_t lead_zero[2] = {0, 5};
	const uint8_t trail_zero[2] = {5, 0};
	uint32_t c_base = dt_crc32c(base, sizeof(base));
	EXPECT(dt_crc32c(lead_zero, sizeof(lead_zero)) != c_base);
	EXPECT(dt_crc32c(trail_zero, sizeof(trail_zero)) != c_base);
	return PASS;
}

static int test_sha256_edge_cases(void)
{
	uint8_t actual[32];

	/* Empty input (NIST FIPS 180-4 vector) */
	const uint8_t exp_empty[32] = {
		0xe3, 0xb0, 0xc4, 0x42, 0x98, 0xfc, 0x1c, 0x14,
		0x9a, 0xfb, 0xf4, 0xc8, 0x99, 0x6f, 0xb9, 0x24,
		0x27, 0xae, 0x41, 0xe4, 0x64, 0x9b, 0x93, 0x4c,
		0xa4, 0x95, 0x99, 0x1b, 0x78, 0x52, 0xb8, 0x55
	};
	bt_sha256((const uint8_t*)"", 0, actual);
	EXPECT(memcmp(actual, exp_empty, 32) == 0);

	/* 56-byte input exercises the 2-block (128-byte) padding branch */
	const uint8_t msg56[] = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
	const uint8_t exp_56[32] = {
		0x24, 0x8d, 0x6a, 0x61, 0xd2, 0x06, 0x38, 0xb8,
		0xe5, 0xc0, 0x26, 0x93, 0x0c, 0x3e, 0x60, 0x39,
		0xa3, 0x3c, 0xe4, 0x59, 0x64, 0xff, 0x21, 0x67,
		0xf6, 0xec, 0xed, 0xd4, 0x19, 0xdb, 0x06, 0xc1
	};
	bt_sha256(msg56, 56, actual);
	EXPECT(memcmp(actual, exp_56, 32) == 0);

	/* NULL guards */
	memset(actual, 0xAA, sizeof(actual));
	bt_sha256(NULL, 5, actual);
	for (size_t i = 0; i < 32; i++)
	{
		EXPECT(actual[i] == 0);
	}
	bt_sha256((const uint8_t*)"a", 1, NULL);
	return PASS;
}

static int test_node_roundtrip_empty_internal(void)
{
	uint8_t buf[DT_NODE_SIZE];
	dt_node_t src;
	dt_node_t dst;

	EXPECT(dt_node_init(&src, dt_node_internal_t, 8, 1) == DT_OK);
	EXPECT(dt_node_serialize(&src, buf) == DT_OK);
	for (size_t i = 32; i < DT_NODE_SIZE; i++)
	{
		EXPECT(buf[i] == 0);
	}

	EXPECT(dt_node_deserialize(buf, &dst) == DT_OK);
	EXPECT(dst.node_id == 8 && dst.parent_id == 1);
	EXPECT(dst.type == dt_node_internal_t && dst.key_count == 0);
	return PASS;
}

static int test_deterministic_serialization(void)
{
	/* Unused dt_node_t slots filled with different garbage must serialize identically */
	dt_node_t n1;
	dt_node_t n2;
	uint8_t b1[DT_NODE_SIZE];
	uint8_t b2[DT_NODE_SIZE];

	EXPECT(dt_node_init(&n1, dt_node_leaf_t, 4, 1) == DT_OK);
	EXPECT(dt_node_init(&n2, dt_node_leaf_t, 4, 1) == DT_OK);
	n1.key_count = 2;
	n2.key_count = 2;
	n1.node_leaf_t.keys[0] = 11;
	n1.node_leaf_t.keys[1] = 22;
	n2.node_leaf_t.keys[0] = 11;
	n2.node_leaf_t.keys[1] = 22;
	n1.node_leaf_t.r_id[0] = 100;
	n1.node_leaf_t.r_id[1] = 200;
	n2.node_leaf_t.r_id[0] = 100;
	n2.node_leaf_t.r_id[1] = 200;

	memset(&n1.node_leaf_t.keys[2], 0xAA, (DT_MAX_KEYS - 2) * sizeof(uint64_t));
	memset(&n1.node_leaf_t.r_id[2], 0xAA, (DT_MAX_KEYS - 2) * sizeof(uint64_t));
	memset(&n2.node_leaf_t.keys[2], 0x55, (DT_MAX_KEYS - 2) * sizeof(uint64_t));
	memset(&n2.node_leaf_t.r_id[2], 0x55, (DT_MAX_KEYS - 2) * sizeof(uint64_t));

	EXPECT(dt_node_serialize(&n1, b1) == DT_OK);
	EXPECT(dt_node_serialize(&n2, b2) == DT_OK);
	EXPECT(memcmp(b1, b2, DT_NODE_SIZE) == 0);

	/* Trailing alignas(512) padding in bt_header_t must not affect serialized bytes */
	bt_header_t h1;
	bt_header_t h2;
	EXPECT(bt_header_init(&h1, 15) == DT_OK);
	EXPECT(bt_header_init(&h2, 15) == DT_OK);
	memset(((uint8_t*)&h1) + 100, 0xAA, DT_NODE_SIZE - 100);
	memset(((uint8_t*)&h2) + 100, 0x55, DT_NODE_SIZE - 100);

	EXPECT(bt_header_serialize(&h1, b1) == DT_OK);
	EXPECT(bt_header_serialize(&h2, b2) == DT_OK);
	EXPECT(memcmp(b1, b2, DT_NODE_SIZE) == 0);
	return PASS;
}

static int test_multibit_and_burst_corruption(void)
{
	uint8_t clean[DT_NODE_SIZE];
	uint8_t buf[DT_NODE_SIZE];
	dt_node_t n_src;
	dt_node_t n_dst;
	bt_header_t h_src;
	bt_header_t h_dst;

	/* Node: 3 scattered bit flips and a 16-bit burst */
	EXPECT(dt_node_init(&n_src, dt_node_leaf_t, 21, 3) == DT_OK);
	n_src.key_count = 4;
	EXPECT(dt_node_serialize(&n_src, clean) == DT_OK);

	memcpy(buf, clean, DT_NODE_SIZE);
	buf[10] ^= 0x01u;
	buf[180] ^= 0x20u;
	buf[450] ^= 0x80u;
	EXPECT(dt_node_init(&n_dst, dt_node_leaf_t, 0xCAFEBABEULL, 77) == DT_OK);
	EXPECT(dt_node_deserialize(buf, &n_dst) == DT_ERR_CORRUPT_CHECKSUM);
	EXPECT(n_dst.node_id == 0xCAFEBABEULL && n_dst.parent_id == 77);

	memcpy(buf, clean, DT_NODE_SIZE);
	buf[300] ^= 0xFFu;
	buf[301] ^= 0xFFu;
	EXPECT(dt_node_init(&n_dst, dt_node_leaf_t, 0xCAFEBABEULL, 77) == DT_OK);
	EXPECT(dt_node_deserialize(buf, &n_dst) == DT_ERR_CORRUPT_CHECKSUM);
	EXPECT(n_dst.node_id == 0xCAFEBABEULL && n_dst.parent_id == 77);

	/* Header: 3 scattered bit flips and a 16-bit burst */
	EXPECT(bt_header_init(&h_src, 9) == DT_OK);
	EXPECT(bt_header_serialize(&h_src, clean) == DT_OK);

	memcpy(buf, clean, DT_NODE_SIZE);
	buf[24] ^= 0x04u;
	buf[120] ^= 0x40u;
	buf[400] ^= 0x02u;
	EXPECT(bt_header_init(&h_dst, 0xCAFEBABEULL) == DT_OK);
	EXPECT(bt_header_deserialize(buf, &h_dst) == DT_ERR_CORRUPT_CHECKSUM);
	EXPECT(h_dst.bucket_id == 0xCAFEBABEULL);

	memcpy(buf, clean, DT_NODE_SIZE);
	buf[250] ^= 0xFFu;
	buf[251] ^= 0xFFu;
	EXPECT(bt_header_init(&h_dst, 0xCAFEBABEULL) == DT_OK);
	EXPECT(bt_header_deserialize(buf, &h_dst) == DT_ERR_CORRUPT_CHECKSUM);
	EXPECT(h_dst.bucket_id == 0xCAFEBABEULL);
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
	RUN_TEST(test_node_roundtrip_empty_internal);
	RUN_TEST(test_node_roundtrip_full_internal);
	RUN_TEST(test_node_roundtrip_root_leaf_and_internal);
	RUN_TEST(test_node_serialize_deserialize_errors);
	RUN_TEST(test_bt_header_init_and_roundtrip);
	RUN_TEST(test_bt_header_errors);
	RUN_TEST(test_in_memory_bt_image);
	RUN_TEST(test_checksum_vectors);
	RUN_TEST(test_crc32c_edge_cases);
	RUN_TEST(test_sha256_edge_cases);
	RUN_TEST(test_deterministic_serialization);
	RUN_TEST(test_node_body_and_tail_corruption);
	RUN_TEST(test_bt_header_body_and_tail_corruption);
	RUN_TEST(test_multibit_and_burst_corruption);
	return PASS;
}
