# DiskTree Integrity Checksums (`CRC-32C` & `SHA-256`)

This document explains every checksum and SHA-256 helper implemented in [`src/storage/disktree.c`](disktree.c), why HeliosDB uses these algorithms for on-disk `512 B` records, and links to the underlying mathematical specifications.

---

## 1. Why `CRC-32C` & `SHA-256`?

| Structure | Size | Integrity Field(s) | Purpose |
| :--- | :---: | :--- | :--- |
| **`dt_node_t`** | `512 B` | `checksum` (`uint32_t`, bytes `16..19`) — **CRC-32C** | Fast per-node disk corruption check on every B+ Tree read/write. |
| **`bt_header_t`** | `512 B` | `checksum[32]` (bytes `64..95`) — **SHA-256**<br>`crc32c` (`uint32_t`, bytes `96..99`) — **CRC-32C** | Dual-layer check for each `bucket_XX.bt` superblock (fast CRC-32C reject + strong 256-bit digest). |

**Design guarantees:**
- **CRC-32C (Castagnoli, `0x82F63B78u`)** is a primitive polynomial division in `GF(2)` that catches **100% of 1-, 2-, and 3-bit flips**, **all odd numbers of flipped bits**, and **all burst errors ≤ 32 bits** across a `512 B` block. It also maps directly to SSE4.2 / ARM hardware CRC instructions for future optimization.
- **SHA-256 (FIPS 180-4)** adds a cryptographic 256-bit integrity digest (`2^-256` accidental collision probability) on the per-bucket file header.
- **Pure integer, deterministic math:** No floating-point (`sin`/`pow`/`double` rounding can differ across Windows/Linux or `-O0`/`-O2`) and no install-time timestamps (so database files remain portable across machines, restarts, and backups).
- **Explicit endianness:** DiskTree records on disk are **little-endian**; SHA-256 internally mandates **big-endian** 32-bit words and 64-bit bit-length padding.

---

## 2. Line-by-Line Walkthrough (`src/storage/disktree.c`)

### 2.1 Bit & Big-Endian Helpers

#### `rotr32(uint32_t x, uint32_t n)` (`L137–140`)
```c
return (x >> n) | (x << (32u - n));
```
Performs a **circular right rotation** on a 32-bit word (`0 < n < 32`). Unlike a plain shift (which discards bits), bits shifted off the right wrap around to the left, preserving entropy across SHA-256 rounds.

#### `read_u32_be(const uint8_t* const src)` (`L142–149`)
```c
uint32_t data = ((uint32_t)src[0] << 24);
data |= ((uint32_t)src[1] << 16);
data |= ((uint32_t)src[2] << 8);
data |= (uint32_t)src[3];
return data;
```
Reads 4 bytes in **big-endian** order (most significant byte at `src[0]`). Each byte is explicitly cast to `uint32_t` **before** shifting to prevent signed 32-bit `int` shift UB. Used to load SHA-256 message words `w[0..15]`.

#### `write_u32_be(uint8_t* dst, uint32_t val)` (`L151–157`)
Writes a 32-bit integer most-significant byte first into `dst[0..3]`. Used to emit the final 32-byte digest from `state[0..7]`.

#### `write_u64_be(uint8_t* dst, uint64_t val)` (`L159–169`)
Writes a 64-bit unsigned integer most-significant byte first into `dst[0..7]`. Used to encode the message's total bit length (`len * 8`) at the end of the final SHA-256 padding block.

---

### 2.2 Round Constants: `sha256_k[64]` (`L172–181`)

`sha256_k[64]` holds the **64 fixed FIPS 180-4 round constants** — the first 32 bits of the fractional parts of the **cube roots** (`∛p`) of the first 64 primes (`2, 3, 5, ..., 311`).
- Example: `∛2 ≈ 1.2599210499...` → `0.2599210499... × 2^32 ≈ 0x428a2f98`.
- These are *"nothing-up-my-sleeve"* constants (verifiable by anyone) and break round-to-round symmetry so even an all-zero block mixes completely.

---

### 2.3 Block Compression: `sha256_transform(uint32_t state[8], const uint8_t block[64])` (`L183–237`)

Compresses one 64-byte (`512`-bit) message block into the 8-word (`256`-bit) hash state:

1. **Message schedule (`L186–196`):**
   - `w[0..15]` loads the 64-byte block as 16 big-endian 32-bit words via `read_u32_be`.
   - `w[16..63]` expands them to 64 words using bitwise rotate/shift mixers:
     - `s0 = ROTR(w[i-15], 7) ^ ROTR(w[i-15], 18) ^ (w[i-15] >> 3)`
     - `s1 = ROTR(w[i-2], 17) ^ ROTR(w[i-2], 19) ^ (w[i-2] >> 10)`
     - `w[i] = w[i-16] + s0 + w[i-7] + s1` (mod `2^32`)
   - Ensures every input bit influences many later rounds.

2. **Working registers (`L198–205`):**
   - Copies `state[0..7]` into local variables `a..h`.

3. **64 compression rounds (`L208–225`):**
   - `s1 = ROTR(e, 6) ^ ROTR(e, 11) ^ ROTR(e, 25)` — big sigma Σ₁ diffusion on `e`.
   - `ch = (e & f) ^ ((~e) & g)` — **Choose**: per bit, selects `f` if `e == 1`, else `g`.
   - `temp1 = h + s1 + ch + sha256_k[i] + w[i]` — injects round constant and message word.
   - `s0 = ROTR(a, 2) ^ ROTR(a, 13) ^ ROTR(a, 22)` — big sigma Σ₀ diffusion on `a`.
   - `maj = (a & b) ^ (a & c) ^ (b & c)` — **Majority**: per bit, outputs `1` if ≥ 2 of `(a, b, c)` are `1`.
   - `temp2 = s0 + maj`.
   - Shifts the register window down by one slot (`h=g, g=f, f=e, e=d+temp1, d=c, c=b, b=a, a=temp1+temp2`).

