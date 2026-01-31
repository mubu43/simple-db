#include "storage.hpp"
#include <iostream>
#include <filesystem>

namespace simpledb {

StorageManager::~StorageManager() {
    close();
}

bool StorageManager::open(const std::string& filename) {
    filename_ = filename;
    
    // Check if file exists
    bool fileExists = std::filesystem::exists(filename);
    
    if (fileExists) {
        // Open existing file
        file_.open(filename, std::ios::in | std::ios::out | std::ios::binary);
        if (!file_.is_open()) {
            std::cerr << "Failed to open existing database file: " << filename << std::endl;
            return false;
        }
        
        // Read and validate header
        if (!readHeader()) {
            std::cerr << "Failed to read database header" << std::endl;
            file_.close();
            return false;
        }
        
        // Validate magic number
        if (header_.magic != MAGIC_NUMBER) {
            std::cerr << "Invalid database file format" << std::endl;
            file_.close();
            return false;
        }
        
        // Check version compatibility
        if (header_.version > VERSION) {
            std::cerr << "Database version " << header_.version 
                      << " is newer than supported version " << VERSION << std::endl;
            file_.close();
            return false;
        }
    } else {
        // Create new file
        file_.open(filename, std::ios::in | std::ios::out | std::ios::binary | std::ios::trunc);
        if (!file_.is_open()) {
            std::cerr << "Failed to create database file: " << filename << std::endl;
            return false;
        }
        
        if (!initializeNewFile()) {
            std::cerr << "Failed to initialize database file" << std::endl;
            file_.close();
            return false;
        }
    }
    
    return true;
}

void StorageManager::close() {
    if (file_.is_open()) {
        writeHeader();
        file_.flush();
        file_.close();
    }
}

bool StorageManager::initializeNewFile() {
    header_ = FileHeader();  // Reset to defaults
    return writeHeader();
}

bool StorageManager::readHeader() {
    file_.seekg(0, std::ios::beg);
    
    header_.magic = Serializer::readUint32(file_);
    header_.version = Serializer::readUint32(file_);
    header_.recordCount = Serializer::readUint64(file_);
    header_.btreeRootOffset = Serializer::readUint64(file_);
    header_.reserved = Serializer::readUint64(file_);
    
    return file_.good();
}

bool StorageManager::writeHeader() {
    file_.seekp(0, std::ios::beg);
    
    Serializer::writeUint32(file_, header_.magic);
    Serializer::writeUint32(file_, header_.version);
    Serializer::writeUint64(file_, header_.recordCount);
    Serializer::writeUint64(file_, header_.btreeRootOffset);
    Serializer::writeUint64(file_, header_.reserved);
    
    file_.flush();
    return file_.good();
}

uint64_t StorageManager::writeRecord(const Record& record) {
    // Seek to end of file
    file_.seekp(0, std::ios::end);
    uint64_t offset = file_.tellp();
    
    // Ensure we're past the header
    if (offset < HEADER_SIZE) {
        offset = HEADER_SIZE;
        file_.seekp(offset, std::ios::beg);
    }
    
    // Write record status
    Serializer::writeUint8(file_, static_cast<uint8_t>(record.status));
    
    // Write key
    Serializer::writeString(file_, record.key);
    
    // Write value
    Serializer::writeString(file_, record.value);
    
    // Compute and write checksum
    uint32_t checksum = Hash::recordChecksum(record.key, record.value);
    Serializer::writeUint32(file_, checksum);
    
    file_.flush();
    
    if (!file_.good()) {
        std::cerr << "Failed to write record" << std::endl;
        return 0;
    }
    
    return offset;
}

std::optional<Record> StorageManager::readRecord(uint64_t offset) {
    if (offset < HEADER_SIZE) {
        return std::nullopt;
    }
    
    file_.seekg(offset, std::ios::beg);
    if (!file_.good()) {
        return std::nullopt;
    }
    
    Record record;
    
    // Read status
    record.status = static_cast<RecordStatus>(Serializer::readUint8(file_));
    
    // Read key
    record.key = Serializer::readString(file_);
    
    // Read value
    record.value = Serializer::readString(file_);
    
    // Read checksum
    record.checksum = Serializer::readUint32(file_);
    
    if (!file_.good()) {
        return std::nullopt;
    }
    
    // Verify checksum
    if (!record.verifyChecksum()) {
        std::cerr << "Checksum verification failed for record at offset " << offset << std::endl;
        return std::nullopt;
    }
    
    return record;
}

bool StorageManager::markDeleted(uint64_t offset) {
    if (offset < HEADER_SIZE) {
        return false;
    }
    
    file_.seekp(offset, std::ios::beg);
    Serializer::writeUint8(file_, static_cast<uint8_t>(RecordStatus::DELETED));
    file_.flush();
    
    return file_.good();
}

void StorageManager::flush() {
    if (file_.is_open()) {
        file_.flush();
    }
}

uint64_t StorageManager::getFileSize() {
    file_.seekg(0, std::ios::end);
    return file_.tellg();
}

void StorageManager::setRecordCount(uint64_t count) {
    header_.recordCount = count;
}

void StorageManager::setBTreeRootOffset(uint64_t offset) {
    header_.btreeRootOffset = offset;
}

void StorageManager::forEachRecord(std::function<void(uint64_t, const Record&)> callback) {
    file_.seekg(HEADER_SIZE, std::ios::beg);
    
    while (file_.good()) {
        uint64_t offset = file_.tellg();
        
        // Try to read status byte
        uint8_t status = Serializer::readUint8(file_);
        if (!file_.good()) break;
        
        // Read key
        std::string key = Serializer::readString(file_);
        if (!file_.good()) break;
        
        // Read value
        std::string value = Serializer::readString(file_);
        if (!file_.good()) break;
        
        // Read checksum
        uint32_t checksum = Serializer::readUint32(file_);
        if (!file_.good()) break;
        
        // Create record and invoke callback
        Record record;
        record.status = static_cast<RecordStatus>(status);
        record.key = std::move(key);
        record.value = std::move(value);
        record.checksum = checksum;
        
        if (record.status == RecordStatus::ACTIVE && record.verifyChecksum()) {
            callback(offset, record);
        }
    }
    
    // Clear EOF flag for future operations
    file_.clear();
}

} // namespace simpledb
