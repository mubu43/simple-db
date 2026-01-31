#include "btree.hpp"
#include <algorithm>

namespace simpledb {

BTree::BTree() : root_(std::make_shared<BTreeNode>(true)), size_(0) {
}

std::optional<uint64_t> BTree::search(const std::string& key) const {
    return searchNode(root_.get(), key);
}

std::optional<uint64_t> BTree::searchNode(const BTreeNode* node, const std::string& key) const {
    if (!node) return std::nullopt;
    
    // Find the first key greater than or equal to key
    size_t i = 0;
    while (i < node->keys.size() && key > node->keys[i]) {
        i++;
    }
    
    // If key is found
    if (i < node->keys.size() && key == node->keys[i]) {
        if (node->isLeaf) {
            return node->values[i];
        }
        // For internal nodes, key points to left subtree
        return node->values[i];
    }
    
    // If leaf node, key not found
    if (node->isLeaf) {
        return std::nullopt;
    }
    
    // Search in appropriate child
    return searchNode(node->children[i].get(), key);
}

void BTree::insert(const std::string& key, uint64_t offset) {
    // Check if key already exists
    if (exists(key)) {
        update(key, offset);
        return;
    }
    
    // If root is full, split it
    if (root_->isFull()) {
        auto newRoot = std::make_shared<BTreeNode>(false);
        newRoot->children.push_back(root_);
        splitChild(newRoot.get(), 0);
        root_ = newRoot;
    }
    
    insertNonFull(root_.get(), key, offset);
    size_++;
}

void BTree::insertNonFull(BTreeNode* node, const std::string& key, uint64_t offset) {
    int i = static_cast<int>(node->keys.size()) - 1;
    
    if (node->isLeaf) {
        // Find position to insert
        while (i >= 0 && key < node->keys[i]) {
            i--;
        }
        i++;
        
        // Insert key and value
        node->keys.insert(node->keys.begin() + i, key);
        node->values.insert(node->values.begin() + i, offset);
    } else {
        // Find child to insert into
        while (i >= 0 && key < node->keys[i]) {
            i--;
        }
        i++;
        
        // Split child if full
        if (node->children[i]->isFull()) {
            splitChild(node, i);
            if (key > node->keys[i]) {
                i++;
            }
        }
        
        insertNonFull(node->children[i].get(), key, offset);
    }
}

void BTree::splitChild(BTreeNode* parent, int index) {
    auto fullChild = parent->children[index];
    auto newChild = std::make_shared<BTreeNode>(fullChild->isLeaf);
    
    int mid = BTREE_ORDER - 1;
    
    // Move keys from full child to new child
    for (size_t i = mid + 1; i < fullChild->keys.size(); i++) {
        newChild->keys.push_back(fullChild->keys[i]);
    }
    
    if (fullChild->isLeaf) {
        // Move values
        for (size_t i = mid + 1; i < fullChild->values.size(); i++) {
            newChild->values.push_back(fullChild->values[i]);
        }
        fullChild->values.resize(mid + 1);
    } else {
        // Move values (for internal nodes, values store child info differently)
        for (size_t i = mid + 1; i < fullChild->values.size(); i++) {
            newChild->values.push_back(fullChild->values[i]);
        }
        fullChild->values.resize(mid + 1);
        
        // Move children
        for (size_t i = mid + 1; i < fullChild->children.size(); i++) {
            newChild->children.push_back(fullChild->children[i]);
        }
        fullChild->children.resize(mid + 1);
    }
    
    // Middle key moves up to parent
    std::string midKey = fullChild->keys[mid];
    uint64_t midValue = fullChild->isLeaf ? fullChild->values[mid] : 0;
    
    fullChild->keys.resize(mid);
    if (fullChild->isLeaf) {
        fullChild->values.resize(mid);
    }
    
    // Insert middle key into parent
    parent->keys.insert(parent->keys.begin() + index, midKey);
    if (parent->values.size() <= static_cast<size_t>(index)) {
        parent->values.push_back(midValue);
    } else {
        parent->values.insert(parent->values.begin() + index, midValue);
    }
    
    // Add new child to parent
    parent->children.insert(parent->children.begin() + index + 1, newChild);
}

bool BTree::update(const std::string& key, uint64_t newOffset) {
    return updateNode(root_.get(), key, newOffset);
}

bool BTree::updateNode(BTreeNode* node, const std::string& key, uint64_t newOffset) {
    if (!node) return false;
    
    size_t i = 0;
    while (i < node->keys.size() && key > node->keys[i]) {
        i++;
    }
    
    if (i < node->keys.size() && key == node->keys[i]) {
        node->values[i] = newOffset;
        return true;
    }
    
    if (node->isLeaf) {
        return false;
    }
    
    return updateNode(node->children[i].get(), key, newOffset);
}

bool BTree::remove(const std::string& key) {
    if (!root_ || root_->keys.empty()) {
        return false;
    }
    
    bool result = removeFromNode(root_.get(), key);
    
    if (result) {
        size_--;
        
        // If root becomes empty after deletion
        if (root_->keys.empty()) {
            if (!root_->isLeaf && !root_->children.empty()) {
                root_ = root_->children[0];
            }
        }
    }
    
    return result;
}

bool BTree::removeFromNode(BTreeNode* node, const std::string& key) {
    size_t idx = 0;
    while (idx < node->keys.size() && node->keys[idx] < key) {
        idx++;
    }
    
    // Key is in this node
    if (idx < node->keys.size() && node->keys[idx] == key) {
        if (node->isLeaf) {
            removeFromLeaf(node, idx);
        } else {
            removeFromNonLeaf(node, idx);
        }
        return true;
    }
    
    // Key is not in this node
    if (node->isLeaf) {
        return false;
    }
    
    // Ensure child has enough keys
    bool lastChild = (idx == node->keys.size());
    
    if (node->children[idx]->keys.size() < BTREE_ORDER) {
        fill(node, idx);
    }
    
    // If last child was merged, recurse on previous child
    if (lastChild && idx > node->keys.size()) {
        return removeFromNode(node->children[idx - 1].get(), key);
    }
    
    return removeFromNode(node->children[idx].get(), key);
}

void BTree::removeFromLeaf(BTreeNode* node, int idx) {
    node->keys.erase(node->keys.begin() + idx);
    node->values.erase(node->values.begin() + idx);
}

void BTree::removeFromNonLeaf(BTreeNode* node, int idx) {
    std::string key = node->keys[idx];
    
    // If left child has enough keys, get predecessor
    if (node->children[idx]->keys.size() >= BTREE_ORDER) {
        auto [predKey, predValue] = getPredecessor(node, idx);
        node->keys[idx] = predKey;
        node->values[idx] = predValue;
        removeFromNode(node->children[idx].get(), predKey);
    }
    // If right child has enough keys, get successor
    else if (node->children[idx + 1]->keys.size() >= BTREE_ORDER) {
        auto [succKey, succValue] = getSuccessor(node, idx);
        node->keys[idx] = succKey;
        node->values[idx] = succValue;
        removeFromNode(node->children[idx + 1].get(), succKey);
    }
    // Merge children
    else {
        merge(node, idx);
        removeFromNode(node->children[idx].get(), key);
    }
}

std::pair<std::string, uint64_t> BTree::getPredecessor(BTreeNode* node, int idx) {
    BTreeNode* current = node->children[idx].get();
    while (!current->isLeaf) {
        current = current->children.back().get();
    }
    return {current->keys.back(), current->values.back()};
}

std::pair<std::string, uint64_t> BTree::getSuccessor(BTreeNode* node, int idx) {
    BTreeNode* current = node->children[idx + 1].get();
    while (!current->isLeaf) {
        current = current->children.front().get();
    }
    return {current->keys.front(), current->values.front()};
}

void BTree::fill(BTreeNode* node, int idx) {
    // Borrow from left sibling
    if (idx > 0 && node->children[idx - 1]->keys.size() >= BTREE_ORDER) {
        borrowFromPrev(node, idx);
    }
    // Borrow from right sibling
    else if (idx < static_cast<int>(node->keys.size()) && 
             node->children[idx + 1]->keys.size() >= BTREE_ORDER) {
        borrowFromNext(node, idx);
    }
    // Merge with sibling
    else {
        if (idx < static_cast<int>(node->keys.size())) {
            merge(node, idx);
        } else {
            merge(node, idx - 1);
        }
    }
}

void BTree::borrowFromPrev(BTreeNode* node, int idx) {
    auto child = node->children[idx];
    auto sibling = node->children[idx - 1];
    
    // Move all keys in child one step right
    child->keys.insert(child->keys.begin(), node->keys[idx - 1]);
    
    if (child->isLeaf) {
        child->values.insert(child->values.begin(), sibling->values.back());
        node->values[idx - 1] = sibling->values.back();
    } else {
        child->values.insert(child->values.begin(), node->values[idx - 1]);
        child->children.insert(child->children.begin(), sibling->children.back());
        sibling->children.pop_back();
    }
    
    node->keys[idx - 1] = sibling->keys.back();
    
    sibling->keys.pop_back();
    if (sibling->isLeaf) {
        sibling->values.pop_back();
    }
}

void BTree::borrowFromNext(BTreeNode* node, int idx) {
    auto child = node->children[idx];
    auto sibling = node->children[idx + 1];
    
    child->keys.push_back(node->keys[idx]);
    
    if (child->isLeaf) {
        child->values.push_back(sibling->values.front());
    } else {
        child->values.push_back(node->values[idx]);
        child->children.push_back(sibling->children.front());
        sibling->children.erase(sibling->children.begin());
    }
    
    node->keys[idx] = sibling->keys.front();
    if (!child->isLeaf) {
        node->values[idx] = sibling->values.front();
    }
    
    sibling->keys.erase(sibling->keys.begin());
    if (sibling->isLeaf) {
        sibling->values.erase(sibling->values.begin());
    }
}

void BTree::merge(BTreeNode* node, int idx) {
    auto child = node->children[idx];
    auto sibling = node->children[idx + 1];
    
    // Add key from parent
    child->keys.push_back(node->keys[idx]);
    if (!child->isLeaf) {
        child->values.push_back(node->values[idx]);
    }
    
    // Copy keys from sibling
    for (const auto& key : sibling->keys) {
        child->keys.push_back(key);
    }
    
    // Copy values
    for (auto val : sibling->values) {
        child->values.push_back(val);
    }
    
    // Copy children if internal node
    if (!child->isLeaf) {
        for (auto& c : sibling->children) {
            child->children.push_back(c);
        }
    }
    
    // Remove key from parent
    node->keys.erase(node->keys.begin() + idx);
    if (!node->values.empty() && idx < static_cast<int>(node->values.size())) {
        node->values.erase(node->values.begin() + idx);
    }
    node->children.erase(node->children.begin() + idx + 1);
}

bool BTree::exists(const std::string& key) const {
    return search(key).has_value();
}

void BTree::clear() {
    root_ = std::make_shared<BTreeNode>(true);
    size_ = 0;
}

void BTree::forEach(std::function<void(const std::string&, uint64_t)> callback) const {
    forEachNode(root_.get(), callback);
}

void BTree::forEachNode(const BTreeNode* node,
                        std::function<void(const std::string&, uint64_t)>& callback) const {
    if (!node) return;
    
    for (size_t i = 0; i < node->keys.size(); i++) {
        if (!node->isLeaf) {
            forEachNode(node->children[i].get(), callback);
        }
        callback(node->keys[i], node->values[i]);
    }
    
    if (!node->isLeaf && !node->children.empty()) {
        forEachNode(node->children.back().get(), callback);
    }
}

std::vector<std::pair<std::string, uint64_t>> BTree::range(
    const std::string& startKey,
    const std::string& endKey) const {
    
    std::vector<std::pair<std::string, uint64_t>> result;
    rangeNode(root_.get(), startKey, endKey, result);
    return result;
}

void BTree::rangeNode(const BTreeNode* node,
                      const std::string& startKey,
                      const std::string& endKey,
                      std::vector<std::pair<std::string, uint64_t>>& result) const {
    if (!node) return;
    
    for (size_t i = 0; i < node->keys.size(); i++) {
        if (!node->isLeaf && node->keys[i] >= startKey) {
            rangeNode(node->children[i].get(), startKey, endKey, result);
        }
        
        if (node->keys[i] >= startKey && node->keys[i] <= endKey) {
            result.emplace_back(node->keys[i], node->values[i]);
        }
        
        if (node->keys[i] > endKey) {
            return;
        }
    }
    
    if (!node->isLeaf && !node->children.empty()) {
        rangeNode(node->children.back().get(), startKey, endKey, result);
    }
}

int BTree::height() const {
    return heightNode(root_.get());
}

int BTree::heightNode(const BTreeNode* node) const {
    if (!node || node->isLeaf) {
        return 1;
    }
    return 1 + heightNode(node->children[0].get());
}

} // namespace simpledb
