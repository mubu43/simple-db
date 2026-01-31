#include <iostream>
#include <cassert>
#include <cstring>
#include <sstream>
#include <vector>
#include <filesystem>
#include "simpledb.hpp"
#include "btree.hpp"
#include "hash.hpp"
#include "serializer.hpp"

using namespace simpledb;

// Test counters
int testsRun = 0;
int testsPassed = 0;

#define TEST(name) void name()
#define RUN_TEST(name) do { \
    std::cout << "Running " << #name << "... "; \
    testsRun++; \
    try { \
        name(); \
        testsPassed++; \
        std::cout << "PASSED\n"; \
    } catch (const std::exception& e) { \
        std::cout << "FAILED: " << e.what() << "\n"; \
    } catch (...) { \
        std::cout << "FAILED: Unknown exception\n"; \
    } \
} while(0)

#define ASSERT(cond) do { \
    if (!(cond)) { \
        throw std::runtime_error("Assertion failed: " #cond); \
    } \
} while(0)

#define ASSERT_EQ(a, b) do { \
    if ((a) != (b)) { \
        std::ostringstream ss; \
        ss << "Assertion failed: " << (a) << " != " << (b); \
        throw std::runtime_error(ss.str()); \
    } \
} while(0)

// ===================== Hash Tests =====================

TEST(test_hash_fnv1a_32) {
    // Test basic hashing
    uint32_t h1 = Hash::fnv1a_32("hello");
    uint32_t h2 = Hash::fnv1a_32("hello");
    uint32_t h3 = Hash::fnv1a_32("world");
    
    ASSERT_EQ(h1, h2);  // Same input = same hash
    ASSERT(h1 != h3);   // Different input = different hash (usually)
    
    // Test empty string
    uint32_t empty = Hash::fnv1a_32("");
    ASSERT(empty != 0);
}

TEST(test_hash_fnv1a_64) {
    uint64_t h1 = Hash::fnv1a_64("test");
    uint64_t h2 = Hash::fnv1a_64("test");
    
    ASSERT_EQ(h1, h2);
}

TEST(test_hash_record_checksum) {
    uint32_t cs1 = Hash::recordChecksum("key", "value");
    uint32_t cs2 = Hash::recordChecksum("key", "value");
    uint32_t cs3 = Hash::recordChecksum("key", "different");
    
    ASSERT_EQ(cs1, cs2);
    ASSERT(cs1 != cs3);
}

// ===================== Serializer Tests =====================

TEST(test_serializer_uint32) {
    std::stringstream ss;
    
    Serializer::writeUint32(ss, 0x12345678);
    ss.seekg(0);
    uint32_t value = Serializer::readUint32(ss);
    
    ASSERT_EQ(value, 0x12345678u);
}

TEST(test_serializer_uint64) {
    std::stringstream ss;
    
    Serializer::writeUint64(ss, 0x123456789ABCDEF0ULL);
    ss.seekg(0);
    uint64_t value = Serializer::readUint64(ss);
    
    ASSERT_EQ(value, 0x123456789ABCDEF0ULL);
}

TEST(test_serializer_string) {
    std::stringstream ss;
    
    Serializer::writeString(ss, "Hello, World!");
    ss.seekg(0);
    std::string value = Serializer::readString(ss);
    
    ASSERT_EQ(value, "Hello, World!");
}

TEST(test_serializer_empty_string) {
    std::stringstream ss;
    
    Serializer::writeString(ss, "");
    ss.seekg(0);
    std::string value = Serializer::readString(ss);
    
    ASSERT_EQ(value, "");
}

// ===================== B-Tree Tests =====================

TEST(test_btree_insert_search) {
    BTree tree;
    
    tree.insert("apple", 100);
    tree.insert("banana", 200);
    tree.insert("cherry", 300);
    
    ASSERT_EQ(tree.size(), 3u);
    
    auto v1 = tree.search("apple");
    auto v2 = tree.search("banana");
    auto v3 = tree.search("cherry");
    auto v4 = tree.search("durian");
    
    ASSERT(v1.has_value());
    ASSERT_EQ(*v1, 100u);
    ASSERT(v2.has_value());
    ASSERT_EQ(*v2, 200u);
    ASSERT(v3.has_value());
    ASSERT_EQ(*v3, 300u);
    ASSERT(!v4.has_value());
}

