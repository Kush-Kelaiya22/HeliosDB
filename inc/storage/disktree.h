/**
 * @file    disktree.h
 * @brief   Disk-backed B+Tree index interface for HeliosDB storage engine.
 * @author  Kush-Kelaiya22 <kelaiyakush@gmail.com>
 * @blame   Kush-Kelaiya22
 * @date    2026-12-28 01:47:34 +05:30
 * @version 0.1.0
 */

#pragma once

#ifndef __DISKTREE__
#define __DISKTREE__
#include <stdint.h>
#include <stddef.h>

#define DT_NODE_SIZE       512u                    ///< Fixed on-disk size (bytes) of one node or bucket header.
#define DT_MAX_KEYS        29u                     ///< Maximum sorted keys stored per B+ Tree node (M = 29).
#define DT_MAX_CHILD       30u                     ///< Maximum child node IDs in an internal node (M + 1).
#define DT_INVALID_NODE_ID UINT64_MAX              ///< Sentinel value representing an absent node/leaf link.
#define DT_BT_MAGIC        0x5442484C494F5301ULL   ///< Magic identifier for HeliosDB per-bucket .bt files.
#define DT_BT_VERSION      1ULL                    ///< On-disk format version for bucket .bt files.
#define DT_FLAG_ROOT_LEAF  (1u << 0)               ///< Set on a dt_node_root_t while tree depth == 1 (leaf layout).

