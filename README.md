# Huffman Compressor

A small ZIP-style compressor built around Huffman coding. It's a complete,
working implementation, not a sketch — round-trip tested on text, binary,
empty, and single-symbol files.

## Build

```
make
```

This produces a `huff` binary. (Or manually: `g++ -std=c++17 -O2 -o huff src/main.cpp src/huffman.cpp`)

## Usage

```
./huff c input.txt output.huf     # compress
./huff d output.huf restored.txt  # decompress
```

## How it works

**1. Frequency count.** Read the whole file and count how often each byte
(0–255) appears.

**2. Build the Huffman tree with a priority queue.** Put one leaf node per
distinct byte into a min-heap keyed on frequency. Repeatedly pop the two
lowest-frequency nodes and merge them into a new internal node whose
frequency is their sum, then push it back. This is the classic greedy
Huffman algorithm — it provably produces an optimal prefix-free code.
After `n-1` merges, one node remains: the tree root.

**3. Derive codes.** Walk the tree from the root; each left branch appends
a `0`, each right branch a `1`. A leaf's code is its path from the root.
Frequent bytes end up near the root (short codes); rare bytes end up deep
(long codes) — that's the whole compression win.

**4. Bit-packed output.** A `BitWriter` packs the variable-length codes
into actual bytes (8 bits at a time), since C++ can't write partial bytes
to a stream directly. The file format stores:

```
4 bytes   magic "HUF1"
8 bytes   original file size
2 bytes   number of distinct symbols
for each symbol: 1 byte value + 8 bytes frequency
...packed Huffman-coded bits...
```

Only the *frequency table* is stored, not the tree shape or the codes
themselves — the decoder rebuilds an identical tree by re-running the same
merge algorithm on the same frequencies in the same order (ascending byte
value), which is why the tree comes out bit-for-bit identical both times.
This keeps the header small: proportional to the number of distinct bytes
(at most 256 entries), not the file size.

**5. Decompression.** Read the header, rebuild the tree, then use a
`BitReader` to pull one bit at a time, walking left/right down the tree.
Every time a leaf is hit, emit that byte and jump back to the root. Stop
once `original size` bytes have been emitted.

## Edge cases handled

- **Empty file** — header alone (`originalSize = 0`) fully describes it.
- **Single distinct byte repeated many times** — the tree collapses to a
  single leaf (no left/right branches to derive a code from), so that
  leaf's code is forced to `"0"` as a special case.
- **Incompressible/random data** — the output can end up slightly *larger*
  than the input, because of the header overhead and because Huffman
  can't invent redundancy that isn't there. This is correct, expected
  behavior for any entropy coder, not a bug.

## Complexity

- Building the tree: `O(k log k)` where `k` = number of distinct bytes (≤ 256).
- Encoding/decoding: `O(n)` where `n` = file size, since each bit is
  processed once.

