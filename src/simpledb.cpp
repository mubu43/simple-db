#include "simpledb.hpp"
#include <iostream>
#include <filesystem>

namespace simpledb {

SimpleDB::SimpleDB()
    : storage_(std::make_unique<StorageManager>()),
      index_(std::make_unique<BTree>()),
      wal_(std::make_unique<WALManager>()) {
}

SimpleDB::~SimpleDB() {
    close();
}

bool SimpleDB::open(const std::string& filename) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (isOpen_) {
        std::cerr << "Database is already open" << std::endl;
        return false;
    }
    
    dbPath_ = filename;
    std::string walPath = filename + ".wal";
    
    // Open storage
    if (!storage_->open(filename)) {
        std::cerr << "Failed to open storage" << std::endl;
        return false;
    }
    
    // Open WAL
    if (!wal_->open(walPath)) {
        std::cerr << "Failed to open WAL" << std::endl;
        storage_->close();
        return false;
    }
    
    // Check for recovery
    if (wal_->needsRecovery()) {
        std::cout << "Recovering from WAL..." << std::endl;
        if (!recover()) {
            std::cerr << "Recovery failed" << std::endl;
            storage_->close();
            wal_->close();
            return false;
        }
        std::cout << "Recovery complete" << std::endl;
    }
    
    // Rebuild index from storage
    if (!rebuildIndex()) {
        std::cerr << "Failed to rebuild index" << std::endl;
        storage_->close();
        wal_->close();
        return false;
    }
    
    isOpen_ = true;
    return true;
}

void SimpleDB::close() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!isOpen_) return;
    
    // Checkpoint WAL
    wal_->checkpoint();
    wal_->close();
    
    // Update header and close storage
    storage_->setRecordCount(index_->size());
    storage_->close();
    
    // Clear index
    index_->clear();
    
    isOpen_ = false;
}

bool SimpleDB::isOpen() const {
    return isOpen_;
}

bool SimpleDB::put(const std::string& key, const std::string& value) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!isOpen_) {
        std::cerr << "Database is not open" << std::endl;
        return false;
    }
    
    if (key.empty()) {
        std::cerr << "Key cannot be empty" << std::endl;
        return false;
    }
    
    // Log to WAL first
    wal_->logPut(key, value);
    
    // Check if key exists (for update)
    auto existingOffset = index_->search(key);
    if (existingOffset.has_value()) {
        // Mark old record as deleted
        storage_->markDeleted(*existingOffset);
    }
    
    // Write new record
    Record record;
    record.status = RecordStatus::ACTIVE;
    record.key = key;
    record.value = value;
    record.computeChecksum();
    
    uint64_t offset = storage_->writeRecord(record);
    if (offset == 0) {
        std::cerr << "Failed to write record" << std::endl;
        return false;
    }
    
    // Update index
    if (existingOffset.has_value()) {
        index_->update(key, offset);
    } else {
        index_->insert(key, offset);
    }
    
    return true;
}

std::optional<std::string> SimpleDB::get(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!isOpen_) {
        std::cerr << "Database is not open" << std::endl;
        return std::nullopt;
    }
    
    // Search in index
    auto offset = index_->search(key);
    if (!offset.has_value()) {
        return std::nullopt;
    }
    
    // Read from storage
    auto record = storage_->readRecord(*offset);
    if (!record.has_value()) {
        return std::nullopt;
    }
    
    if (record->status != RecordStatus::ACTIVE) {
        return std::nullopt;
    }
    
    return record->value;
}

bool SimpleDB::remove(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!isOpen_) {
        std::cerr << "Database is not open" << std::endl;
        return false;
    }
    
    // Check if key exists
    auto offset = index_->search(key);
    if (!offset.has_value()) {
        return false;
    }
    
    // Log to WAL
    wal_->logDelete(key);
    
    // Mark record as deleted
    storage_->markDeleted(*offset);
    
    // Remove from index
    index_->remove(key);
    
    return true;
}

bool SimpleDB::exists(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!isOpen_) {
        return false;
    }
    
    return index_->exists(key);
}

void SimpleDB::forEach(std::function<bool(const std::string& key, const std::string& value)> callback) {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!isOpen_) return;
    
    index_->forEach([this, &callback](const std::string& key, uint64_t offset) {
        auto record = storage_->readRecord(offset);
        if (record.has_value() && record->status == RecordStatus::ACTIVE) {
            callback(key, record->value);
        }
    });
}

