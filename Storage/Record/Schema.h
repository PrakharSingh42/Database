#ifndef SCHEMA_H
#define SCHEMA_H

#include "types.h"
#include "status.h"
#include <vector>
#include <string>
#include <unordered_map>

namespace db {

class Schema {
public:
    Schema() = default;
    explicit Schema(const std::string& table_name);
    ~Schema() = default;
    
    // Copy and move semantics
    Schema(const Schema& other) = default;
    Schema& operator=(const Schema& other) = default;
    Schema(Schema&& other) noexcept = default;
    Schema& operator=(Schema&& other) noexcept = default;
    
    // Field management
    Status addField(const FieldInfo& field);
    Status addField(const std::string& name, DataType type, 
                   uint16_t max_length = 0, bool nullable = true);
    Status removeField(const std::string& name);
    Status updateField(const std::string& name, const FieldInfo& updated_field);
    
    // Field access
    const std::vector<FieldInfo>& getFields() const { return fields_; }
    uint32_t getFieldCount() const { return static_cast<uint32_t>(fields_.size()); }
    
    // Field lookup by name
    Status getFieldIndex(const std::string& name, uint32_t* index) const;
    Status getFieldInfo(const std::string& name, FieldInfo* info) const;
    Status getFieldInfo(uint32_t index, FieldInfo* info) const;
    
    // Validation
    Status validateRecord(const Record& record) const;
    bool isValidFieldName(const std::string& name) const;
    
    // Schema metadata
    const std::string& getTableName() const { return table_name_; }
    void setTableName(const std::string& name) { table_name_ = name; }
    
    // Size calculations
    uint32_t getMinRecordSize() const;
    uint32_t getMaxRecordSize() const;
    uint32_t getFixedSize() const;  // Size of all fixed-length fields
    
    // Schema comparison
    bool operator==(const Schema& other) const;
    bool operator!=(const Schema& other) const { return !(*this == other); }
    
    // Schema serialization (for storing schema in catalog)
    Status serialize(std::vector<char>& output) const;
    static Status deserialize(const char* data, uint32_t length, Schema& schema);
    
    // Debug/display
    std::string toString() const;

private:
    std::string table_name_;
    std::vector<FieldInfo> fields_;
    std::unordered_map<std::string, uint32_t> field_name_map_;  // Quick name lookup
    
    void rebuildFieldMap();
    bool isNameUnique(const std::string& name) const;
};

} // namespace db

#endif // SCHEMA_H