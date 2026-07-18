#ifndef CONSTANTS_H
#define CONSTANTS_H

#include <cstdint>
#include <cstddef>

namespace db {

// Page configuration
constexpr uint32_t PAGE_SIZE = 4096;        // 4KB pages - matches OS page size
constexpr uint32_t PAGE_HEADER_SIZE = 16;   // Fixed header per page
constexpr uint32_t MAX_PAGES = 1000000;     // Support up to ~4GB database initially

// Buffer pool configuration
constexpr uint32_t BUFFER_POOL_SIZE = 1000; // Number of frames in memory
constexpr uint32_t MAX_DIRTY_PAGES = 800;   // Max dirty pages before checkpoint

// B+Tree configuration  
constexpr uint32_t BTREE_MAX_KEYS = 100;    // Max keys per node (adjustable)
constexpr uint32_t BTREE_MIN_KEYS = 50;     // Min keys per node (50% fill factor)

// Record configuration
constexpr uint32_t MAX_RECORD_SIZE = 2048;  // Max size of a single record
constexpr uint32_t MAX_FIELDS = 256;        // Max columns per table
constexpr uint32_t MAX_VARCHAR_SIZE = 1024; // Max varchar length

// Identifiers
constexpr uint32_t INVALID_PAGE_ID = 0xFFFFFFFF;
constexpr uint32_t INVALID_FRAME_ID = 0xFFFFFFFF;
constexpr uint32_t INVALID_SLOT_ID = 0xFFFF;

// File system
constexpr uint32_t MAX_OPEN_FILES = 100;    // Max concurrent file handles
constexpr size_t FILE_HEADER_SIZE = 4096;   // Reserved header in each file

// Magic numbers for validation
constexpr uint32_t PAGE_MAGIC = 0xDBDBDBDB;
constexpr uint32_t FILE_MAGIC = 0xDBDB0001;

} // namespace db

#endif // CONSTANTS_H