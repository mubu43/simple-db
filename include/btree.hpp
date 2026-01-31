#ifndef SIMPLEDB_BTREE_HPP
#define SIMPLEDB_BTREE_HPP

#include <cstdint>
#include <string>
#include <vector>
#include <optional>
#include <memory>
#include <functional>

namespace simpledb {

// B-Tree order (minimum degree)
// Each node can have at most 2*ORDER - 1 keys and 2*ORDER children
// Each non-root node has at least ORDER - 1 keys
constexpr int BTREE_ORDER = 64;

/**
 * @brief Represents a B-Tree node
 * 
 * For leaf nodes: values contain file offsets to records
 * For internal nodes: children contain pointers to child nodes
 */
class BTreeNode {
public:
    bool isLeaf;
    std::vector<std::string> keys;
    std::vector<uint64_t> values;  // File offsets (only for leaf nodes)
    std::vector<std::shared_ptr<BTreeNode>> children;  // Child pointers (only for internal nodes)
    
    BTreeNode(bool leaf = true) : isLeaf(leaf) {
        keys.reserve(2 * BTREE_ORDER - 1);
        if (leaf) {
            values.reserve(2 * BTREE_ORDER - 1);
        } else {
            children.reserve(2 * BTREE_ORDER);
        }
    }
    
    /**
     * @brief Check if node is full
     */
    bool isFull() const {
        return keys.size() >= 2 * BTREE_ORDER - 1;
    }
    
    /**
     * @brief Get the number of keys
     */
    size_t keyCount() const {
        return keys.size();
    }
};

/**
 * @brief B-Tree index for O(log n) key lookups
 * 
 * The B-Tree stores (key, file_offset) pairs where:
 * - key: The string key for the record
 * - file_offset: Position of the record in the data file
 * 
 * Properties:
 * - All leaves are at the same level
 * - Each node (except root) has at least ORDER-1 keys
 * - Each node has at most 2*ORDER-1 keys
 * - Self-balancing on insert and delete
 */
class BTree {
public:
    BTree();
    ~BTree() = default;
    
    /**
     * @brief Search for a key in the B-Tree
     * @param key The key to search for
     * @return The file offset if found, nullopt otherwise
     */
    std::optional<uint64_t> search(const std::string& key) const;
    
    /**
     * @brief Insert a key-value pair into the B-Tree
     * @param key The key to insert
     * @param offset The file offset of the record
     */
    void insert(const std::string& key, uint64_t offset);
    
    /**
     * @brief Update the offset for an existing key
     * @param key The key to update
     * @param newOffset The new file offset
     * @return true if key was found and updated
     */
    bool update(const std::string& key, uint64_t newOffset);
    
    /**
     * @brief Remove a key from the B-Tree
     * @param key The key to remove
     * @return true if key was found and removed
     */
    bool remove(const std::string& key);
    
    /**
     * @brief Check if a key exists in the B-Tree
     * @param key The key to check
     * @return true if key exists
     */
    bool exists(const std::string& key) const;
    
    /**
     * @brief Get the number of keys in the B-Tree
     */
    size_t size() const { return size_; }
    
    /**
     * @brief Check if the B-Tree is empty
     */
    bool empty() const { return size_ == 0; }
    
    /**
     * @brief Clear all keys from the B-Tree
     */
    void clear();
    
    /**
     * @brief Iterate over all key-value pairs in sorted order
     * @param callback Function to call for each pair
     */
    void forEach(std::function<void(const std::string&, uint64_t)> callback) const;
    
    /**
     * @brief Range query: find all keys in [startKey, endKey]
     * @param startKey The start of the range (inclusive)
     * @param endKey The end of the range (inclusive)
     * @return Vector of (key, offset) pairs
     */
    std::vector<std::pair<std::string, uint64_t>> range(
        const std::string& startKey,
        const std::string& endKey) const;
    
    /**
     * @brief Get the height of the B-Tree
     */
    int height() const;
    
    /**
     * @brief Get the root node (for persistence)
     */
    std::shared_ptr<BTreeNode> getRoot() const { return root_; }
    
    /**
     * @brief Set the root node (for loading from disk)
     */
    void setRoot(std::shared_ptr<BTreeNode> root, size_t size) {
        root_ = root;
        size_ = size;
    }

private:
    std::shared_ptr<BTreeNode> root_;
    size_t size_ = 0;
    
    /**
     * @brief Search for a key in a subtree
     */
    std::optional<uint64_t> searchNode(const BTreeNode* node, const std::string& key) const;
    
    /**
     * @brief Insert into a non-full node
     */
    void insertNonFull(BTreeNode* node, const std::string& key, uint64_t offset);
    
    /**
     * @brief Split a full child node
     */
    void splitChild(BTreeNode* parent, int index);
    
    /**
     * @brief Update a key in a subtree
     */
    bool updateNode(BTreeNode* node, const std::string& key, uint64_t newOffset);
    
    /**
     * @brief Remove a key from a subtree
     */
    bool removeFromNode(BTreeNode* node, const std::string& key);
    
    /**
     * @brief Remove key from a leaf node
     */
    void removeFromLeaf(BTreeNode* node, int idx);
    
    /**
     * @brief Remove key from an internal node
     */
    void removeFromNonLeaf(BTreeNode* node, int idx);
    
    /**
     * @brief Get predecessor of a key
     */
    std::pair<std::string, uint64_t> getPredecessor(BTreeNode* node, int idx);
    
    /**
     * @brief Get successor of a key
     */
    std::pair<std::string, uint64_t> getSuccessor(BTreeNode* node, int idx);
    
    /**
     * @brief Fill a child node that has fewer than ORDER-1 keys
     */
    void fill(BTreeNode* node, int idx);
    
    /**
     * @brief Borrow a key from the previous sibling
     */
    void borrowFromPrev(BTreeNode* node, int idx);
    
    /**
     * @brief Borrow a key from the next sibling
     */
    void borrowFromNext(BTreeNode* node, int idx);
    
    /**
     * @brief Merge child[idx] with child[idx+1]
     */
    void merge(BTreeNode* node, int idx);
    
    /**
     * @brief In-order traversal helper
     */
    void forEachNode(const BTreeNode* node,
                     std::function<void(const std::string&, uint64_t)>& callback) const;
    
    /**
     * @brief Range query helper
     */
    void rangeNode(const BTreeNode* node,
                   const std::string& startKey,
                   const std::string& endKey,
                   std::vector<std::pair<std::string, uint64_t>>& result) const;
    
    /**
     * @brief Calculate height recursively
     */
    int heightNode(const BTreeNode* node) const;
};

} // namespace simpledb

#endif // SIMPLEDB_BTREE_HPP
