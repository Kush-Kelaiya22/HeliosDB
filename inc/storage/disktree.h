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

#ifdef __cplusplus
extern "C" {
#endif

	typedef enum : uint16_t
	{
		dt_node_root_t,
		dt_node_internal_t,
		dt_node_leaf_t
	}dt_node_type_t;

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
		// to be filled later
	} bt_header_t;

#ifdef __cplusplus
}
#endif

#endif // __DISKTREE__