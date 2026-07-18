#include "Schema.h"
#include "Record.h"
#include <sstream>
#include <cstring>

namespace db {

Schema::Schema(const std::string& table_name) 
    : table_name_(table_name) {
}

Status Schema::addField(const FieldInfo& field) {
    if (!isValidFieldName(field.name)) {
        return Status::InvalidArgument("Invalid field name: " + field.name);
    }
    
    if (!isNameUnique(field.name)) {
        return Status::InvalidArgument("Duplicate field name: " + field.name);
    }
    
    if (field.type == DataType::VARCHAR && field.max_length == 0) {
        return Status::InvalidArgument("VARCHAR field must specify max_length");
    }
    
    if (field.max_length > MAX_VARCHAR_SIZE) {
        return Status::InvalidArgument("VARCHAR length exceeds maximum allowed");
    }
    
    if (fields_.size() >= MAX_FIELDS) {
        return Status::InvalidArgument("Maximum number of fields reached");
    }
    
    fields_.push_back(field);
    field_name_map_[field.name] = static_cast<uint32_t>(fields_.size() - 1);
    
    return Status::OK();
}

Status Schema::addField(const std::string& name, DataType type, 
                       uint16_t max_length, bool nullable) {
    FieldInfo field;
    field.name = name;
    field.type = type;
    field.max_length = max_length;
    field.nullable = nullable;
    
    return addField(field);
}

Status Schema::removeField(const std::string& name) {
    auto it = field_name_map_.find(name);
    if (it == field_name_map_.end()) {
        return Status::NotFound("Field not found: " + name);
    }
    
    uint32_t index = it->second;
    fields_.erase(fields_.begin() + index);
    rebuildFieldMap();
    
    return Status::OK();
}

Status Schema::updateField(const std::string& name, const FieldInfo& updated_field) {
    auto it = field_name_map_.find(name);
    if (it == field_name_map_.end()) {
        return Status::NotFound("Field not found: " + name);
    }
    
    uint32_t index = it->second;
    
    // Check if the new name conflicts with existing names (if name is changing)
    if (name != updated_field.name && !isNameUnique(updated_field.name)) {
        return Status::InvalidArgument("Field name already exists: " + updated_field.name);
    }
    
    fields_[index] = updated_field;
    rebuildFieldMap();
    
    return Status::OK();
}

Status Schema::getFieldIndex(const std::string& name, uint32_t* index) const {
    auto it = field_name_map_.find(name);
    if (it == field_name_map_.end()) {
        return Status::NotFound("Field not found: " + name);
    }
    
    *index = it->second;
    return Status::OK();
}

Status Schema::getFieldInfo(const std::string& name, FieldInfo* info) const {
    auto it = field_name_map_.find(name);
    if (it == field_name_map_.end()) {
        return Status::NotFound("Field not found: " + name);
    }
    
    *info = fields_[it->second];
    return Status::OK();
}

Status Schema::getFieldInfo(uint32_t index, FieldInfo* info) const {
    if (index >= fields_.size()) {
        return Status::InvalidArgument("Field index out of bounds");
    }
    
    *info = fields_[index];
    return Status::OK();
}

Status Schema::validateRecord(const Record& record) const {
    if (record.getFieldCount() != fields_.size()) {
        return Status::InvalidArgument(
            "Record field count mismatch. Expected: " + 
            std::to_string(fields_.size()) + 
            ", got: " + std::to_string(record.getFieldCount())
        );
    }
    
    for (uint32_t i = 0; i < fields_.size(); ++i) {
        Value value;
        Status s = record.getValue(i, value);
        if (!s.ok()) {
            return s;
        }
        
        // Check nullability
        if (std::holds_alternative<std::monostate>(value)) {
            if (!fields_[i].nullable) {
                return Status::InvalidArgument(
                    "NULL value not allowed for field: " + fields_[i].name
                );
            }
            continue;  // NULL is valid, skip type checking
        }
        
        // Validate type compatibility
        bool type_match = false;
        switch (fields_[i].type) {
            case DataType::INT32:
                type_match = std::holds_alternative<int32_t>(value);
                break;
            case DataType::INT64:
                type_match = std::holds_alternative<int64_t>(value);
                break;
            case DataType::FLOAT32:
                type_match = std::holds_alternative<float>(value);
                break;
            case DataType::FLOAT64:
                type_match = std::holds_alternative<double>(value);
                break;
            case DataType::VARCHAR:
                type_match = std::holds_alternative<std::string>(value);
                if (type_match) {
                    const std::string& str = std::get<std::string>(value);
                    if (str.length() > fields_[i].max_length) {
                        return Status::InvalidArgument(
                            "String too long for field: " + fields_[i].name +
                            ". Max length: " + std::to_string(fields_[i].max_length)
                        );
                    }
                }
                break;
            case DataType::BOOLEAN:
                type_match = std::holds_alternative<bool>(value);
                break;
            case DataType::DATE:
                type_match = std::holds_alternative<uint32_t>(value);
                break;
            case DataType::TIMESTAMP:
                type_match = std::holds_alternative<uint64_t>(value);
                break;
            default:
                return Status::NotSupported("Unsupported data type for field: " + fields_[i].name);
        }
        
        if (!type_match) {
            return Status::InvalidArgument(
                "Type mismatch for field: " + fields_[i].name
            );
        }
    }
    
    return Status::OK();
}

bool Schema::isValidFieldName(const std::string& name) const {
    if (name.empty()) return false;
    
    // Check for valid characters (alphanumeric and underscore)
    for (char c : name) {
        if (!std::isalnum(c) && c != '_') {
            return false;
        }
    }
    
    // Check if name starts with a letter or underscore
    if (!std::isalpha(name[0]) && name[0] != '_') {
        return false;
    }
    
    return true;
}

uint32_t Schema::getMinRecordSize() const {
    uint32_t size = sizeof(uint32_t);  // num_fields
    size += fields_.size() * sizeof(uint32_t);  // field offsets
    
    for (const auto& field : fields_) {
        if (field.nullable) {
            // NULL values still take space in the field offset array
            // but minimal data
            size += 1;  // At least 1 byte for NULL marker
        } else {
            // Non-nullable fields have their full size
            size += std::max(1u, static_cast<uint32_t>(field.getTypeSize()));
        }
    }
    
    return size;
}

uint32_t Schema::getMaxRecordSize() const {
    uint32_t size = sizeof(uint32_t);  // num_fields
    size += fields_.size() * sizeof(uint32_t);  // field offsets
    
    for (const auto& field : fields_) {
        size += field.getTypeSize();
    }
    
    return size;
}

uint32_t Schema::getFixedSize() const {
    uint32_t size = 0;
    for (const auto& field : fields_) {
        if (field.type != DataType::VARCHAR && field.type != DataType::NULL_TYPE) {
            size += field.getTypeSize();
        }
    }
    return size;
}

bool Schema::operator==(const Schema& other) const {
    if (table_name_ != other.table_name_) return false;
    if (fields_.size() != other.fields_.size()) return false;
    
    for (size_t i = 0; i < fields_.size(); ++i) {
        const auto& f1 = fields_[i];
        const auto& f2 = other.fields_[i];
        
        if (f1.name != f2.name || 
            f1.type != f2.type || 
            f1.max_length != f2.max_length ||
            f1.nullable != f2.nullable) {
            return false;
        }
    }
    
    return true;
}

Status Schema::serialize(std::vector<char>& output) const {
    output.clear();
    
    // Format: [table_name_length(2)] [table_name] [num_fields(2)] [fields...]
    
    // Write table name
    uint16_t name_length = static_cast<uint16_t>(table_name_.length());
    output.insert(output.end(), 
                 reinterpret_cast<char*>(&name_length), 
                 reinterpret_cast<char*>(&name_length) + sizeof(uint16_t));
    output.insert(output.end(), table_name_.begin(), table_name_.end());
    
    // Write number of fields
    uint32_t num_fields = static_cast<uint32_t>(fields_.size());
    output.insert(output.end(), 
                 reinterpret_cast<char*>(&num_fields), 
                 reinterpret_cast<char*>(&num_fields) + sizeof(uint32_t));
    
    // Write each field
    for (const auto& field : fields_) {
        // Field name
        uint16_t field_name_len = static_cast<uint16_t>(field.name.length());
        output.insert(output.end(), 
                     reinterpret_cast<char*>(&field_name_len), 
                     reinterpret_cast<char*>(&field_name_len) + sizeof(uint16_t));
        output.insert(output.end(), field.name.begin(), field.name.end());
        
        // Field type
        uint8_t type_byte = static_cast<uint8_t>(field.type);
        output.push_back(type_byte);
        
        // Max length (for VARCHAR)
        output.insert(output.end(), 
                     reinterpret_cast<const char*>(&field.max_length), 
                     reinterpret_cast<const char*>(&field.max_length) + sizeof(uint16_t));
        
        // Nullable flag
        output.push_back(field.nullable ? 1 : 0);
    }
    
    return Status::OK();
}

Status Schema::deserialize(const char* data, uint32_t length, Schema& schema) {
    if (!data || length < 4) {
        return Status::InvalidArgument("Invalid schema data");
    }
    
    schema = Schema();
    uint32_t offset = 0;
    
    // Read table name
    if (offset + sizeof(uint16_t) > length) {
        return Status::Corruption("Corrupted schema data: missing table name length");
    }
    uint16_t name_length;
    std::memcpy(&name_length, data + offset, sizeof(uint16_t));
    offset += sizeof(uint16_t);
    
    if (offset + name_length > length) {
        return Status::Corruption("Corrupted schema data: table name exceeds data length");
    }
    schema.table_name_ = std::string(data + offset, name_length);
    offset += name_length;
    
    // Read number of fields
    if (offset + sizeof(uint32_t) > length) {
        return Status::Corruption("Corrupted schema data: missing field count");
    }
    uint32_t num_fields;
    std::memcpy(&num_fields, data + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    
    // Read each field
    for (uint32_t i = 0; i < num_fields; ++i) {
        FieldInfo field;
        
        // Read field name
        if (offset + sizeof(uint16_t) > length) {
            return Status::Corruption("Corrupted schema data: missing field name length");
        }
        uint16_t field_name_len;
        std::memcpy(&field_name_len, data + offset, sizeof(uint16_t));
        offset += sizeof(uint16_t);
        
        if (offset + field_name_len > length) {
            return Status::Corruption("Corrupted schema data: field name exceeds data length");
        }
        field.name = std::string(data + offset, field_name_len);
        offset += field_name_len;
        
        // Read field type
        if (offset >= length) {
            return Status::Corruption("Corrupted schema data: missing field type");
        }
        field.type = static_cast<DataType>(data[offset++]);
        
        // Read max length
        if (offset + sizeof(uint16_t) > length) {
            return Status::Corruption("Corrupted schema data: missing max length");
        }
        std::memcpy(&field.max_length, data + offset, sizeof(uint16_t));
        offset += sizeof(uint16_t);
        
        // Read nullable flag
        if (offset >= length) {
            return Status::Corruption("Corrupted schema data: missing nullable flag");
        }
        field.nullable = data[offset++] != 0;
        
        // Add the field to schema
        Status s = schema.addField(field);
        if (!s.ok()) {
            return Status::Corruption("Invalid field in serialized schema: " + s.message());
        }
    }
    
    return Status::OK();
}

void Schema::rebuildFieldMap() {
    field_name_map_.clear();
    for (uint32_t i = 0; i < fields_.size(); ++i) {
        field_name_map_[fields_[i].name] = i;
    }
}

bool Schema::isNameUnique(const std::string& name) const {
    return field_name_map_.find(name) == field_name_map_.end();
}

std::string Schema::toString() const {
    std::ostringstream oss;
    oss << "Schema: " << table_name_ << " (" << fields_.size() << " fields)\n";
    
    for (size_t i = 0; i < fields_.size(); ++i) {
        const auto& field = fields_[i];
        oss << "  [" << i << "] " << field.name << ": ";
        
        switch (field.type) {
            case DataType::INT32: oss << "INT32"; break;
            case DataType::INT64: oss << "INT64"; break;
            case DataType::FLOAT32: oss << "FLOAT32"; break;
            case DataType::FLOAT64: oss << "FLOAT64"; break;
            case DataType::VARCHAR: 
                oss << "VARCHAR(" << field.max_length << ")"; 
                break;
            case DataType::BOOLEAN: oss << "BOOLEAN"; break;
            case DataType::DATE: oss << "DATE"; break;
            case DataType::TIMESTAMP: oss << "TIMESTAMP"; break;
            default: oss << "UNKNOWN"; break;
        }
        
        if (field.nullable) {
            oss << " NULLABLE";
        } else {
            oss << " NOT NULL";
        }
        
        oss << "\n";
    }
    
    return oss.str();
}

} // namespace db