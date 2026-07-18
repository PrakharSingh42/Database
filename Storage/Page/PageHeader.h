#ifndef PAGE_HEADER_H
#define PAGE_HEADER_H

#include <cstdint>
#include <cstring>
#include "constants.h"
#include "types.h"

namespace db {

// Fixed-size header at the start of every page (16 bytes)
// Layout: [magic(4)] [type(1)] [flags(1)] [free_space_offset(2)] [checksum(4)] [lsn(4)]
#pragma pack(push, 1)
struct PageHeader {
    uint32_t magic;          // 0xDBDBDBDB for corruption detection
    uint8_t  page_type;      // PageType enum
    uint8_t  flags;          // Bit flags (dirty, compressed, etc.)
    uint16_t free_space_offset; // Offset to start of free space
    uint32_t checksum;       // CRC32 of page contents
    uint32_t reserved;       // Padding to reach 16 bytes
    
    // Flag bits
    static constexpr uint8_t FLAG_DIRTY = 0x01;
    static constexpr uint8_t FLAG_COMPRESSED = 0x02;
    static constexpr uint8_t FLAG_HAS_OVERFLOW = 0x04;
    
    PageHeader() 
        : magic(PAGE_MAGIC)
        , page_type(static_cast<uint8_t>(PageType::INVALID))
        , flags(0)
        , free_space_offset(PAGE_SIZE)
        , checksum(0)
        , reserved(0)
    {}
    
    // Initialize header for a specific page type
    void init(PageType type) {
        magic = PAGE_MAGIC;
        page_type = static_cast<uint8_t>(type);
        flags = 0;
        free_space_offset = sizeof(PageHeader);
        checksum = 0;
        reserved = 0;
    }
    
    // Validation
    bool isValid() const {
        return magic == PAGE_MAGIC && 
               page_type > static_cast<uint8_t>(PageType::INVALID) &&
               page_type <= static_cast<uint8_t>(PageType::FILE_HEADER) &&
               free_space_offset >= sizeof(PageHeader) &&
               free_space_offset <= PAGE_SIZE;
    }
    
    // Convenience methods
    PageType getPageType() const { return static_cast<PageType>(page_type); }
    void setPageType(PageType type) { page_type = static_cast<uint8_t>(type); }
    
    bool isDirty() const { return flags & FLAG_DIRTY; }
    void setDirty(bool dirty) { 
        if (dirty) flags |= FLAG_DIRTY;
        else flags &= ~FLAG_DIRTY;
    }
    
    bool isCompressed() const { return flags & FLAG_COMPRESSED; }
    void setCompressed(bool compressed) {
        if (compressed) flags |= FLAG_COMPRESSED;
        else flags &= ~FLAG_COMPRESSED;
    }
    
    // Calculate remaining free space
    uint32_t getFreeSpace() const {
        return free_space_offset - sizeof(PageHeader);
    }
    
    // Update free space tracking
    void updateFreeSpaceOffset(uint16_t new_offset) {
        if (new_offset >= sizeof(PageHeader) && new_offset <= PAGE_SIZE) {
            free_space_offset = new_offset;
        }
    }
};
#pragma pack(pop)

static_assert(sizeof(PageHeader) == PAGE_HEADER_SIZE, 
              "PageHeader must be exactly 16 bytes");

// Utility function to read page header from raw page data
inline PageHeader* getPageHeader(char* page_data) {
    return reinterpret_cast<PageHeader*>(page_data);
}

inline const PageHeader* getPageHeader(const char* page_data) {
    return reinterpret_cast<const PageHeader*>(page_data);
}

} // namespace db

#endif // PAGE_HEADER_H