4. **Feed-forward (`L228–235`):**
   - Adds `a..h` back into `state[0..7]` modulo `2^32` (Davies–Meyer construction), making the compression function **one-way**.

---

### 2.4 Node Checksum: `dt_crc32c(const uint8_t* data, size_t len)` (`L239–264`)

Computes the reflected Castagnoli CRC-32C checksum (bit-by-bit polynomial division over `GF(2)`):

1. **Null guard (`L241`):**
   - `if (!data && len > 0) return 0;` prevents null dereference.
2. **Pre-conditioning (`L244`):**
   - `uint32_t crc = 0xFFFFFFFFu;` — initializing to all `1`s ensures leading `0x00` bytes change the checksum (e.g., `{0, 5}` ≠ `{5}`).
3. **Byte injection (`L247`):**
   - `crc ^= (uint32_t)data[i];` — XORs the next byte into the low 8 bits (in `GF(2)`, addition and subtraction are both XOR).
4. **LSB-first polynomial division (`L249–259`):**
   - Loops 8 times per byte.
   - If the outgoing LSB is `1` (`(crc & 1u) != 0`), shifts right by 1 and XORs with **`0x82F63B78u`** (the bit-reversed form of the Castagnoli polynomial `0x1EDC6F41`).
   - Otherwise, shifts right by 1 (`crc >>= 1`).
5. **Post-conditioning (`L262`):**
   - `return ~crc;` — final bitwise inversion ensures trailing `0x00` bytes also change the checksum.

---

### 2.5 Header Digest: `bt_sha256(const uint8_t* data, size_t len, uint8_t out_hash[32])` (`L266–313`)

1. **Null guards (`L268–273`):**
   - Safe no-op if `out_hash == NULL`. Zeroes `out_hash[0..31]` if `data == NULL && len > 0`.
2. **Initial hash value `state[0..7]` (`L276–279`):**
   - First 32 bits of the fractional parts of the **square roots** of the first 8 primes (`√2, √3, √5, √7, √11, √13, √17, √19`).
3. **Full 64-byte block loop (`L282–287`):**
   - Feeds every full `64 B` chunk into `sha256_transform`. (For a `512 B` header, this executes `8` times.)
4. **Merkle–Damgård padding (`L291–306`):**
   - Copies the leftover `rem = len - offset` bytes (`0..63`) into a zeroed `tail[128]`.
   - Appends the marker bit `tail[rem] = 0x80u` (binary `10000000`).
   - Needs 8 bytes at the end for the 64-bit big-endian bit length (`len * 8`):
     - If `rem < 56`: `1` final block (`64 B`). *(For `512 B`, `rem == 0`, so 1 padding block.)*
     - If `rem >= 56`: spills into `2` final blocks (`128 B`).
   - Writes `bit_len` with `write_u64_be` and compresses the 1 or 2 tail blocks.
5. **Digest output (`L308–311`):**
   - Writes `state[0..7]` in big-endian into `out_hash[0..31]`.

---

## 3. Byte Coverage & Verification Order

- **`dt_node_t` (`512 B`):**
  - **Serialize:** Zero full `512 B` → pack header & body (bytes `16..19` remain `0`) → compute `dt_crc32c(out_buf, 512)` → write at `16..19`.
  - **Deserialize:** Copy to local `tmp[512]`, zero `tmp[16..19]`, verify `dt_crc32c` **before** modifying `out_node`. Mismatch returns `DT_ERR_CORRUPT_CHECKSUM`.
- **`bt_header_t` (`512 B`):**
  - **Serialize:** Zero full `512 B` → pack `magic..free_list_head` (`0..63`) & zero `100..511` → compute `bt_sha256(out_buf, 512, out_buf + 64)` (with `64..99` zeroed) → compute `dt_crc32c(out_buf, 512)` (covering SHA-256, with `96..99` zeroed) → write at `96..99`.
  - **Deserialize:** Verify `CRC-32C` first (fast reject) → zero `64..95` and verify `SHA-256` → validate `magic` & `version` → unpack into `out_hdr`. Any failure leaves `out_hdr` untouched.

---

## 4. Verified Test Vectors (`tests/test_disktree.c`)

| Algorithm | Input | Expected Output |
| :--- | :--- | :--- |
| **CRC-32C** | `"123456789"` (`9 B`) | `0xE3069283` |
| **SHA-256** | `""` (`0 B`) | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` |
| **SHA-256** | `"abc"` (`3 B`) | `ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad` |
| **SHA-256** | `"abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"` (`56 B`, 2-block pad) | `248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1` |

---

## 5. Mathematical Guides & Standards

- **NIST FIPS 180-4 (Secure Hash Standard — SHA-256 specification):**
  https://csrc.nist.gov/pubs/fips/180-4/upd1/final
- **NIST Cryptographic Algorithm Validation Program (official SHA-256 test vectors):**
  https://csrc.nist.gov/projects/cryptographic-algorithm-validation-program/secure-hashing
- **IETF RFC 3385 — Internet Protocol Small Computer System Interface (iSCSI) Cyclic Redundancy Check (CRC-32C / Castagnoli analysis):**
  https://datatracker.ietf.org/doc/html/rfc3385
- **Philip Koopman (Carnegie Mellon University) — Best CRC Polynomials (Hamming distance vs. payload length):**
  https://users.ece.cmu.edu/~koopman/crc/
- **Ross N. Williams — *A Painless Guide to CRC Error Detection Algorithms*:**
  http://www.ross.net/crc/download/crc_v3.txt
