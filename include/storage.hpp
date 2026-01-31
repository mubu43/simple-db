#ifndef SIMPLEDB_STORAGE_HPP
#define SIMPLEDB_STORAGE_HPP

#include <cstdint>
#include <string>
#include <fstream>
#include <optional>
#include <memory>
#include <vector>
#include "hash.hpp"
#include "serializer.hpp"

namespace simpledb {

// Magic number for file identification: "SMDB"
constexpr uint32_t MAGIC_NUMBER = 0x42444D53;
constexpr uint32_t VERSION = 1;
constexpr size_t HEADER_SIZE = 32;

/**
 * @brief Record status flags
 */
enum class RecordStatus : uint8_t {
    DELETED = 0,
    ACTIVE = 1
};

/**
 * @brief File header structure
 */
struct FileHeader {
    uint32_t magic = MAGIC_NUMBER;
    uint32_t version = VERSION;
    uint64_t recordCount = 0;
    uint64_t btreeRootOffset = 0;
    uint64_t reserved = 0;
};

/**
 * @brief Represents a single key-value record on disk
 */
struct Record {
    RecordStatus status = RecordStatus::ACTIVE;
    std::string key;
    std::string value;
    uint32_t checksum = 0;
    
    /**
     * @brief Calculate the serialized size of this record
     */
    size_t serializedSize() const {
        // status(1) + keyLen(4) + valueLen(4) + key + value + checksum(4)
        return 1 + 4 + 4 + key.size() + value.size() + 4;
    }
    
    /**
     * @brief Compute checksum for this record
     */
    void computeChecksum() {
        checksum = Hash::recordChecksum(key, value);
    }
    
    /**
     * @brief Verify the checksum
     */
    bool verifyChecksum() const {
        return checksum == Hash::recordChecksum(key, value);
    }
};

/**
 * @brief Storage Manager handles all disk I/O operations
 * 
 * Responsibilities:
 * - Opening/closing database files
 * - Reading/writing records
 * - Managing file header
 * - Append-only writes for crash safety
 */
class StorageManager {
public:
    StorageManager() = default;
    ~StorageManager();
    
    // Prevent copying
    StorageManager(const StorageManager&) = delete;
    StorageManager& operator=(const StorageManager&) = delete;
    
    /**
     * @brief Open or create a database file
     * @param filename Path to the database file
     * @return true if successful
     */
    bool open(const std::string& filename);
    
    /**
     * @brief Close the database file
     */
    void close();
    
    /**
     * @brief Check if the database is open
     */
    bool isOpen() const { return file_.is_open(); }
    
    /**
     * @brief Write a record to the file (append-only)
     * @param record The record to write
     * @return The file offset where the record was written, or 0 on failure
     */
    uint64_t writeRecord(const Record& record);
    
    /**
     * @brief Read a record from a specific offset
     * @param offset The file offset to read from
     * @return The record, or nullopt if read failed
     */
    std::optional<Record> readRecord(uint64_t offset);
    
    /**
     * @brief Mark a record as deleted at the given offset
     * @param offset The file offset of the record
     * @return true if successful
     */
    bool markDeleted(uint64_t offset);
    
    /**
     * @brief Flush all buffered data to disk
     */
    void flush();
    
    /**
     * @brief Get the current file size
     */
    uint64_t getFileSize();
    
    /**
     * @brief Get the file header
     */
    FileHeader& getHeader() { return header_; }
    const FileHeader& getHeader() const { return header_; }
    
    /**
     * @brief Update the record count in the header
     */
    void setRecordCount(uint64_t count);
    
    /**
     * @brief Update the B-Tree root offset in the header
     */
    void setBTreeRootOffset(uint64_t offset);
    
    /**
     * @brief Get the filename
     */
    const std::string& getFilename() const { return filename_; }

    /**
     * @brief Iterate over all active records
     * @param callback Function to call for each record (offset, record)
     */
    void forEachRecord(std::function<void(uint64_t, const Record&)> callback);

private:
    /**
     * @brief Read the file header
     */
    bool readHeader();
    
    /**
     * @brief Write the file header
     */
    bool writeHeader();
    
    /**
     * @brief Initialize a new database file
     */
    bool initializeNewFile();

    std::string filename_;
    std::fstream file_;
    FileHeader header_;
};

} // namespace simpledb

#endif // SIMPLEDB_STORAGE_HPP