#ifdef __cplusplus
extern "C" {
#endif

	/**
	 * @brief   Role of a DiskTree B+ Tree node stored in a 512-byte slot.
	 * @note    When type is dt_node_root_t, check DT_FLAG_ROOT_LEAF in flags
	 *          to distinguish leaf layout (depth == 1) from internal layout.
	 */
	typedef enum : uint16_t
	{
		dt_node_root_t,
		dt_node_internal_t,
		dt_node_leaf_t
	}dt_node_type_t;

	/**
	 * @brief   Status codes returned by DiskTree node and header operations.
	 */
	typedef enum : uint8_t
	{
		DT_OK = 0,
		DT_ERR_NULL,
		DT_ERR_INVALID_TYPE,
		DT_ERR_KEY_OVERFLOW,
		DT_ERR_CORRUPT_CHECKSUM,
		DT_ERR_BAD_MAGIC,
		DT_ERR_BAD_VERSION
	} dt_status_t;

	/**
	 * @brief   Fixed 512-byte on-disk B+ Tree node (32 B header + 480 B union body).
	 * @note    Serialized explicitly in little-endian via dt_node_serialize();
	 *          checksum covers all 512 bytes with the checksum field zeroed.
	 *          Internal nodes hold M = 29 keys and 30 child node_ids; leaf nodes
	 *          hold doubly-linked prev/next IDs and 29 (key, r_id) entries where
	 *          r_id packs (48-bit page_id | 16-bit slot_id).
	 */
	typedef struct
	{
		uint64_t node_id;
		uint64_t parent_id;
		uint32_t checksum;
		dt_node_type_t type;
		uint16_t key_count;
		uint16_t flags;
		uint8_t reserved[6];
		union
		{
			struct
			{
				uint64_t keys[29];
				uint64_t child[30];
				uint64_t reserved;
			} node_internal_t;
			struct
			{
				uint64_t prev;
				uint64_t next;
				uint64_t keys[29];
				uint64_t r_id[29];
			} node_leaf_t;
		};
	} dt_node_t;

	/**
	 * @brief   Per-bucket file header stored at bytes 0..511 of bucket_XX.bt.
	 * @note    Over-aligned to 512 bytes via alignas(512). Allocate on the stack
	 *          or with _aligned_malloc / aligned_alloc — never plain malloc().
	 *          Node k begins at file offset 512 + (k * 512).
	 */
	typedef struct
	{
		alignas(512) uint64_t magic;
		uint64_t version;
		uint64_t bucket_id;
		uint64_t root_node_id;
		uint64_t depth;
		uint64_t entry_count;
		uint64_t node_count;
		uint64_t free_list_head;
		uint8_t checksum[32];
		uint32_t crc32c;
		// to be filled later
	} bt_header_t;

	static_assert(sizeof(dt_node_t) == DT_NODE_SIZE, "dt_node_t must be 512 bytes");
	static_assert(sizeof(bt_header_t) == DT_NODE_SIZE, "bt_header_t must be 512 bytes");

	/**
	 * @brief     Computes the Castagnoli CRC-32C checksum (poly 0x82F63B78) over a buffer.
	 * @param[in] data Pointer to the input bytes (returns 0 if NULL with len == 0).
	 * @param[in] len  Number of bytes to hash.
	 * @return    32-bit CRC-32C checksum.
	 */
	uint32_t dt_crc32c(const uint8_t* data, size_t len);

	/**
	 * @brief      Computes the FIPS 180-4 SHA-256 digest over a byte buffer.
	 * @param[in]  data     Pointer to the input bytes.
	 * @param[in]  len      Number of bytes to hash.
	 * @param[out] out_hash Destination buffer receiving the 32-byte digest.
	 */
	void bt_sha256(const uint8_t* data, size_t len, uint8_t out_hash[32]);

	/**
	 * @brief      Initializes a dt_node_t with zeroed payload, node type, and IDs.
	 * @param[out] node      Node struct to initialize.
	 * @param[in]  type      Node role (root, internal, or leaf).
	 * @param[in]  node_id   Local index of this node within its bucket .bt file.
	 * @param[in]  parent_id Parent node ID, or DT_INVALID_NODE_ID for the root.
	 * @return     DT_OK on success, DT_ERR_NULL if node is NULL, or DT_ERR_INVALID_TYPE.
	 * @note       Sets leaf prev/next to DT_INVALID_NODE_ID and sets DT_FLAG_ROOT_LEAF
	 *             when initializing a dt_node_root_t.
	 */
	dt_status_t dt_node_init(dt_node_t* node, dt_node_type_t type, uint64_t node_id, uint64_t parent_id);

	/**
	 * @brief      Serializes a dt_node_t into a deterministic 512-byte little-endian buffer.
	 * @param[in]  node    Source node to serialize (key_count must be <= DT_MAX_KEYS).
	 * @param[out] out_buf Destination 512-byte buffer (zeroed before packing).
	 * @return     DT_OK on success, DT_ERR_NULL, DT_ERR_INVALID_TYPE, or DT_ERR_KEY_OVERFLOW.
	 * @note       Writes CRC-32C at bytes 16..19 computed with those bytes zeroed.
	 */
	dt_status_t dt_node_serialize(const dt_node_t* node, uint8_t out_buf[DT_NODE_SIZE]);

	/**
	 * @brief      Verifies CRC-32C and deserializes a 512-byte buffer into a dt_node_t.
	 * @param[in]  in_buf   Source 512-byte little-endian buffer from disk.
	 * @param[out] out_node Destination node (unmodified if validation fails).
	 * @return     DT_OK on success, DT_ERR_NULL, DT_ERR_CORRUPT_CHECKSUM,
	 *             DT_ERR_INVALID_TYPE, or DT_ERR_KEY_OVERFLOW.
	 */
	dt_status_t dt_node_deserialize(const uint8_t in_buf[DT_NODE_SIZE], dt_node_t* out_node);

	/**
	 * @brief      Initializes a bt_header_t for an empty bucket .bt file.
	 * @param[out] hdr       Bucket header struct to initialize.
	 * @param[in]  bucket_id Bucket index in range 0..255.
	 * @return     DT_OK on success, or DT_ERR_NULL if hdr is NULL.
	 * @note       Sets magic, version, bucket_id, and initializes root_node_id and
	 *             free_list_head to DT_INVALID_NODE_ID with depth/counts at 0.
	 */
	dt_status_t bt_header_init(bt_header_t* hdr, uint64_t bucket_id);

	/**
	 * @brief      Serializes a bt_header_t into a deterministic 512-byte little-endian buffer.
	 * @param[in]  hdr     Source bucket header to serialize.
	 * @param[out] out_buf Destination 512-byte buffer (zeroed before packing).
	 * @return     DT_OK on success, or DT_ERR_NULL if hdr or out_buf is NULL.
	 * @note       Writes SHA-256 digest at bytes 64..95 (computed with 64..99 zeroed),
	 *             then CRC-32C at bytes 96..99 (covering SHA-256, with 96..99 zeroed).
	 */
	dt_status_t bt_header_serialize(const bt_header_t* hdr, uint8_t out_buf[DT_NODE_SIZE]);

	/**
	 * @brief      Verifies CRC-32C, SHA-256, magic, and version, then unpacks into a bt_header_t.
	 * @param[in]  in_buf  Source 512-byte little-endian buffer from offset 0 of bucket_XX.bt.
	 * @param[out] out_hdr Destination header (unmodified if validation fails).
	 * @return     DT_OK on success, DT_ERR_NULL, DT_ERR_CORRUPT_CHECKSUM,
	 *             DT_ERR_BAD_MAGIC, or DT_ERR_BAD_VERSION.
	 */
	dt_status_t bt_header_deserialize(const uint8_t in_buf[DT_NODE_SIZE], bt_header_t* out_hdr);

#ifdef __cplusplus
}
#endif

#endif // __DISKTREE__