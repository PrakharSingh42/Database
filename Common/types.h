#ifndef TYPES_H
#define TYPES_H

#include <cstdint>
#include <string>
#include <vector>
#include <variant>
#include <memory>
#include "constants.h"

namespace db {

// Forward declarations
class Record;
class Schema;

// Identifiers
using PageID = uint32_t;     // Page identifier on disk
using FrameID = uint32_t;    // Frame identifier in buffer pool
using SlotID = uint16_t;     // Slot identifier within a page
using TransactionID = uint64_t;
using TableID = uint32_t;

// Record identifier - composite key for locating records
struct RecordID {
    PageID page_id;
    SlotID slot_id;
    
    bool operator==(const RecordID& other) const {
        return page_id == other.page_id && slot_id == other.slot_id;
    }
    
    bool operator!=(const RecordID& other) const {
        return !(*this == other);
    }
    
    bool isValid() const {
        return page_id != INVALID_PAGE_ID && slot_id != INVALID_SLOT_ID;
    }
};

// Data types supported by the database
enum class DataType : uint8_t {
    INVALID = 0,
    INT32,
    INT64,
    FLOAT32,
    FLOAT64,
    VARCHAR,
    BOOLEAN,
    DATE,
    TIMESTAMP,
    NULL_TYPE
};

// Value container using variant for type safety
using Value = std::variant<
    std::monostate,    // NULL
    int32_t,           // INT32
    int64_t,           // INT64
    float,             // FLOAT32
    double,            // FLOAT64
    std::string,       // VARCHAR
    bool,              // BOOLEAN
    uint32_t,          // DATE (days since epoch)
    uint64_t           // TIMESTAMP (microseconds since epoch)
>;

// Field metadata
struct FieldInfo {
    std::string name;
    DataType type;
    uint16_t max_length;  // For VARCHAR fields
    bool nullable;
    
    size_t getTypeSize() const {
        switch(type) {
            case DataType::INT32: return sizeof(int32_t);
            case DataType::INT64: return sizeof(int64_t);
            case DataType::FLOAT32: return sizeof(float);
            case DataType::FLOAT64: return sizeof(double);
            case DataType::BOOLEAN: return sizeof(bool);
            case DataType::DATE: return sizeof(uint32_t);
            case DataType::TIMESTAMP: return sizeof(uint64_t);
            case DataType::VARCHAR: return max_length;
            default: return 0;
        }
    }
};

// Page header structure
enum class PageType : uint8_t {
    INVALID = 0,
    SLOTTED_PAGE,     // General data page
    BTREE_INTERNAL,   // B+Tree internal node
    BTREE_LEAF,       // B+Tree leaf node
    FREE_PAGE,        // Available for allocation
    FILE_HEADER       // File metadata page
};

// Comparison operations
enum class CompareOp {
    EQUAL,
    NOT_EQUAL,
    LESS_THAN,
    LESS_THAN_OR_EQ,
    GREATER_THAN,
    GREATER_THAN_OR_EQ
};

} // namespace db

// Hash function for RecordID
namespace std {
    template<>
    struct hash<db::RecordID> {
        size_t operator()(const db::RecordID& rid) const {
            return hash<uint64_t>()(
                (static_cast<uint64_t>(rid.page_id) << 16) | rid.slot_id
            );
        }
    };
}

#endif // TYPES_H