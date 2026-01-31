#ifndef SIMPLEDB_WAL_HPP
#define SIMPLEDB_WAL_HPP

#include <cstdint>
#include <string>
#include <fstream>
#include <vector>
#include <functional>
#include "hash.hpp"
#include "serializer.hpp"

namespace simpledb {

/**
 * @brief WAL operation types
 */
enum class WALOperation : uint8_t {
    PUT = 1,
    DELETE = 2,
    CHECKPOINT = 3
};

/**
 * @brief A single entry in the Write-Ahead Log
 */
struct WALEntry {
    uint64_t sequence = 0;
    WALOperation operation = WALOperation::PUT;
    std::string key;
    std::string value;
    uint32_t checksum = 0;
    
    /**
     * @brief Compute checksum for this entry
     */
    void computeChecksum() {
        // Combine sequence, operation, key, and value into checksum
        std::string data;
        data.reserve(8 + 1 + key.size() + value.size());
        
        // Add sequence bytes
        for (int i = 0; i < 8; ++i) {
            data.push_back(static_cast<char>((sequence >> (i * 8)) & 0xFF));
        }
        data.push_back(static_cast<char>(operation));
        data += key;
        data += value;
        
        checksum = Hash::fnv1a_32(data);
    }
    
    /**
     * @brief Verify the checksum
     */
    bool verifyChecksum() const {
        std::string data;
        data.reserve(8 + 1 + key.size() + value.size());
        
        for (int i = 0; i < 8; ++i) {
            data.push_back(static_cast<char>((sequence >> (i * 8)) & 0xFF));
        }
        data.push_back(static_cast<char>(operation));
        data += key;
        data += value;
        
        return checksum == Hash::fnv1a_32(data);
    }
};

/**
 * @brief Write-Ahead Log Manager for crash recovery
 * 
 * The WAL ensures durability by logging operations before applying them.
 * On crash recovery, the log is replayed to restore the database state.
 * 
 * Log Format:
 * - Each entry: sequence(8) + operation(1) + keyLen(4) + key + valueLen(4) + value + checksum(4)
 * - Entries are appended sequentially
 * - Checkpoint marker indicates all prior operations are committed
 */
class WALManager {
public:
    WALManager() = default;
    ~WALManager();
    
    // Prevent copying
    WALManager(const WALManager&) = delete;
    WALManager& operator=(const WALManager&) = delete;
    
    /**
     * @brief Open or create the WAL file
     * @param filename Path to the WAL file (usually dbname.wal)
     * @return true if successful
     */
    bool open(const std::string& filename);
    
    /**
     * @brief Close the WAL file
     */
    void close();
    
    /**
     * @brief Check if WAL is open
     */
    bool isOpen() const { return file_.is_open(); }
    
    /**
     * @brief Log a PUT operation
     * @param key The key
     * @param value The value
     * @return The sequence number of this entry
     */
    uint64_t logPut(const std::string& key, const std::string& value);
    
    /**
     * @brief Log a DELETE operation
     * @param key The key to delete
     * @return The sequence number of this entry
     */
    uint64_t logDelete(const std::string& key);
    
    /**
     * @brief Write a checkpoint marker
     * Indicates all prior operations are safely committed to the main database
     */
    void checkpoint();
    
    /**
     * @brief Force sync to disk
     */
    void sync();
    
    /**
     * @brief Recover by replaying the log
     * @param callback Function to call for each entry (return false to stop)
     * @return Number of entries replayed
     */
    size_t recover(std::function<bool(const WALEntry&)> callback);
    
    /**
     * @brief Clear the WAL file (after successful checkpoint)
     */
    void clear();
    
    /**
     * @brief Get the current sequence number
     */
    uint64_t getSequence() const { return sequence_; }
    
    /**
     * @brief Get the WAL filename
     */
    const std::string& getFilename() const { return filename_; }
    
    /**
     * @brief Check if recovery is needed (non-empty WAL after checkpoint)
     */
    bool needsRecovery();
    
    /**
     * @brief Get WAL file size
     */
    uint64_t getFileSize();

private:
    /**
     * @brief Append an entry to the log
     */
    void appendEntry(const WALEntry& entry);
    
    /**
     * @brief Read next entry from current position
     */
    std::optional<WALEntry> readEntry();
    
    std::string filename_;
    std::fstream file_;
    uint64_t sequence_ = 0;
    uint64_t lastCheckpointSeq_ = 0;
};

} // namespace simpledb

#endif // SIMPLEDB_WAL_HPP
