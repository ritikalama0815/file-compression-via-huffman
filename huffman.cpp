#include "huffman.h"

#include <fstream>
#include <queue>
#include <vector>
#include <array>
#include <stdexcept>
#include <algorithm>

namespace {

// ---------------------------------------------------------------------
// Bit-level I/O
//
// Files are made of bytes, but Huffman codes are arbitrary-length bit
// strings. BitWriter accumulates bits into a byte buffer and flushes a
// full byte to the stream as soon as it's ready. BitReader does the
// reverse: pull a byte, hand out its bits one at a time, refill on empty.
// ---------------------------------------------------------------------

class BitWriter {
public:
    explicit BitWriter(std::ofstream& out) : out_(out) {}

    void writeBit(int bit) {
        buffer_ = static_cast<unsigned char>((buffer_ << 1) | (bit & 1));
        ++bitCount_;
        if (bitCount_ == 8) {
            out_.put(static_cast<char>(buffer_));
            buffer_ = 0;
            bitCount_ = 0;
        }
    }

    void writeBits(const std::string& bits) {
        for (char c : bits) writeBit(c - '0');
    }

    // Pads the final partial byte with zero bits and writes it out.
    void flush() {
        if (bitCount_ > 0) {
            buffer_ = static_cast<unsigned char>(buffer_ << (8 - bitCount_));
            out_.put(static_cast<char>(buffer_));
            buffer_ = 0;
            bitCount_ = 0;
        }
    }

private:
    std::ofstream& out_;
    unsigned char buffer_ = 0;
    int bitCount_ = 0;
};

class BitReader {
public:
    explicit BitReader(std::ifstream& in) : in_(in) {}

    // Returns 0 or 1, or -1 at end of stream.
    int readBit() {
        if (bitCount_ == 0) {
            int c = in_.get();
            if (c == EOF) return -1;
            buffer_ = static_cast<unsigned char>(c);
            bitCount_ = 8;
        }
        --bitCount_;
        return (buffer_ >> bitCount_) & 1;
    }

private:
    std::ifstream& in_;
    unsigned char buffer_ = 0;
    int bitCount_ = 0;
};

// ---------------------------------------------------------------------
// Container file format
//
//   4 bytes   magic       "HUF1"
//   8 bytes   originalSize (uint64_t, little-endian via raw write)
//   2 bytes   symbolCount  (uint16_t) -- 0 means "empty input file"
//   symbolCount * (1 byte symbol + 8 bytes frequency)
//   ...packed Huffman-coded bits for the payload...
//
// We store frequencies (not the tree shape or the codes themselves)
// because the decoder rebuilds the *exact* same tree by re-running the
// same greedy merge algorithm on the same frequencies in the same
// order. That keeps the header small: O(distinct bytes) instead of
// O(file size).
// ---------------------------------------------------------------------

constexpr char kMagic[4] = {'H', 'U', 'F', '1'};

void writeU64(std::ofstream& out, uint64_t v) {
    out.write(reinterpret_cast<const char*>(&v), sizeof(v));
}

uint64_t readU64(std::ifstream& in) {
    uint64_t v = 0;
    in.read(reinterpret_cast<char*>(&v), sizeof(v));
    return v;
}

void writeU16(std::ofstream& out, uint16_t v) {
    out.write(reinterpret_cast<const char*>(&v), sizeof(v));
}

uint16_t readU16(std::ifstream& in) {
    uint16_t v = 0;
    in.read(reinterpret_cast<char*>(&v), sizeof(v));
    return v;
}

} // namespace

Huffman::Node* Huffman::buildTree(
    const std::vector<std::pair<unsigned char, uint64_t>>& freqTable) {
    struct Compare {
        bool operator()(const Node* a, const Node* b) const {
            return a->freq > b->freq; // min-heap: smallest frequency first
        }
    };
    std::priority_queue<Node*, std::vector<Node*>, Compare> pq;

    for (const auto& [byte, freq] : freqTable) {
        pq.push(new Node(byte, freq));
    }

    if (pq.empty()) return nullptr;

    // Classic Huffman merge: repeatedly combine the two rarest nodes.
    while (pq.size() > 1) {
        Node* a = pq.top(); pq.pop();
        Node* b = pq.top(); pq.pop();
        pq.push(new Node(0, a->freq + b->freq, a, b));
    }

    return pq.top(); // root (may itself be a leaf if only 1 symbol)
}