TEST(test_btree_update) {
    BTree tree;
    
    tree.insert("key", 100);
    ASSERT_EQ(*tree.search("key"), 100u);
    
    tree.update("key", 200);
    ASSERT_EQ(*tree.search("key"), 200u);
}

TEST(test_btree_remove) {
    BTree tree;
    
    tree.insert("a", 1);
    tree.insert("b", 2);
    tree.insert("c", 3);
    
    ASSERT_EQ(tree.size(), 3u);
    
    ASSERT(tree.remove("b"));
    ASSERT_EQ(tree.size(), 2u);
    ASSERT(!tree.exists("b"));
    ASSERT(tree.exists("a"));
    ASSERT(tree.exists("c"));
}

TEST(test_btree_large_insert) {
    BTree tree;
    
    // Insert enough to cause splits
    for (int i = 0; i < 500; i++) {
        tree.insert("key" + std::to_string(i), i);
    }
    
    ASSERT_EQ(tree.size(), 500u);
    
    // Verify all keys
    for (int i = 0; i < 500; i++) {
        auto v = tree.search("key" + std::to_string(i));
        ASSERT(v.has_value());
        ASSERT_EQ(*v, static_cast<uint64_t>(i));
    }
}

TEST(test_btree_range) {
    BTree tree;
    
    tree.insert("a", 1);
    tree.insert("b", 2);
    tree.insert("c", 3);
    tree.insert("d", 4);
    tree.insert("e", 5);
    
    auto range = tree.range("b", "d");
    
    ASSERT_EQ(range.size(), 3u);
    ASSERT_EQ(range[0].first, "b");
    ASSERT_EQ(range[1].first, "c");
    ASSERT_EQ(range[2].first, "d");
}

// ===================== SimpleDB Tests =====================

const std::string TEST_DB = "test_simpledb.db";

void cleanupTestDb() {
    std::filesystem::remove(TEST_DB);
    std::filesystem::remove(TEST_DB + ".wal");
}

TEST(test_simpledb_open_close) {
    cleanupTestDb();
    
    SimpleDB db;
    ASSERT(db.open(TEST_DB));
    ASSERT(db.isOpen());
    db.close();
    ASSERT(!db.isOpen());
    
    cleanupTestDb();
}

TEST(test_simpledb_put_get) {
    cleanupTestDb();
    
    SimpleDB db;
    ASSERT(db.open(TEST_DB));
    
    ASSERT(db.put("name", "John"));
    ASSERT(db.put("age", "30"));
    
    auto name = db.get("name");
    auto age = db.get("age");
    auto missing = db.get("missing");
    
    ASSERT(name.has_value());
    ASSERT_EQ(*name, "John");
    ASSERT(age.has_value());
    ASSERT_EQ(*age, "30");
    ASSERT(!missing.has_value());
    
    db.close();
    cleanupTestDb();
}

TEST(test_simpledb_update) {
    cleanupTestDb();
    
    SimpleDB db;
    ASSERT(db.open(TEST_DB));
    
    ASSERT(db.put("key", "value1"));
    ASSERT_EQ(*db.get("key"), "value1");
    
    ASSERT(db.put("key", "value2"));
    ASSERT_EQ(*db.get("key"), "value2");
    
    ASSERT_EQ(db.size(), 1u);
    
    db.close();
    cleanupTestDb();
}

TEST(test_simpledb_remove) {
    cleanupTestDb();
    
    SimpleDB db;
    ASSERT(db.open(TEST_DB));
    
    db.put("key", "value");
    ASSERT(db.exists("key"));
    
    ASSERT(db.remove("key"));
    ASSERT(!db.exists("key"));
    ASSERT(!db.remove("key"));  // Already removed
    
    db.close();
    cleanupTestDb();
}

