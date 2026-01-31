#include "wal.hpp"
#include <iostream>
#include <filesystem>

namespace simpledb {

WALManager::~WALManager() {
    close();
}

bool WALManager::open(const std::string& filename) {
    filename_ = filename;
    
    bool fileExists = std::filesystem::exists(filename);
    
    if (fileExists) {
        file_.open(filename, std::ios::in | std::ios::out | std::ios::binary);
    } else {
        file_.open(filename, std::ios::in | std::ios::out | std::ios::binary | std::ios::trunc);
    }
    
    if (!file_.is_open()) {
        std::cerr << "Failed to open WAL file: " << filename << std::endl;
        return false;
    }
    
    // Find the last sequence number
    if (fileExists) {
        file_.seekg(0, std::ios::beg);
        while (file_.good()) {
            auto entry = readEntry();
            if (!entry.has_value()) break;
            
            sequence_ = entry->sequence;
            if (entry->operation == WALOperation::CHECKPOINT) {
                lastCheckpointSeq_ = entry->sequence;
            }
        }
        file_.clear();
    }
    
    return true;
}

void WALManager::close() {
    if (file_.is_open()) {
        file_.flush();
        file_.close();
    }
}

uint64_t WALManager::logPut(const std::string& key, const std::string& value) {
    WALEntry entry;
    entry.sequence = ++sequence_;
    entry.operation = WALOperation::PUT;
    entry.key = key;
    entry.value = value;
    entry.computeChecksum();
    
    appendEntry(entry);
    return entry.sequence;
}

uint64_t WALManager::logDelete(const std::string& key) {
    WALEntry entry;
    entry.sequence = ++sequence_;
    entry.operation = WALOperation::DELETE;
    entry.key = key;
    entry.value = "";
    entry.computeChecksum();
    
    appendEntry(entry);
    return entry.sequence;
}

void WALManager::checkpoint() {
    WALEntry entry;
    entry.sequence = ++sequence_;
    entry.operation = WALOperation::CHECKPOINT;
    entry.key = "";
    entry.value = "";
    entry.computeChecksum();
    
    appendEntry(entry);
    lastCheckpointSeq_ = entry.sequence;
    
    sync();
}

void WALManager::sync() {
    if (file_.is_open()) {
        file_.flush();
    }
}

void WALManager::appendEntry(const WALEntry& entry) {
    file_.seekp(0, std::ios::end);
    
    Serializer::writeUint64(file_, entry.sequence);
    Serializer::writeUint8(file_, static_cast<uint8_t>(entry.operation));
    Serializer::writeString(file_, entry.key);
    Serializer::writeString(file_, entry.value);
    Serializer::writeUint32(file_, entry.checksum);
    
    file_.flush();
}

std::optional<WALEntry> WALManager::readEntry() {
    if (!file_.good()) return std::nullopt;
    
    WALEntry entry;
    
    entry.sequence = Serializer::readUint64(file_);
    if (!file_.good()) return std::nullopt;
    
    entry.operation = static_cast<WALOperation>(Serializer::readUint8(file_));
    if (!file_.good()) return std::nullopt;
    
    entry.key = Serializer::readString(file_);
    if (!file_.good()) return std::nullopt;
    
    entry.value = Serializer::readString(file_);
    if (!file_.good()) return std::nullopt;
    
    entry.checksum = Serializer::readUint32(file_);
    if (!file_.good()) return std::nullopt;
    
    // Verify checksum
    if (!entry.verifyChecksum()) {
        std::cerr << "WAL entry checksum verification failed at sequence " 
                  << entry.sequence << std::endl;
        return std::nullopt;
    }
    
    return entry;
}

size_t WALManager::recover(std::function<bool(const WALEntry&)> callback) {
    file_.seekg(0, std::ios::beg);
    file_.clear();
    
    size_t count = 0;
    uint64_t lastCheckpoint = 0;
    
    // First pass: find last checkpoint
    std::vector<WALEntry> entries;
    while (file_.good()) {
        auto entry = readEntry();
        if (!entry.has_value()) break;
        
        entries.push_back(*entry);
        if (entry->operation == WALOperation::CHECKPOINT) {
            lastCheckpoint = entry->sequence;
        }
    }
    
    // Second pass: replay entries after last checkpoint
    for (const auto& entry : entries) {
        if (entry.sequence > lastCheckpoint && 
            entry.operation != WALOperation::CHECKPOINT) {
            if (!callback(entry)) break;
            count++;
        }
    }
    
    file_.clear();
    return count;
}

void WALManager::clear() {
    close();
    
    // Truncate file
    file_.open(filename_, std::ios::out | std::ios::binary | std::ios::trunc);
    file_.close();
    
    // Reopen
    file_.open(filename_, std::ios::in | std::ios::out | std::ios::binary);
    
    sequence_ = 0;
    lastCheckpointSeq_ = 0;
}

bool WALManager::needsRecovery() {
    if (!file_.is_open()) return false;
    
    file_.seekg(0, std::ios::end);
    auto size = file_.tellg();
    
    if (size == 0) return false;
    
    // Check if there are entries after last checkpoint
    file_.seekg(0, std::ios::beg);
    file_.clear();
    
    uint64_t lastSeq = 0;
    uint64_t lastCheckpoint = 0;
    
    while (file_.good()) {
        auto entry = readEntry();
        if (!entry.has_value()) break;
        
        lastSeq = entry->sequence;
        if (entry->operation == WALOperation::CHECKPOINT) {
            lastCheckpoint = entry->sequence;
        }
    }
    
    file_.clear();
    return lastSeq > lastCheckpoint;
}

uint64_t WALManager::getFileSize() {
    file_.seekg(0, std::ios::end);
    return file_.tellg();
}

} // namespace simpledb
