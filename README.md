# SimpleDB - A Simplified NoSQL Database Engine

A high-performance Key-Value store built from scratch in C++ that demonstrates deep understanding of data persistence, file I/O, and indexing systems.

## Features

- **CRUD Operations**: Create, Read, Update, Delete key-value pairs
- **Binary Persistence**: Data is serialized and stored in binary format for efficiency
- **B-Tree Indexing**: Fast O(log n) lookups even with large datasets
- **Custom Hashing**: FNV-1a hash algorithm for internal operations
- **WAL (Write-Ahead Logging)**: Crash recovery support
- **Thread-Safe**: Mutex-based concurrency control

## Quick Start

### Building the Project

```bash
# Create build directory
mkdir build && cd build

# Generate build files with CMake
cmake ..

# Build the project
make

# Run the database
./simpledb
```

### Basic Usage

```cpp
#include "simpledb.hpp"

int main() {
    SimpleDB db("mydata.db");
    
    // Create
    db.put("user:1", "John Doe");
    
    // Read
    std::string value = db.get("user:1");
    
    // Update
    db.put("user:1", "Jane Doe");
    
    // Delete
    db.remove("user:1");
    
    return 0;
}
```

---

## Architecture & Design

### High-Level Architecture

```
┌─────────────────────────────────────────────────────────────────┐
│                        SimpleDB API                              │
│                  (put, get, remove, exists)                      │
├─────────────────────────────────────────────────────────────────┤
│                      Storage Engine                              │
│  ┌─────────────┐  ┌─────────────┐  ┌─────────────────────────┐  │
│  │  B-Tree     │  │   WAL       │  │   Serialization         │  │
│  │  Index      │  │   Manager   │  │   Layer                 │  │
│  └─────────────┘  └─────────────┘  └─────────────────────────┘  │
├─────────────────────────────────────────────────────────────────┤
│                      File I/O Layer                              │
│              (Binary file operations, fstream)                   │
├─────────────────────────────────────────────────────────────────┤
│                      Operating System                            │
│                    (File System, Disk)                           │
└─────────────────────────────────────────────────────────────────┘
```

### Core Components

#### 1. **SimpleDB Class** (`simpledb.hpp/cpp`)
The main API interface that users interact with. Coordinates all other components.

#### 2. **B-Tree Index** (`btree.hpp/cpp`)
Implements a B-Tree data structure for O(log n) key lookups. The B-Tree stores:
- Keys (strings)
- File offsets pointing to actual data on disk

#### 3. **Storage Manager** (`storage.hpp/cpp`)
Handles all disk I/O operations:
- Binary serialization/deserialization
- Page management
- File compaction

#### 4. **WAL Manager** (`wal.hpp/cpp`)
Write-Ahead Logging for crash recovery:
- Logs operations before applying them
- Replays log on startup if needed

#### 5. **Hash Utility** (`hash.hpp`)
Custom FNV-1a hashing algorithm for:
- Internal hash table operations
- Data integrity checks

### Data Flow

```
PUT Operation:
User → SimpleDB::put() → WAL::log() → BTree::insert() → Storage::write()
                                              ↓
                                        Get file offset
                                              ↓
                                        Write to disk

GET Operation:
User → SimpleDB::get() → BTree::search() → Get file offset → Storage::read()
                                                                    ↓
                                                              Return value
```

### File Format

#### Main Data File (`.db`)

```
┌────────────────────────────────────────────────────────────┐
│ Header (32 bytes)                                          │
│ - Magic number (4 bytes): "SMDB"                           │
│ - Version (4 bytes)                                        │
│ - Record count (8 bytes)                                   │
│ - B-Tree root offset (8 bytes)                             │
│ - Reserved (8 bytes)                                       │
├────────────────────────────────────────────────────────────┤
│ Record 1                                                   │
│ - Status (1 byte): 0=deleted, 1=active                     │
│ - Key length (4 bytes)                                     │
│ - Value length (4 bytes)                                   │
│ - Key (variable)                                           │
│ - Value (variable)                                         │
│ - Checksum (4 bytes)                                       │
├────────────────────────────────────────────────────────────┤
│ Record 2...N                                               │
└────────────────────────────────────────────────────────────┘
```

#### B-Tree Node Format

```
┌────────────────────────────────────────────────────────────┐
│ Node Header                                                │
│ - Is leaf (1 byte)                                         │
│ - Key count (4 bytes)                                      │
├────────────────────────────────────────────────────────────┤
│ Keys array                                                 │
│ - [key1, key2, ..., keyN]                                  │
├────────────────────────────────────────────────────────────┤
│ Values/Children                                            │
│ - If leaf: [offset1, offset2, ..., offsetN]                │
│ - If internal: [child1, child2, ..., childN+1]             │
└────────────────────────────────────────────────────────────┘
```

---

## Implementation Guide: Building From Scratch

This section explains how to implement this database from the ground up, including the order of implementation and design decisions.

### Phase 1: Foundation Layer

#### Step 1.1: Hash Utility
**Why first?** It's a standalone utility with no dependencies.

```cpp
// Start with a simple FNV-1a hash
// This will be used for checksums and internal operations
uint32_t hash(const std::string& data);
```

**Design Decision**: We use FNV-1a because:
- Simple to implement
- Good distribution
- Fast computation

#### Step 1.2: Basic Serialization
**Why second?** Needed before any disk operations.

Create helper functions to convert data types to/from bytes:
```cpp
void writeUint32(std::ostream& out, uint32_t value);
uint32_t readUint32(std::istream& in);
void writeString(std::ostream& out, const std::string& str);
std::string readString(std::istream& in);
```

**Design Decision**: Use little-endian byte order for consistency.

### Phase 2: Storage Layer

