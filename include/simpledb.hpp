#ifndef SIMPLEDB_HPP
#define SIMPLEDB_HPP

#include <cstdint>
#include <string>
#include <optional>
#include <mutex>
#include <memory>
#include <functional>
#include <vector>

#include "storage.hpp"
#include "btree.hpp"
#include "wal.hpp"

namespace simpledb {

/**
 * @brief Database statistics
 */
struct DBStats {
    uint64_t recordCount = 0;
    uint64_t fileSize = 0;
    uint64_t walSize = 0;
    int btreeHeight = 0;
};

/**
 * @brief SimpleDB - A simplified NoSQL Key-Value Database Engine
 * 
 * Features:
 * - CRUD operations (Create, Read, Update, Delete)
 * - Binary persistence to disk
 * - B-Tree indexing for O(log n) lookups
 * - Write-Ahead Logging for crash recovery
 * - Thread-safe operations
 * 
 * Usage:
 * @code
 * SimpleDB db;
 * db.open("mydata.db");
 * 
 * db.put("key1", "value1");
 * auto value = db.get("key1");
 * db.remove("key1");
 * 
 * db.close();
 * @endcode
 */
class SimpleDB {
public:
    SimpleDB();
    ~SimpleDB();
    
    // Prevent copying
    SimpleDB(const SimpleDB&) = delete;
    SimpleDB& operator=(const SimpleDB&) = delete;
    
    // ==================== Database Lifecycle ====================
    
    /**
     * @brief Open or create a database
     * @param filename Path to the database file (e.g., "mydata.db")
     * @return true if successful
     */
    bool open(const std::string& filename);
    
    /**
     * @brief Close the database
     * Flushes all data to disk and closes file handles
     */
    void close();
    
    /**
     * @brief Check if database is open
     */
    bool isOpen() const;
    
    // ==================== CRUD Operations ====================
    
    /**
     * @brief Store a key-value pair (Create/Update)
     * @param key The key (must not be empty)
     * @param value The value
     * @return true if successful
     */
    bool put(const std::string& key, const std::string& value);
    
    /**
     * @brief Retrieve a value by key (Read)
     * @param key The key to look up
     * @return The value if found, nullopt otherwise
     */
    std::optional<std::string> get(const std::string& key);
    
    /**
     * @brief Delete a key-value pair (Delete)
     * @param key The key to delete
     * @return true if key was found and deleted
     */
    bool remove(const std::string& key);
    
    /**
     * @brief Check if a key exists
     * @param key The key to check
     * @return true if key exists
     */
    bool exists(const std::string& key);
    
    // ==================== Bulk Operations ====================
    
    /**
     * @brief Iterate over all key-value pairs
     * @param callback Function called for each pair (return false to stop)
     */
    void forEach(std::function<bool(const std::string& key, const std::string& value)> callback);
    
    /**
     * @brief Range query: get all pairs where startKey <= key <= endKey
     * @param startKey Start of range (inclusive)
     * @param endKey End of range (inclusive)
     * @return Vector of (key, value) pairs
     */
    std::vector<std::pair<std::string, std::string>> range(
        const std::string& startKey,
        const std::string& endKey);
    
    /**
     * @brief Get all keys in the database
     * @return Vector of keys
     */
    std::vector<std::string> keys();
    
    // ==================== Database Maintenance ====================
    
    /**
     * @brief Force sync all data to disk
     */
    void sync();
    
    /**
     * @brief Compact the database file
     * Removes deleted records and rebuilds the file
     * @return true if successful
     */
    bool compact();
    
    /**
     * @brief Get database statistics
     */
    DBStats stats();
    
    /**
     * @brief Get the number of records
     */
    size_t size() const;
    
    /**
     * @brief Check if database is empty
     */
    bool empty() const;
    
    /**
     * @brief Clear all data from the database
     */
    void clear();

private:
    /**
     * @brief Perform crash recovery from WAL
     */
    bool recover();
    
    /**
     * @brief Rebuild the B-Tree index from the data file
     */
    bool rebuildIndex();
    
    std::unique_ptr<StorageManager> storage_;
    std::unique_ptr<BTree> index_;
    std::unique_ptr<WALManager> wal_;
    std::string dbPath_;
    mutable std::mutex mutex_;
    bool isOpen_ = false;
};

} // namespace simpledb

#endif // SIMPLEDB_HPP
