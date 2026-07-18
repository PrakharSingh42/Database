#ifndef CONFIG_H
#define CONFIG_H

#include <string>
#include <cstdint>
#include "constants.h"

namespace db {

class Config {
public:
    // Singleton access (simple for learning project)
    static Config& Instance() {
        static Config instance;
        return instance;
    }

    // Buffer pool settings
    uint32_t buffer_pool_size = BUFFER_POOL_SIZE;
    uint32_t max_dirty_pages = MAX_DIRTY_PAGES;
    double dirty_page_threshold = 0.8;  // Trigger checkpoint at 80% dirty
    
    // Storage settings
    uint32_t page_size = PAGE_SIZE;
    std::string data_directory = "./data";
    bool use_direct_io = false;          // Bypass OS cache
    bool fsync_on_commit = true;         // Durability guarantee
    
    // B+Tree settings
    uint32_t btree_max_keys = BTREE_MAX_KEYS;
    uint32_t btree_min_keys = BTREE_MIN_KEYS;
    double btree_fill_factor = 0.7;      // Target fill percentage
    
    // File manager settings
    uint32_t max_open_files = MAX_OPEN_FILES;
    bool preallocate_pages = false;       // Pre-allocate file space
    uint32_t preallocation_pages = 100;   // Pages to pre-allocate
    
    // Record settings
    uint32_t max_record_size = MAX_RECORD_SIZE;
    uint32_t max_varchar_size = MAX_VARCHAR_SIZE;
    bool validate_checksums = true;       // Verify page checksums
    
    // Logging and diagnostics
    bool enable_logging = false;
    std::string log_file = "database.log";
    bool collect_statistics = false;
    
    // Performance tuning
    bool use_compression = false;
    uint32_t checkpoint_interval_sec = 300;  // 5 minutes
    
private:
    Config() = default;
    Config(const Config&) = delete;
    Config& operator=(const Config&) = delete;
    
    void validateConfig() {
        // Ensure page size is valid
        if (page_size < 512 || page_size > 65536 || (page_size & (page_size - 1)) != 0) {
            page_size = PAGE_SIZE;  // Reset to default if invalid
        }
        
        // Ensure buffer pool is reasonable
        if (buffer_pool_size < 10 || buffer_pool_size > 100000) {
            buffer_pool_size = BUFFER_POOL_SIZE;
        }
        
        // Ensure B+Tree config is valid
        if (btree_max_keys < 4) btree_max_keys = BTREE_MAX_KEYS;
        if (btree_min_keys < btree_max_keys / 4) {
            btree_min_keys = btree_max_keys / 2;
        }
    }
};

} // namespace db

#endif // CONFIG_H