void Huffman::generateCodes(Node* node, std::string code,
                             std::unordered_map<unsigned char, std::string>& codes) {
    if (!node) return;

    if (node->isLeaf()) {
        // Single-symbol edge case: root is a leaf, code would otherwise
        // be empty. Force "0" so the file still contains meaningful bits.
        codes[node->byte] = code.empty() ? "0" : code;
        return;
    }
    generateCodes(node->left, code + "0", codes);
    generateCodes(node->right, code + "1", codes);
}

void Huffman::freeTree(Node* node) {
    if (!node) return;
    freeTree(node->left);
    freeTree(node->right);
    delete node;
}

void Huffman::compress(const std::string& inputPath, const std::string& outputPath) {
    std::ifstream in(inputPath, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open input file: " + inputPath);

    std::vector<unsigned char> data((std::istreambuf_iterator<char>(in)),
                                     std::istreambuf_iterator<char>());
    in.close();

    // 1) Frequency table (fixed order: ascending byte value, 0..255).
    std::array<uint64_t, 256> freq{};
    for (unsigned char b : data) freq[b]++;

    std::vector<std::pair<unsigned char, uint64_t>> freqTable;
    for (int i = 0; i < 256; ++i) {
        if (freq[i] > 0) freqTable.emplace_back(static_cast<unsigned char>(i), freq[i]);
    }

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot open output file: " + outputPath);

    out.write(kMagic, 4);
    writeU64(out, data.size());
    writeU16(out, static_cast<uint16_t>(freqTable.size()));
    for (const auto& [byte, f] : freqTable) {
        out.put(static_cast<char>(byte));
        writeU64(out, f);
    }

    if (data.empty()) return; // header alone fully describes an empty file

    // 2) Build tree, derive codes, encode.
    Node* root = buildTree(freqTable);
    std::unordered_map<unsigned char, std::string> codes;
    generateCodes(root, "", codes);

    BitWriter bw(out);
    for (unsigned char b : data) bw.writeBits(codes[b]);
    bw.flush();

    freeTree(root);
}

void Huffman::decompress(const std::string& inputPath, const std::string& outputPath) {
    std::ifstream in(inputPath, std::ios::binary);
    if (!in) throw std::runtime_error("Cannot open input file: " + inputPath);

    char magic[4];
    in.read(magic, 4);
    if (in.gcount() != 4 || std::string(magic, 4) != std::string(kMagic, 4)) {
        throw std::runtime_error("Not a valid .huf file (bad magic number)");
    }

    uint64_t originalSize = readU64(in);
    uint16_t symbolCount = readU16(in);

    std::vector<std::pair<unsigned char, uint64_t>> freqTable;
    freqTable.reserve(symbolCount);
    for (uint16_t i = 0; i < symbolCount; ++i) {
        int c = in.get();
        if (c == EOF) throw std::runtime_error("Truncated header in .huf file");
        unsigned char byte = static_cast<unsigned char>(c);
        uint64_t f = readU64(in);
        freqTable.emplace_back(byte, f);
    }

    std::ofstream out(outputPath, std::ios::binary);
    if (!out) throw std::runtime_error("Cannot open output file: " + outputPath);

    if (originalSize == 0) return; // empty original file, nothing more to do

    // Rebuild the *exact* tree compress() used, since freqTable is in the
    // same ascending-byte-value order it was written in.
    Node* root = buildTree(freqTable);

    if (root->isLeaf()) {
        // Single distinct symbol repeated originalSize times; every code
        // is "0" and the bitstream is just originalSize zero bits.
        BitReader br(in);
        for (uint64_t i = 0; i < originalSize; ++i) {
            br.readBit();
            out.put(static_cast<char>(root->byte));
        }
        freeTree(root);
        return;
    }

    BitReader br(in);
    uint64_t written = 0;
    Node* cur = root;
    int bit;
    while (written < originalSize && (bit = br.readBit()) != -1) {
        cur = (bit == 0) ? cur->left : cur->right;
        if (cur->isLeaf()) {
            out.put(static_cast<char>(cur->byte));
            ++written;
            cur = root;
        }
    }

    if (written != originalSize) {
        freeTree(root);
        throw std::runtime_error("Corrupt .huf file: bitstream ended early");
    }

    freeTree(root);
}