#### Step 2.1: Record Structure
Define how a single key-value pair is stored:

```cpp
struct Record {
    uint8_t status;      // Active or deleted
    std::string key;
    std::string value;
    uint32_t checksum;
};
```

#### Step 2.2: Storage Manager
Implement basic file operations:

1. `open(filename)` - Open/create database file
2. `writeRecord(record)` - Append record, return offset
3. `readRecord(offset)` - Read record at offset
4. `close()` - Flush and close

**Design Decision**: Append-only writes for simplicity and crash safety. Deleted records are marked, not removed (lazy deletion).

### Phase 3: Indexing Layer (B-Tree)

#### Step 3.1: B-Tree Node
```cpp
struct BTreeNode {
    bool isLeaf;
    std::vector<std::string> keys;
    std::vector<uint64_t> values;    // File offsets (leaf)
    std::vector<BTreeNode*> children; // Child pointers (internal)
};
```

#### Step 3.2: B-Tree Operations
Implement in this order:

1. **Search** - Simplest operation, good for testing
2. **Insert** - More complex, includes node splitting
3. **Delete** - Most complex, includes rebalancing

**Design Decision**: Use order (minimum degree) of 64 for good disk performance. Each node should roughly fit in a disk page (4KB).

#### Step 3.3: B-Tree Persistence
The B-Tree must be saved to disk:
- Serialize nodes to the data file
- Store root offset in file header
- Load B-Tree on database open

### Phase 4: WAL (Write-Ahead Logging)

#### Step 4.1: WAL Entry Format
```cpp
struct WALEntry {
    uint64_t sequence;
    Operation op;  // PUT, DELETE
    std::string key;
    std::string value;
    uint32_t checksum;
};
```

#### Step 4.2: WAL Operations
1. `appendLog(entry)` - Write operation to log
2. `sync()` - Force log to disk
3. `recover()` - Replay log on startup
4. `checkpoint()` - Clear log after successful writes

**Design Decision**: Log before applying changes. This ensures we can recover from crashes.

### Phase 5: API Layer

#### Step 5.1: SimpleDB Class
Tie everything together:

```cpp
class SimpleDB {
public:
    bool open(const std::string& filename);
    void close();
    
    bool put(const std::string& key, const std::string& value);
    std::optional<std::string> get(const std::string& key);
    bool remove(const std::string& key);
    bool exists(const std::string& key);
    
private:
    StorageManager storage_;
    BTree index_;
    WALManager wal_;
    std::mutex mutex_;
};
```

#### Step 5.2: Operation Flow
```
put(key, value):
    1. Acquire lock
    2. Log operation to WAL
    3. Write record to storage, get offset
    4. Insert (key, offset) into B-Tree
    5. Return success
```

### Phase 6: Testing & Optimization

#### Step 6.1: Unit Tests
Test each component in isolation:
- Hash function distribution
- Serialization round-trips
- B-Tree operations
- Storage read/write

#### Step 6.2: Integration Tests
- CRUD operations
- Crash recovery
- Large datasets
- Concurrent access

---

## Module Dependency Graph

```
                    ┌─────────────┐
                    │  SimpleDB   │
                    │   (API)     │
                    └──────┬──────┘
                           │
         ┌─────────────────┼─────────────────┐
         │                 │                 │
         ▼                 ▼                 ▼
   ┌───────────┐    ┌───────────┐    ┌───────────┐
   │  BTree    │    │    WAL    │    │  Storage  │
   │  Index    │    │  Manager  │    │  Manager  │
   └─────┬─────┘    └─────┬─────┘    └─────┬─────┘
         │                │                │
         └────────────────┼────────────────┘
                          │
                          ▼
                   ┌────────────┐
                   │ Serializer │
                   └──────┬─────┘
                          │
                          ▼
                   ┌────────────┐
                   │    Hash    │
                   │   Utility  │
                   └────────────┘
```

---

## Key Technical Decisions

### Why Binary Format?
- **Efficiency**: No parsing overhead
- **Compact**: Smaller file sizes
- **Speed**: Direct memory mapping possible

### Why B-Tree over Hash Table?
- **Range queries**: B-Tree supports ordered iteration
- **Disk-friendly**: Nodes align with disk pages
- **Balanced**: Guaranteed O(log n) operations

### Why Append-Only Writes?
- **Crash safety**: Never corrupt existing data
- **Simplicity**: No in-place updates
- **Trade-off**: Requires periodic compaction

### Why WAL?
- **Durability**: Survives crashes
- **Atomicity**: All-or-nothing operations
- **Recovery**: Automatic on restart

---

## Performance Characteristics

| Operation | Time Complexity | Notes |
|-----------|-----------------|-------|
| Put       | O(log n)        | B-Tree insertion |
| Get       | O(log n)        | B-Tree lookup |
| Delete    | O(log n)        | Lazy deletion |
| Iterate   | O(n)            | In-order traversal |

---

## File Structure

```
simple-db/
├── CMakeLists.txt          # Build configuration
├── README.md               # This file
├── include/
│   ├── simpledb.hpp        # Main API header
│   ├── btree.hpp           # B-Tree implementation
│   ├── storage.hpp         # Storage manager
│   ├── wal.hpp             # Write-ahead logging
│   ├── serializer.hpp      # Serialization utilities
│   └── hash.hpp            # Hash functions
├── src/
│   ├── main.cpp            # Demo application
│   ├── simpledb.cpp        # API implementation
│   ├── btree.cpp           # B-Tree implementation
│   ├── storage.cpp         # Storage implementation
│   └── wal.cpp             # WAL implementation
└── tests/
    └── test_simpledb.cpp   # Unit tests
```

---

## License

MIT License - See LICENSE file for details.
