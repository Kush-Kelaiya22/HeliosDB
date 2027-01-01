/**
 * @file    disktree.c
 * @brief   Disk-backed B+Tree index implementation for HeliosDB storage engine.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#include <storage/disktree.h>
#include <string.h>

 /* Little-endian serialization helpers */

static void write_u16_le(uint8_t* dst, uint16_t val)
{
	dst[0] = val & 0xff;
	dst[1] = (val >> 8) & 0xff;
}

static void write_u32_le(uint8_t* dst, uint32_t val)
{
	dst[0] = val & 0xff;
	dst[1] = (val >> 8) & 0xff;
	dst[2] = (val >> 16) & 0xff;
	dst[3] = (val >> 24) & 0xff;
}

static void write_u64_le(uint8_t* dst, uint64_t val)
{
	dst[0] = val & 0xff;
	dst[1] = (val >> 8) & 0xff;
	dst[2] = (val >> 16) & 0xff;
	dst[3] = (val >> 24) & 0xff;
	dst[4] = (val >> 32) & 0xff;
	dst[5] = (val >> 40) & 0xff;
	dst[6] = (val >> 48) & 0xff;
	dst[7] = (val >> 56) & 0xff;
}

static uint16_t read_u16_le(const uint8_t* const src)
{
	uint16_t data = (uint16_t)src[0];
	data |= ((uint16_t)src[1] << 8);
	return data;
}

static uint32_t read_u32_le(const uint8_t* const src)
{
	uint32_t data = (uint32_t)src[0];
	data |= ((uint32_t)src[1] << 8);
	data |= ((uint32_t)src[2] << 16);
	data |= ((uint32_t)src[3] << 24);
	return data;
}

static uint64_t read_u64_le(const uint8_t* const src)
{
	uint64_t data = (uint64_t)src[0];
	data |= ((uint64_t)src[1] << 8);
	data |= ((uint64_t)src[2] << 16);
	data |= ((uint64_t)src[3] << 24);
	data |= ((uint64_t)src[4] << 32);
	data |= ((uint64_t)src[5] << 40);
	data |= ((uint64_t)src[6] << 48);
	data |= ((uint64_t)src[7] << 56);
	return data;
}

/* Node validation helpers */

static bool dt_is_valid_type(dt_node_type_t type)
{
	return (type == dt_node_internal_t || type == dt_node_leaf_t || type == dt_node_root_t);
}

static bool dt_is_leaf_layout(dt_node_type_t type, uint16_t flags)
{
	return (type == dt_node_leaf_t || (type == dt_node_root_t && (flags & DT_FLAG_ROOT_LEAF) != 0));
}

static void write_node_leaf(const dt_node_t* node, uint8_t out_buf[DT_NODE_SIZE])
{
	write_u64_le(out_buf + 32, node->node_leaf_t.prev);
	write_u64_le(out_buf + 40, node->node_leaf_t.next);
	for (uint16_t i = 0; i < node->key_count; i++)
	{
		write_u64_le(out_buf + 48 + ((size_t)i * 8), node->node_leaf_t.keys[i]);
		write_u64_le(out_buf + 280 + ((size_t)i * 8), node->node_leaf_t.r_id[i]);
	}
}

static void write_node_internal(const dt_node_t* node, uint8_t out_buf[DT_NODE_SIZE])
{
	for (uint16_t i = 0; i < node->key_count; i++)
	{
		write_u64_le(out_buf + 32 + ((size_t)i * 8), node->node_internal_t.keys[i]);
	}
	if (node->key_count > 0)
	{
		for (uint16_t i = 0; i <= node->key_count; i++)
		{
			write_u64_le(out_buf + 264 + ((size_t)i * 8), node->node_internal_t.child[i]);
		}
	}
	write_u64_le(out_buf + 504, 0);
}

