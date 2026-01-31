#ifndef SIMPLEDB_SERIALIZER_HPP
#define SIMPLEDB_SERIALIZER_HPP

#include <cstdint>
#include <string>
#include <fstream>
#include <vector>
#include <cstring>

namespace simpledb {

/**
 * @brief Serialization utilities for binary I/O
 * 
 * All multi-byte integers are stored in little-endian format
 * for cross-platform consistency.
 */
class Serializer {
public:
    // ==================== Write Operations ====================

    /**
     * @brief Write an 8-bit unsigned integer
     */
    static void writeUint8(std::ostream& out, uint8_t value) {
        out.write(reinterpret_cast<const char*>(&value), sizeof(value));
    }

    /**
     * @brief Write a 16-bit unsigned integer (little-endian)
     */
    static void writeUint16(std::ostream& out, uint16_t value) {
        uint8_t bytes[2];
        bytes[0] = value & 0xFF;
        bytes[1] = (value >> 8) & 0xFF;
        out.write(reinterpret_cast<const char*>(bytes), 2);
    }

    /**
     * @brief Write a 32-bit unsigned integer (little-endian)
     */
    static void writeUint32(std::ostream& out, uint32_t value) {
        uint8_t bytes[4];
        bytes[0] = value & 0xFF;
        bytes[1] = (value >> 8) & 0xFF;
        bytes[2] = (value >> 16) & 0xFF;
        bytes[3] = (value >> 24) & 0xFF;
        out.write(reinterpret_cast<const char*>(bytes), 4);
    }

    /**
     * @brief Write a 64-bit unsigned integer (little-endian)
     */
    static void writeUint64(std::ostream& out, uint64_t value) {
        uint8_t bytes[8];
        for (int i = 0; i < 8; ++i) {
            bytes[i] = (value >> (i * 8)) & 0xFF;
        }
        out.write(reinterpret_cast<const char*>(bytes), 8);
    }

    /**
     * @brief Write a string with length prefix (32-bit length)
     */
    static void writeString(std::ostream& out, const std::string& str) {
        writeUint32(out, static_cast<uint32_t>(str.size()));
        out.write(str.data(), str.size());
    }

    /**
     * @brief Write raw bytes
     */
    static void writeBytes(std::ostream& out, const void* data, size_t length) {
        out.write(reinterpret_cast<const char*>(data), length);
    }

    /**
     * @brief Write a boolean as a single byte
     */
    static void writeBool(std::ostream& out, bool value) {
        writeUint8(out, value ? 1 : 0);
    }

    // ==================== Read Operations ====================

    /**
     * @brief Read an 8-bit unsigned integer
     */
    static uint8_t readUint8(std::istream& in) {
        uint8_t value;
        in.read(reinterpret_cast<char*>(&value), sizeof(value));
        return value;
    }

    /**
     * @brief Read a 16-bit unsigned integer (little-endian)
     */
    static uint16_t readUint16(std::istream& in) {
        uint8_t bytes[2];
        in.read(reinterpret_cast<char*>(bytes), 2);
        return static_cast<uint16_t>(bytes[0]) |
               (static_cast<uint16_t>(bytes[1]) << 8);
    }

    /**
     * @brief Read a 32-bit unsigned integer (little-endian)
     */
    static uint32_t readUint32(std::istream& in) {
        uint8_t bytes[4];
        in.read(reinterpret_cast<char*>(bytes), 4);
        return static_cast<uint32_t>(bytes[0]) |
               (static_cast<uint32_t>(bytes[1]) << 8) |
               (static_cast<uint32_t>(bytes[2]) << 16) |
               (static_cast<uint32_t>(bytes[3]) << 24);
    }

    /**
     * @brief Read a 64-bit unsigned integer (little-endian)
     */
    static uint64_t readUint64(std::istream& in) {
        uint8_t bytes[8];
        in.read(reinterpret_cast<char*>(bytes), 8);
        uint64_t value = 0;
        for (int i = 0; i < 8; ++i) {
            value |= static_cast<uint64_t>(bytes[i]) << (i * 8);
        }
        return value;
    }

    /**
     * @brief Read a length-prefixed string
     */
    static std::string readString(std::istream& in) {
        uint32_t length = readUint32(in);
        if (length == 0) return "";
        
        std::string str(length, '\0');
        in.read(&str[0], length);
        return str;
    }

    /**
     * @brief Read raw bytes into a vector
     */
    static std::vector<uint8_t> readBytes(std::istream& in, size_t length) {
        std::vector<uint8_t> data(length);
        in.read(reinterpret_cast<char*>(data.data()), length);
        return data;
    }

    /**
     * @brief Read a boolean
     */
    static bool readBool(std::istream& in) {
        return readUint8(in) != 0;
    }

    // ==================== Buffer Operations ====================

    /**
     * @brief Serialize uint32 to byte buffer
     */
    static void toBytes(uint32_t value, uint8_t* buffer) {
        buffer[0] = value & 0xFF;
        buffer[1] = (value >> 8) & 0xFF;
        buffer[2] = (value >> 16) & 0xFF;
        buffer[3] = (value >> 24) & 0xFF;
    }

    /**
     * @brief Deserialize uint32 from byte buffer
     */
    static uint32_t fromBytes32(const uint8_t* buffer) {
        return static_cast<uint32_t>(buffer[0]) |
               (static_cast<uint32_t>(buffer[1]) << 8) |
               (static_cast<uint32_t>(buffer[2]) << 16) |
               (static_cast<uint32_t>(buffer[3]) << 24);
    }

    /**
     * @brief Serialize uint64 to byte buffer
     */
    static void toBytes(uint64_t value, uint8_t* buffer) {
        for (int i = 0; i < 8; ++i) {
            buffer[i] = (value >> (i * 8)) & 0xFF;
        }
    }

    /**
     * @brief Deserialize uint64 from byte buffer
     */
    static uint64_t fromBytes64(const uint8_t* buffer) {
        uint64_t value = 0;
        for (int i = 0; i < 8; ++i) {
            value |= static_cast<uint64_t>(buffer[i]) << (i * 8);
        }
        return value;
    }
};

} // namespace simpledb

#endif // SIMPLEDB_SERIALIZER_HPP