std::vector<std::pair<std::string, std::string>> SimpleDB::range(
    const std::string& startKey,
    const std::string& endKey) {
    
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::pair<std::string, std::string>> result;
    
    if (!isOpen_) return result;
    
    auto indexResults = index_->range(startKey, endKey);
    result.reserve(indexResults.size());
    
    for (const auto& [key, offset] : indexResults) {
        auto record = storage_->readRecord(offset);
        if (record.has_value() && record->status == RecordStatus::ACTIVE) {
            result.emplace_back(key, record->value);
        }
    }
    
    return result;
}

std::vector<std::string> SimpleDB::keys() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::vector<std::string> result;
    
    if (!isOpen_) return result;
    
    index_->forEach([&result](const std::string& key, uint64_t) {
        result.push_back(key);
    });
    
    return result;
}

void SimpleDB::sync() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!isOpen_) return;
    
    wal_->sync();
    storage_->flush();
}

bool SimpleDB::compact() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!isOpen_) return false;
    
    std::string tempFile = dbPath_ + ".tmp";
    
    // Create temporary storage
    StorageManager tempStorage;
    if (!tempStorage.open(tempFile)) {
        return false;
    }
    
    // Create new index
    BTree newIndex;
    
    // Copy all active records
    index_->forEach([this, &tempStorage, &newIndex](const std::string& key, uint64_t offset) {
        auto record = storage_->readRecord(offset);
        if (record.has_value() && record->status == RecordStatus::ACTIVE) {
            uint64_t newOffset = tempStorage.writeRecord(*record);
            newIndex.insert(key, newOffset);
        }
    });
    
    tempStorage.setRecordCount(newIndex.size());
    tempStorage.close();
    
    // Close current storage
    storage_->close();
    
    // Replace files
    std::filesystem::remove(dbPath_);
    std::filesystem::rename(tempFile, dbPath_);
    
    // Reopen
    if (!storage_->open(dbPath_)) {
        return false;
    }
    
    // Update index
    *index_ = std::move(newIndex);
    
    // Clear and checkpoint WAL
    wal_->checkpoint();
    wal_->clear();
    
    return true;
}

DBStats SimpleDB::stats() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    DBStats s;
    
    if (!isOpen_) return s;
    
    s.recordCount = index_->size();
    s.fileSize = storage_->getFileSize();
    s.walSize = wal_->getFileSize();
    s.btreeHeight = index_->height();
    
    return s;
}

size_t SimpleDB::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return isOpen_ ? index_->size() : 0;
}

bool SimpleDB::empty() const {
    return size() == 0;
}

void SimpleDB::clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    
    if (!isOpen_) return;
    
    // Close everything
    wal_->close();
    storage_->close();
    
    // Delete files
    std::filesystem::remove(dbPath_);
    std::filesystem::remove(dbPath_ + ".wal");
    
    // Reinitialize
    index_->clear();
    storage_->open(dbPath_);
    wal_->open(dbPath_ + ".wal");
}

bool SimpleDB::recover() {
    // Replay WAL entries
    wal_->recover([this](const WALEntry& entry) {
        if (entry.operation == WALOperation::PUT) {
            // Write record to storage
            Record record;
            record.status = RecordStatus::ACTIVE;
            record.key = entry.key;
            record.value = entry.value;
            record.computeChecksum();
            
            storage_->writeRecord(record);
        } else if (entry.operation == WALOperation::DELETE) {
            // Find and mark as deleted
            auto offset = index_->search(entry.key);
            if (offset.has_value()) {
                storage_->markDeleted(*offset);
            }
        }
        return true;
    });
    
    // Checkpoint after recovery
    wal_->checkpoint();
    
    return true;
}

bool SimpleDB::rebuildIndex() {
    index_->clear();
    
    storage_->forEachRecord([this](uint64_t offset, const Record& record) {
        if (record.status == RecordStatus::ACTIVE) {
            // Only keep the latest version of each key
            auto existing = index_->search(record.key);
            if (existing.has_value()) {
                // This is a newer version, update
                index_->update(record.key, offset);
            } else {
                index_->insert(record.key, offset);
            }
        }
    });
    
    return true;
}

} // namespace simpledb
