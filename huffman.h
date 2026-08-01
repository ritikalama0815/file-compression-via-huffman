#ifndef HUFFMAN_H
#define HUFFMAN_H

#include <string>
#include <vector>
#include <unordered_map>
#include <cstdint>

// Huffman is one of the earliest examples of a "greedy" algorithm that is
// provably optimal: repeatedly merge the two least-frequent symbols into a
// new node until only one (the root) remains. Frequent bytes end up near
// the root -> short codes; rare bytes end up deep -> long codes.
class Huffman {
public:
    // Compress inputPath into a custom .huf binary at outputPath.
    void compress(const std::string& inputPath, const std::string& outputPath);

    // Reverse the process. Throws std::runtime_error on a malformed file.
    void decompress(const std::string& inputPath, const std::string& outputPath);

private:
    struct Node {
        unsigned char byte;   // meaningful only when left == right == nullptr
        uint64_t freq;
        Node* left;
        Node* right;

        Node(unsigned char b, uint64_t f, Node* l = nullptr, Node* r = nullptr)
            : byte(b), freq(f), left(l), right(r) {}

        bool isLeaf() const { return left == nullptr && right == nullptr; }
    };

    // Builds the tree from a (byte, frequency) table using a min-priority
    // queue. The table must be in a fixed, reproducible order (we use
    // ascending byte value) so that compress() and decompress() build
    // *identical* trees from the same frequencies.
    Node* buildTree(const std::vector<std::pair<unsigned char, uint64_t>>& freqTable);

    // Walks the tree recording the bit-path to each leaf ('0' = left,
    // '1' = right). A single-symbol file is a special case: the tree is
    // just one leaf, so we force its code to "0".
    void generateCodes(Node* node, std::string code,
                        std::unordered_map<unsigned char, std::string>& codes);

    void freeTree(Node* node);
};

#endif // HUFFMAN_H
