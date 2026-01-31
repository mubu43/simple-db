#ifndef SIMPLEDB_HASH_HPP
#define SIMPLEDB_HASH_HPP

#include <cstdint>
#include <string>
#include <cstring>

namespace simpledb {

/**
 * @brief Custom hashing utilities using FNV-1a algorithm
 * 
 * FNV-1a (Fowler-Noll-Vo) is a non-cryptographic hash function known for:
 * - Speed: Very fast computation
 * - Distribution: Good avalanche properties
 * - Simplicity: Easy to implement
 */
class Hash {
public:
    // FNV-1a constants for 32-bit hash
    static constexpr uint32_t FNV_PRIME_32 = 0x01000193;
    static constexpr uint32_t FNV_OFFSET_32 = 0x811c9dc5;
    
    // FNV-1a constants for 64-bit hash
    static constexpr uint64_t FNV_PRIME_64 = 0x00000100000001B3;
    static constexpr uint64_t FNV_OFFSET_64 = 0xcbf29ce484222325;

    /**
     * @brief Compute 32-bit FNV-1a hash of a string
     * @param data The input string to hash
     * @return 32-bit hash value
     */
    static uint32_t fnv1a_32(const std::string& data) {
        uint32_t hash = FNV_OFFSET_32;
        for (char c : data) {
            hash ^= static_cast<uint8_t>(c);
            hash *= FNV_PRIME_32;
        }
        return hash;
    }

    /**
     * @brief Compute 32-bit FNV-1a hash of raw bytes
     * @param data Pointer to data
     * @param length Length of data in bytes
     * @return 32-bit hash value
     */
    static uint32_t fnv1a_32(const void* data, size_t length) {
        uint32_t hash = FNV_OFFSET_32;
        const uint8_t* bytes = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < length; ++i) {
            hash ^= bytes[i];
            hash *= FNV_PRIME_32;
        }
        return hash;
    }

    /**
     * @brief Compute 64-bit FNV-1a hash of a string
     * @param data The input string to hash
     * @return 64-bit hash value
     */
    static uint64_t fnv1a_64(const std::string& data) {
        uint64_t hash = FNV_OFFSET_64;
        for (char c : data) {
            hash ^= static_cast<uint8_t>(c);
            hash *= FNV_PRIME_64;
        }
        return hash;
    }

    /**
     * @brief Compute 64-bit FNV-1a hash of raw bytes
     * @param data Pointer to data
     * @param length Length of data in bytes
     * @return 64-bit hash value
     */
    static uint64_t fnv1a_64(const void* data, size_t length) {
        uint64_t hash = FNV_OFFSET_64;
        const uint8_t* bytes = static_cast<const uint8_t*>(data);
        for (size_t i = 0; i < length; ++i) {
            hash ^= bytes[i];
            hash *= FNV_PRIME_64;
        }
        return hash;
    }

    /**
     * @brief Compute checksum for data integrity verification
     * Uses FNV-1a 32-bit hash
     * @param data The data to checksum
     * @return 32-bit checksum
     */
    static uint32_t checksum(const std::string& data) {
        return fnv1a_32(data);
    }

    /**
     * @brief Compute checksum for a record (key + value)
     * @param key The key
     * @param value The value
     * @return 32-bit checksum
     */
    static uint32_t recordChecksum(const std::string& key, const std::string& value) {
        uint32_t hash = FNV_OFFSET_32;
        
        // Hash the key
        for (char c : key) {
            hash ^= static_cast<uint8_t>(c);
            hash *= FNV_PRIME_32;
        }
        
        // Add separator
        hash ^= 0xFF;
        hash *= FNV_PRIME_32;
        
        // Hash the value
        for (char c : value) {
            hash ^= static_cast<uint8_t>(c);
            hash *= FNV_PRIME_32;
        }
        
        return hash;
    }

    /**
     * @brief Verify a checksum
     * @param data The data to verify
     * @param expectedChecksum The expected checksum value
     * @return true if checksum matches
     */
    static bool verify(const std::string& data, uint32_t expectedChecksum) {
        return checksum(data) == expectedChecksum;
    }
};

} // namespace simpledb

#endif // SIMPLEDB_HASH_HPP