static void read_node_leaf(const uint8_t in_buf[DT_NODE_SIZE], dt_node_t* out_node)
{
	out_node->node_leaf_t.prev = read_u64_le(in_buf + 32);
	out_node->node_leaf_t.next = read_u64_le(in_buf + 40);
	for (uint16_t i = 0; i < out_node->key_count; i++)
	{
		out_node->node_leaf_t.keys[i] = read_u64_le(in_buf + 48 + ((size_t)i * 8));
		out_node->node_leaf_t.r_id[i] = read_u64_le(in_buf + 280 + ((size_t)i * 8));
	}
}

static void read_node_internal(const uint8_t in_buf[DT_NODE_SIZE], dt_node_t* out_node)
{
	for (uint16_t i = 0; i < out_node->key_count; i++)
	{
		out_node->node_internal_t.keys[i] = read_u64_le(in_buf + 32 + ((size_t)i * 8));
	}
	if (out_node->key_count > 0)
	{
		for (uint16_t i = 0; i <= out_node->key_count; i++)
		{
			out_node->node_internal_t.child[i] = read_u64_le(in_buf + 264 + ((size_t)i * 8));
		}
	}
}

/* Checksums */

uint32_t dt_crc32c(const uint8_t* data, size_t len)
{
	(void)data;
	(void)len;
	/* TODO: implement node checksum */
	return 0;
}

void bt_sha256(const uint8_t* data, size_t len, uint8_t out_hash[32])
{
	(void)data;
	(void)len;
	/* TODO: implement bucket header checksum */
	memset(out_hash, 0, 32);
}

/* Node lifecycle and serialization */

dt_status_t dt_node_init(dt_node_t* node, dt_node_type_t type, uint64_t node_id, uint64_t parent_id)
{
	if (!node) return DT_ERR_NULL;
	if (!dt_is_valid_type(type)) return DT_ERR_INVALID_TYPE;

	memset(node, 0, sizeof(*node));

	node->node_id = node_id;
	node->parent_id = parent_id;
	node->type = type;

	if (type == dt_node_leaf_t || type == dt_node_root_t)
	{
		node->node_leaf_t.prev = DT_INVALID_NODE_ID;
		node->node_leaf_t.next = DT_INVALID_NODE_ID;
	}
	if (type == dt_node_root_t)
	{
		node->flags = DT_FLAG_ROOT_LEAF;
	}

	return DT_OK;
}

dt_status_t dt_node_serialize(const dt_node_t* node, uint8_t out_buf[DT_NODE_SIZE])
{
	if (!node || !out_buf) return DT_ERR_NULL;
	if (!dt_is_valid_type(node->type)) return DT_ERR_INVALID_TYPE;
	if (node->key_count > DT_MAX_KEYS) return DT_ERR_KEY_OVERFLOW;

	memset(out_buf, 0, DT_NODE_SIZE);
	write_u64_le(out_buf + 0, node->node_id);
	write_u64_le(out_buf + 8, node->parent_id);
	write_u16_le(out_buf + 20, (uint16_t)node->type);
	write_u16_le(out_buf + 22, node->key_count);
	write_u16_le(out_buf + 24, node->flags);
	memset(out_buf + 26, 0, 6);
	if (dt_is_leaf_layout(node->type, node->flags))
	{
		write_node_leaf(node, out_buf);
	}
	else
	{
		write_node_internal(node, out_buf);
	}

	uint32_t crc = dt_crc32c(out_buf, DT_NODE_SIZE);
	write_u32_le(out_buf + 16, crc);
	return DT_OK;
}

