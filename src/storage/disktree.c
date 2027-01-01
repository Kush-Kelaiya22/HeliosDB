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

static uint32_t rotr32(uint32_t x, uint32_t n)
{
	return (x >> n) | (x << (32u - n));
}

static uint32_t read_u32_be(const uint8_t* const src)
{
	uint32_t data = ((uint32_t)src[0] << 24);
	data |= ((uint32_t)src[1] << 16);
	data |= ((uint32_t)src[2] << 8);
	data |= (uint32_t)src[3];
	return data;
}

static void write_u32_be(uint8_t* dst, uint32_t val)
{
	dst[0] = (uint8_t)((val >> 24) & 0xffu);
	dst[1] = (uint8_t)((val >> 16) & 0xffu);
	dst[2] = (uint8_t)((val >> 8) & 0xffu);
	dst[3] = (uint8_t)(val & 0xffu);
}

static void write_u64_be(uint8_t* dst, uint64_t val)
{
	dst[0] = (uint8_t)((val >> 56) & 0xffu);
	dst[1] = (uint8_t)((val >> 48) & 0xffu);
	dst[2] = (uint8_t)((val >> 40) & 0xffu);
	dst[3] = (uint8_t)((val >> 32) & 0xffu);
	dst[4] = (uint8_t)((val >> 24) & 0xffu);
	dst[5] = (uint8_t)((val >> 16) & 0xffu);
	dst[6] = (uint8_t)((val >> 8) & 0xffu);
	dst[7] = (uint8_t)(val & 0xffu);
}

/* First 32 bits of the fractional parts of the cube roots of the first 64 primes. */
static const uint32_t sha256_k[64] = {
	0x428a2f98u, 0x71374491u, 0xb5c0fbcfu, 0xe9b5dba5u, 0x3956c25bu, 0x59f111f1u, 0x923f82a4u, 0xab1c5ed5u,
	0xd807aa98u, 0x12835b01u, 0x243185beu, 0x550c7dc3u, 0x72be5d74u, 0x80deb1feu, 0x9bdc06a7u, 0xc19bf174u,
	0xe49b69c1u, 0xefbe4786u, 0x0fc19dc6u, 0x240ca1ccu, 0x2de92c6fu, 0x4a7484aau, 0x5cb0a9dcu, 0x76f988dau,
	0x983e5152u, 0xa831c66du, 0xb00327c8u, 0xbf597fc7u, 0xc6e00bf3u, 0xd5a79147u, 0x06ca6351u, 0x14292967u,
	0x27b70a85u, 0x2e1b2138u, 0x4d2c6dfcu, 0x53380d13u, 0x650a7354u, 0x766a0abbu, 0x81c2c92eu, 0x92722c85u,
	0xa2bfe8a1u, 0xa81a664bu, 0xc24b8b70u, 0xc76c51a3u, 0xd192e819u, 0xd6990624u, 0xf40e3585u, 0x106aa070u,
	0x19a4c116u, 0x1e376c08u, 0x2748774cu, 0x34b0bcb5u, 0x391c0cb3u, 0x4ed8aa4au, 0x5b9cca4fu, 0x682e6ff3u,
	0x748f82eeu, 0x78a5636fu, 0x84c87814u, 0x8cc70208u, 0x90befffau, 0xa4506cebu, 0xbef9a3f7u, 0xc67178f2u
};

static void sha256_transform(uint32_t state[8], const uint8_t block[64])
{
	/* Message schedule: 16 big-endian input words expanded to 64 words. */
	uint32_t w[64];
	for (size_t i = 0; i < 16; i++)
	{
		w[i] = read_u32_be(block + (i * 4));
	}
	for (size_t i = 16; i < 64; i++)
	{
		uint32_t s0 = rotr32(w[i - 15], 7) ^ rotr32(w[i - 15], 18) ^ (w[i - 15] >> 3);
		uint32_t s1 = rotr32(w[i - 2], 17) ^ rotr32(w[i - 2], 19) ^ (w[i - 2] >> 10);
		w[i] = w[i - 16] + s0 + w[i - 7] + s1;
	}

	uint32_t a = state[0];
	uint32_t b = state[1];
	uint32_t c = state[2];
	uint32_t d = state[3];
	uint32_t e = state[4];
	uint32_t f = state[5];
	uint32_t g = state[6];
	uint32_t h = state[7];

	/* 64 compression rounds using Choose (ch), Majority (maj), and round constant sha256_k[i]. */
	for (size_t i = 0; i < 64; i++)
	{
		uint32_t s1 = rotr32(e, 6) ^ rotr32(e, 11) ^ rotr32(e, 25);
		uint32_t ch = (e & f) ^ ((~e) & g);
		uint32_t temp1 = h + s1 + ch + sha256_k[i] + w[i];
		uint32_t s0 = rotr32(a, 2) ^ rotr32(a, 13) ^ rotr32(a, 22);
		uint32_t maj = (a & b) ^ (a & c) ^ (b & c);
		uint32_t temp2 = s0 + maj;

		h = g;
		g = f;
		f = e;
		e = d + temp1;
		d = c;
		c = b;
		b = a;
		a = temp1 + temp2;
	}

	/* Davies-Meyer feed-forward (mod 2^32) makes compression one-way. */
	state[0] += a;
	state[1] += b;
	state[2] += c;
	state[3] += d;
	state[4] += e;
	state[5] += f;
	state[6] += g;
	state[7] += h;
}

