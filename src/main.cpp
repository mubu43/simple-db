#include <iostream>
#include <string>
#include <sstream>
#include <vector>
#include <chrono>
#include <iomanip>
#include "simpledb.hpp"

using namespace simpledb;

void printHelp() {
    std::cout << "\n========================================\n";
    std::cout << "  SimpleDB - NoSQL Key-Value Store\n";
    std::cout << "========================================\n\n";
    std::cout << "Commands:\n";
    std::cout << "  put <key> <value>  - Store a key-value pair\n";
    std::cout << "  get <key>          - Retrieve a value by key\n";
    std::cout << "  del <key>          - Delete a key-value pair\n";
    std::cout << "  exists <key>       - Check if a key exists\n";
    std::cout << "  keys               - List all keys\n";
    std::cout << "  range <start> <end>- Get keys in range\n";
    std::cout << "  stats              - Show database statistics\n";
    std::cout << "  compact            - Compact the database file\n";
    std::cout << "  benchmark <n>      - Run benchmark with n records\n";
    std::cout << "  clear              - Clear all data\n";
    std::cout << "  help               - Show this help\n";
    std::cout << "  quit               - Exit\n\n";
}

std::vector<std::string> tokenize(const std::string& line) {
    std::vector<std::string> tokens;
    std::istringstream iss(line);
    std::string token;
    
    while (iss >> token) {
        tokens.push_back(token);
    }
    
    return tokens;
}

void runBenchmark(SimpleDB& db, int count) {
    std::cout << "\nRunning benchmark with " << count << " records...\n";
    
    // Write benchmark
    auto start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < count; i++) {
        std::string key = "key:" + std::to_string(i);
        std::string value = "value:" + std::to_string(i) + ":data:padding:for:realistic:size";
        db.put(key, value);
    }
    
    auto end = std::chrono::high_resolution_clock::now();
    auto writeTime = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    std::cout << "  Write: " << count << " records in " << writeTime << " ms ";
    std::cout << "(" << std::fixed << std::setprecision(0) 
              << (count * 1000.0 / writeTime) << " ops/sec)\n";
    
    // Read benchmark
    start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < count; i++) {
        std::string key = "key:" + std::to_string(i);
        auto value = db.get(key);
        if (!value.has_value()) {
            std::cerr << "Error: Key not found during read benchmark\n";
            return;
        }
    }
    
    end = std::chrono::high_resolution_clock::now();
    auto readTime = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    std::cout << "  Read:  " << count << " records in " << readTime << " ms ";
    std::cout << "(" << std::fixed << std::setprecision(0) 
              << (count * 1000.0 / readTime) << " ops/sec)\n";
    
    // Delete benchmark
    start = std::chrono::high_resolution_clock::now();
    
    for (int i = 0; i < count; i++) {
        std::string key = "key:" + std::to_string(i);
        db.remove(key);
    }
    
    end = std::chrono::high_resolution_clock::now();
    auto deleteTime = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
    
    std::cout << "  Delete: " << count << " records in " << deleteTime << " ms ";
    std::cout << "(" << std::fixed << std::setprecision(0) 
              << (count * 1000.0 / deleteTime) << " ops/sec)\n\n";
}

int main(int argc, char* argv[]) {
    std::string dbPath = "simpledb.db";
    
    if (argc > 1) {
        dbPath = argv[1];
    }
    
    SimpleDB db;
    
    std::cout << "Opening database: " << dbPath << std::endl;
    
    if (!db.open(dbPath)) {
        std::cerr << "Failed to open database: " << dbPath << std::endl;
        return 1;
    }
    
    printHelp();
    
    std::string line;
    while (true) {
        std::cout << "simpledb> ";
        std::cout.flush();
        
        if (!std::getline(std::cin, line)) {
            break;
        }
        
        auto tokens = tokenize(line);
        if (tokens.empty()) continue;
        
        const std::string& cmd = tokens[0];
        
        if (cmd == "quit" || cmd == "exit" || cmd == "q") {
            break;
        }
        else if (cmd == "help" || cmd == "h" || cmd == "?") {
            printHelp();
        }
        else if (cmd == "put" || cmd == "set") {
            if (tokens.size() < 3) {
                std::cout << "Usage: put <key> <value>\n";
                continue;
            }
            
            std::string key = tokens[1];
            // Join remaining tokens as value
            std::string value;
            for (size_t i = 2; i < tokens.size(); i++) {
                if (i > 2) value += " ";
                value += tokens[i];
            }
            
            if (db.put(key, value)) {
                std::cout << "OK\n";
            } else {
                std::cout << "ERROR: Failed to put\n";
            }
        }
        else if (cmd == "get") {
            if (tokens.size() < 2) {
                std::cout << "Usage: get <key>\n";
                continue;
            }
            
            auto value = db.get(tokens[1]);
            if (value.has_value()) {
                std::cout << "\"" << *value << "\"\n";
            } else {
                std::cout << "(nil)\n";
            }
        }
        else if (cmd == "del" || cmd == "delete" || cmd == "remove") {
            if (tokens.size() < 2) {
                std::cout << "Usage: del <key>\n";
                continue;
            }
            
            if (db.remove(tokens[1])) {
                std::cout << "OK (1 key removed)\n";
            } else {
                std::cout << "OK (0 keys removed)\n";
            }
        }
        else if (cmd == "exists") {
            if (tokens.size() < 2) {
                std::cout << "Usage: exists <key>\n";
                continue;
            }
            
            std::cout << (db.exists(tokens[1]) ? "true" : "false") << "\n";
        }
        else if (cmd == "keys") {
            auto allKeys = db.keys();
            std::cout << "(" << allKeys.size() << " keys)\n";
            for (const auto& key : allKeys) {
                std::cout << "  " << key << "\n";
            }
        }
        else if (cmd == "range") {
            if (tokens.size() < 3) {
                std::cout << "Usage: range <start> <end>\n";
                continue;
            }
            
            auto results = db.range(tokens[1], tokens[2]);
            std::cout << "(" << results.size() << " results)\n";
            for (const auto& [key, value] : results) {
                std::cout << "  " << key << " => \"" << value << "\"\n";
            }
        }
        else if (cmd == "stats" || cmd == "info") {
            auto s = db.stats();
            std::cout << "\nDatabase Statistics:\n";
            std::cout << "  Records:      " << s.recordCount << "\n";
            std::cout << "  File size:    " << s.fileSize << " bytes\n";
            std::cout << "  WAL size:     " << s.walSize << " bytes\n";
            std::cout << "  B-Tree height: " << s.btreeHeight << "\n\n";
        }
        else if (cmd == "compact") {
            std::cout << "Compacting database...\n";
            if (db.compact()) {
                std::cout << "OK\n";
            } else {
                std::cout << "ERROR: Compaction failed\n";
            }
        }
        else if (cmd == "benchmark" || cmd == "bench") {
            int count = 1000;
            if (tokens.size() > 1) {
                try {
                    count = std::stoi(tokens[1]);
                } catch (...) {
                    count = 1000;
                }
            }
            runBenchmark(db, count);
        }
        else if (cmd == "clear") {
            std::cout << "Are you sure? This will delete all data. (yes/no): ";
            std::string confirm;
            std::getline(std::cin, confirm);
            if (confirm == "yes" || confirm == "y") {
                db.clear();
                std::cout << "OK\n";
            } else {
                std::cout << "Cancelled\n";
            }
        }
        else {
            std::cout << "Unknown command: " << cmd << " (type 'help' for commands)\n";
        }
    }
    
    std::cout << "\nClosing database...\n";
    db.close();
    std::cout << "Goodbye!\n";
    
    return 0;
}