dt_status_t dt_node_deserialize(const uint8_t in_buf[DT_NODE_SIZE], dt_node_t* out_node)
{
	if (!in_buf || !out_node) return DT_ERR_NULL;

	uint32_t stored = read_u32_le(in_buf + 16);
	uint8_t tmp[DT_NODE_SIZE];
	memcpy(tmp, in_buf, DT_NODE_SIZE);
	memset(tmp + 16, 0, 4);
	if (dt_crc32c(tmp, DT_NODE_SIZE) != stored) return DT_ERR_CORRUPT_CHECKSUM;

	dt_node_type_t type = (dt_node_type_t)read_u16_le(in_buf + 20);
	uint16_t key_count = read_u16_le(in_buf + 22);
	if (!dt_is_valid_type(type)) return DT_ERR_INVALID_TYPE;
	if (key_count > DT_MAX_KEYS) return DT_ERR_KEY_OVERFLOW;

	memset(out_node, 0, sizeof(*out_node));
	out_node->node_id = read_u64_le(in_buf + 0);
	out_node->parent_id = read_u64_le(in_buf + 8);
	out_node->checksum = stored;
	out_node->type = type;
	out_node->key_count = key_count;
	out_node->flags = read_u16_le(in_buf + 24);

	if (dt_is_leaf_layout(out_node->type, out_node->flags))
	{
		read_node_leaf(in_buf, out_node);
	}
	else
	{
		read_node_internal(in_buf, out_node);
	}

	return DT_OK;
}

/* Bucket header lifecycle and serialization */

dt_status_t bt_header_init(bt_header_t* hdr, uint64_t bucket_id)
{
	if (!hdr) return DT_ERR_NULL;
	memset(hdr, 0, sizeof(*hdr));
	hdr->magic = DT_BT_MAGIC;
	hdr->version = DT_BT_VERSION;
	hdr->bucket_id = bucket_id;
	hdr->root_node_id = DT_INVALID_NODE_ID;
	hdr->free_list_head = DT_INVALID_NODE_ID;
	return DT_OK;
}

dt_status_t bt_header_serialize(const bt_header_t* hdr, uint8_t out_buf[DT_NODE_SIZE])
{
	if (!hdr || !out_buf) return DT_ERR_NULL;

	memset(out_buf, 0, DT_NODE_SIZE);
	write_u64_le(out_buf + 0, hdr->magic);
	write_u64_le(out_buf + 8, hdr->version);
	write_u64_le(out_buf + 16, hdr->bucket_id);
	write_u64_le(out_buf + 24, hdr->root_node_id);
	write_u64_le(out_buf + 32, hdr->depth);
	write_u64_le(out_buf + 40, hdr->entry_count);
	write_u64_le(out_buf + 48, hdr->node_count);
	write_u64_le(out_buf + 56, hdr->free_list_head);
	memset(out_buf + 96, 0, DT_NODE_SIZE - 96);

	bt_sha256(out_buf, DT_NODE_SIZE, out_buf + 64);
	return DT_OK;
}

dt_status_t bt_header_deserialize(const uint8_t in_buf[DT_NODE_SIZE], bt_header_t* out_hdr)
{
	if (!in_buf || !out_hdr) return DT_ERR_NULL;

	uint8_t tmp[DT_NODE_SIZE];
	memcpy(tmp, in_buf, DT_NODE_SIZE);
	memset(tmp + 64, 0, 32);

	uint8_t actual[32];
	bt_sha256(tmp, DT_NODE_SIZE, actual);
	if (memcmp(actual, in_buf + 64, 32) != 0) return DT_ERR_CORRUPT_CHECKSUM;

	uint64_t magic = read_u64_le(in_buf + 0);
	uint64_t version = read_u64_le(in_buf + 8);
	if (magic != DT_BT_MAGIC) return DT_ERR_BAD_MAGIC;
	if (version != DT_BT_VERSION) return DT_ERR_BAD_VERSION;

	memset(out_hdr, 0, sizeof(*out_hdr));
	out_hdr->magic = magic;
	out_hdr->version = version;
	out_hdr->bucket_id = read_u64_le(in_buf + 16);
	out_hdr->root_node_id = read_u64_le(in_buf + 24);
	out_hdr->depth = read_u64_le(in_buf + 32);
	out_hdr->entry_count = read_u64_le(in_buf + 40);
	out_hdr->node_count = read_u64_le(in_buf + 48);
	out_hdr->free_list_head = read_u64_le(in_buf + 56);
	memcpy(out_hdr->checksum, in_buf + 64, 32);

	return DT_OK;
}