TEST(test_simpledb_persistence) {
    cleanupTestDb();
    
    // Write data
    {
        SimpleDB db;
        ASSERT(db.open(TEST_DB));
        db.put("persistent", "data");
        db.close();
    }
    
    // Read data after reopening
    {
        SimpleDB db;
        ASSERT(db.open(TEST_DB));
        auto value = db.get("persistent");
        ASSERT(value.has_value());
        ASSERT_EQ(*value, "data");
        db.close();
    }
    
    cleanupTestDb();
}

TEST(test_simpledb_keys) {
    cleanupTestDb();
    
    SimpleDB db;
    ASSERT(db.open(TEST_DB));
    
    db.put("key1", "value1");
    db.put("key2", "value2");
    db.put("key3", "value3");
    
    auto allKeys = db.keys();
    ASSERT_EQ(allKeys.size(), 3u);
    
    db.close();
    cleanupTestDb();
}

TEST(test_simpledb_stats) {
    cleanupTestDb();
    
    SimpleDB db;
    ASSERT(db.open(TEST_DB));
    
    for (int i = 0; i < 10; i++) {
        db.put("key" + std::to_string(i), "value" + std::to_string(i));
    }
    
    auto s = db.stats();
    ASSERT_EQ(s.recordCount, 10u);
    ASSERT(s.fileSize > 0);
    ASSERT(s.btreeHeight >= 1);
    
    db.close();
    cleanupTestDb();
}

TEST(test_simpledb_compact) {
    cleanupTestDb();
    
    SimpleDB db;
    ASSERT(db.open(TEST_DB));
    
    // Create some data
    for (int i = 0; i < 100; i++) {
        db.put("key" + std::to_string(i), "value" + std::to_string(i));
    }
    
    // Delete half
    for (int i = 0; i < 50; i++) {
        db.remove("key" + std::to_string(i));
    }
    
    uint64_t sizeBefore = db.stats().fileSize;
    
    ASSERT(db.compact());
    
    uint64_t sizeAfter = db.stats().fileSize;
    ASSERT(sizeAfter < sizeBefore);  // File should be smaller
    
    // Verify remaining data
    ASSERT_EQ(db.size(), 50u);
    for (int i = 50; i < 100; i++) {
        ASSERT(db.exists("key" + std::to_string(i)));
    }
    
    db.close();
    cleanupTestDb();
}

// ===================== Main =====================

int main() {
    std::cout << "\n========================================\n";
    std::cout << "       SimpleDB Test Suite\n";
    std::cout << "========================================\n\n";
    
    // Hash tests
    RUN_TEST(test_hash_fnv1a_32);
    RUN_TEST(test_hash_fnv1a_64);
    RUN_TEST(test_hash_record_checksum);
    
    // Serializer tests
    RUN_TEST(test_serializer_uint32);
    RUN_TEST(test_serializer_uint64);
    RUN_TEST(test_serializer_string);
    RUN_TEST(test_serializer_empty_string);
    
    // B-Tree tests
    RUN_TEST(test_btree_insert_search);
    RUN_TEST(test_btree_update);
    RUN_TEST(test_btree_remove);
    RUN_TEST(test_btree_large_insert);
    RUN_TEST(test_btree_range);
    
    // SimpleDB tests
    RUN_TEST(test_simpledb_open_close);
    RUN_TEST(test_simpledb_put_get);
    RUN_TEST(test_simpledb_update);
    RUN_TEST(test_simpledb_remove);
    RUN_TEST(test_simpledb_persistence);
    RUN_TEST(test_simpledb_keys);
    RUN_TEST(test_simpledb_stats);
    RUN_TEST(test_simpledb_compact);
    
    std::cout << "\n========================================\n";
    std::cout << "  Results: " << testsPassed << "/" << testsRun << " tests passed\n";
    std::cout << "========================================\n\n";
    
    return (testsPassed == testsRun) ? 0 : 1;
}
