#ifndef RECORD_H
#define RECORD_H

#include "types.h"
#include "status.h"
#include <vector>
#include <optional>

namespace db {

class Record {
public:
    Record() = default;
    explicit Record(uint32_t num_fields);
    ~Record() = default;
    
    // Copy and move semantics
    Record(const Record& other) = default;
    Record& operator=(const Record& other) = default;
    Record(Record&& other) noexcept = default;
    Record& operator=(Record&& other) noexcept = default;
    
    // Value access and manipulation
    Status setValue(uint32_t field_index, Value value);
    Status getValue(uint32_t field_index, Value& value) const;
    
    // Convenience typed accessors
    template<typename T>
    Status getTypedValue(uint32_t field_index, T& value) const {
        Value val;
        RETURN_IF_ERROR(getValue(field_index, val));
        
        if (!std::holds_alternative<T>(val)) {
            return Status::InvalidArgument("Type mismatch in getTypedValue");
        }
        
        value = std::get<T>(val);
        return Status::OK();
    }
    
    // Record metadata
    uint32_t getFieldCount() const { return static_cast<uint32_t>(fields_.size()); }
    bool isNull(uint32_t field_index) const;
    void setNull(uint32_t field_index);
    
    // Record ID management
    RecordID getRecordID() const { return record_id_; }
    void setRecordID(RecordID rid) { record_id_ = rid; }
    
    // Validation
    bool isValid() const;
    
    // Comparison
    bool operator==(const Record& other) const;
    bool operator!=(const Record& other) const { return !(*this == other); }
    
    // Debug/display
    std::string toString() const;

private:
    std::vector<Value> fields_;
    RecordID record_id_;
};

} // namespace db

#endif // RECORD_H