uint32_t dt_crc32c(const uint8_t* data, size_t len)
{
	if (!data && len > 0) return 0;

	/* Pre-conditioning ensures leading zero bytes affect the checksum. */
	uint32_t crc = 0xFFFFFFFFu;
	for (size_t i = 0; i < len; i++)
	{
		crc ^= (uint32_t)data[i];
		/* LSB-first GF(2) division by reflected Castagnoli polynomial 0x82F63B78u. */
		for (uint8_t bit = 0; bit < 8; bit++)
		{
			if ((crc & 1u) != 0)
			{
				crc = (crc >> 1) ^ 0x82F63B78u;
			}
			else
			{
				crc >>= 1;
			}
		}
	}
	/* Post-conditioning ensures trailing zero bytes affect the checksum. */
	return ~crc;
}

void bt_sha256(const uint8_t* data, size_t len, uint8_t out_hash[32])
{
	if (!out_hash) return;
	if (!data && len > 0)
	{
		memset(out_hash, 0, 32);
		return;
	}

	/* Initial hash values: first 32 bits of fractional parts of sqrt(2..19). */
	uint32_t state[8] = {
		0x6a09e667u, 0xbb67ae85u, 0x3c6ef372u, 0xa54ff53au,
		0x510e527fu, 0x9b05688cu, 0x1f83d9abu, 0x5be0cd19u
	};

	/* Compress every full 64-byte block. */
	size_t offset = 0;
	while (len - offset >= 64)
	{
		sha256_transform(state, data + offset);
		offset += 64;
	}

	/* Merkle-Damgard padding: 0x80 bit, zero fill, and 64-bit big-endian bit length.
	   Remainder < 56 fits in 1 block (64 B); >= 56 spills into 2 blocks (128 B). */
	uint8_t tail[128];
	memset(tail, 0, sizeof(tail));
	size_t rem = len - offset;
	if (rem > 0)
	{
		memcpy(tail, data + offset, rem);
	}
	tail[rem] = 0x80u;

	size_t total_pad_len = (rem < 56) ? 64u : 128u;
	uint64_t bit_len = (uint64_t)len * 8u;
	write_u64_be(tail + total_pad_len - 8, bit_len);

	sha256_transform(state, tail);
	if (total_pad_len == 128u)
	{
		sha256_transform(state, tail + 64);
	}

	for (size_t i = 0; i < 8; i++)
	{
		write_u32_be(out_hash + (i * 4), state[i]);
	}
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

	/* Zero entire buffer first so unused slots, reserved bytes, and checksum[16..19] are deterministic. */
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

	/* Verify CRC-32C on a zeroed-checksum copy before mutating out_node. */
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

	/* Zero entire buffer first so unused slots, reserved bytes, and checksum[16..19] are deterministic. */
	memset(out_buf, 0, DT_NODE_SIZE);
	write_u64_le(out_buf + 0, hdr->magic);
	write_u64_le(out_buf + 8, hdr->version);
	write_u64_le(out_buf + 16, hdr->bucket_id);
	write_u64_le(out_buf + 24, hdr->root_node_id);
	write_u64_le(out_buf + 32, hdr->depth);
	write_u64_le(out_buf + 40, hdr->entry_count);
	write_u64_le(out_buf + 48, hdr->node_count);
	write_u64_le(out_buf + 56, hdr->free_list_head);
	memset(out_buf + 100, 0, DT_NODE_SIZE - 100);

	/* SHA-256 covers 0..511 with bytes 64..99 zeroed; CRC-32C then covers SHA-256 as well. */
	bt_sha256(out_buf, DT_NODE_SIZE, out_buf + 64);

	uint32_t crc = dt_crc32c(out_buf, DT_NODE_SIZE);
	write_u32_le(out_buf + 96, crc);
	return DT_OK;
}

dt_status_t bt_header_deserialize(const uint8_t in_buf[DT_NODE_SIZE], bt_header_t* out_hdr)
{
	if (!in_buf || !out_hdr) return DT_ERR_NULL;

	/* Verify CRC-32C first (fast reject), then SHA-256, leaving out_hdr untouched on failure. */
	uint32_t stored_crc = read_u32_le(in_buf + 96);
	uint8_t tmp[DT_NODE_SIZE];
	memcpy(tmp, in_buf, DT_NODE_SIZE);
	memset(tmp + 96, 0, 4);
	if (dt_crc32c(tmp, DT_NODE_SIZE) != stored_crc) return DT_ERR_CORRUPT_CHECKSUM;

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
	out_hdr->crc32c = stored_crc;

	return DT_OK;
}