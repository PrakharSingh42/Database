#include "Serializer.h"
#include "Record.h"
#include "Schema.h"
#include <cstring>
#include <stdexcept>

namespace db {

Status Serializer::serialize(const Record& record, const Schema& schema, 
                            std::vector<char>& output) {
    output.clear();
    
    const auto& fields = schema.getFields();
    uint32_t num_fields = fields.size();
    
    // Format: [num_fields(2)] [field_offsets(num_fields*2)] [data...]
    // First write the number of fields
    writeUInt32(output, num_fields);
    
    // Reserve space for field offsets (we'll fill them in later)
    uint32_t offset_array_pos = output.size();
    output.resize(output.size() + num_fields * sizeof(uint32_t), 0);
    
    // Write field data and record offsets
    for (uint32_t i = 0; i < num_fields; ++i) {
        // Record the offset for this field
        uint32_t field_offset = output.size();
        std::memcpy(output.data() + offset_array_pos + i * sizeof(uint32_t), 
                   &field_offset, sizeof(uint32_t));
        
        // Get the field value
        Value value;
        Status status = record.getValue(i, value);
        if (!status.ok()) {
            return status;
        }
        
        // Write the field data
        status = serializeField(value, fields[i].type, output);
        if (!status.ok()) {
            return status;
        }
    }
    
    return Status::OK();
}

Status Serializer::deserialize(const char* data, uint32_t length, 
                              const Schema& schema, Record& record) {
    if (!data || length < 4) {
        return Status::InvalidArgument("Invalid data for deserialization");
    }
    
    uint32_t offset = 0;
    uint32_t num_fields = readUInt32(data, offset);
    
    const auto& fields = schema.getFields();
    if (num_fields != fields.size()) {
        return Status::Corruption("Field count mismatch in serialized data");
    }
    
    // Read field offsets
    std::vector<uint32_t> field_offsets(num_fields);
    for (uint32_t i = 0; i < num_fields; ++i) {
        if (offset + sizeof(uint32_t) > length) {
            return Status::Corruption("Corrupted field offset array");
        }
        field_offsets[i] = readUInt32(data, offset);
    }
    
    // Read field data
    for (uint32_t i = 0; i < num_fields; ++i) {
        uint32_t field_start = field_offsets[i];
        if (field_start >= length) {
            return Status::Corruption("Invalid field offset");
        }
        
        offset = field_start;
        Value value;
        Status status = deserializeField(data, offset, fields[i].type, value);
        if (!status.ok()) {
            return status;
        }
        
        record.setValue(i, std::move(value));
    }
    
    return Status::OK();
}

uint32_t Serializer::getSerializedSize(const Record& record, const Schema& schema) {
    uint32_t size = sizeof(uint32_t); // num_fields
    
    const auto& fields = schema.getFields();
    size += fields.size() * sizeof(uint32_t); // field offsets
    
    for (size_t i = 0; i < fields.size(); ++i) {
        Value value;
        record.getValue(i, value);
        
        // Calculate field size based on type
        switch (fields[i].type) {
            case DataType::INT32:
                size += sizeof(int32_t);
                break;
            case DataType::INT64:
                size += sizeof(int64_t);
                break;
            case DataType::FLOAT32:
                size += sizeof(float);
                break;
            case DataType::FLOAT64:
                size += sizeof(double);
                break;
            case DataType::BOOLEAN:
                size += sizeof(uint8_t);
                break;
            case DataType::DATE:
                size += sizeof(uint32_t);
                break;
            case DataType::TIMESTAMP:
                size += sizeof(uint64_t);
                break;
            case DataType::VARCHAR:
                if (std::holds_alternative<std::string>(value)) {
                    size += sizeof(uint16_t) + std::get<std::string>(value).length();
                } else {
                    size += sizeof(uint16_t); // Length prefix for null string
                }
                break;
            default:
                break;
        }
    }
    
    return size;
}

// Field serialization implementations
Status Serializer::serializeField(const Value& value, DataType type, 
                                 std::vector<char>& output) {
    try {
        switch (type) {
            case DataType::INT32:
                if (std::holds_alternative<int32_t>(value)) {
                    writeInt32(output, std::get<int32_t>(value));
                } else {
                    writeInt32(output, 0); // NULL
                }
                break;
            case DataType::INT64:
                if (std::holds_alternative<int64_t>(value)) {
                    writeInt64(output, std::get<int64_t>(value));
                } else {
                    writeInt64(output, 0);
                }
                break;
            case DataType::FLOAT32:
                if (std::holds_alternative<float>(value)) {
                    writeFloat(output, std::get<float>(value));
                } else {
                    writeFloat(output, 0.0f);
                }
                break;
            case DataType::FLOAT64:
                if (std::holds_alternative<double>(value)) {
                    writeDouble(output, std::get<double>(value));
                } else {
                    writeDouble(output, 0.0);
                }
                break;
            case DataType::BOOLEAN:
                if (std::holds_alternative<bool>(value)) {
                    writeBool(output, std::get<bool>(value));
                } else {
                    writeBool(output, false);
                }
                break;
            case DataType::VARCHAR:
                if (std::holds_alternative<std::string>(value)) {
                    writeString(output, std::get<std::string>(value));
                } else {
                    writeString(output, "");
                }
                break;
            case DataType::DATE:
                if (std::holds_alternative<uint32_t>(value)) {
                    writeUInt32(output, std::get<uint32_t>(value));
                } else {
                    writeUInt32(output, 0);
                }
                break;
            case DataType::TIMESTAMP:
                if (std::holds_alternative<uint64_t>(value)) {
                    writeUInt64(output, std::get<uint64_t>(value));
                } else {
                    writeUInt64(output, 0);
                }
                break;
            default:
                return Status::NotSupported("Unsupported data type");
        }
    } catch (const std::bad_variant_access&) {
        return Status::InvalidArgument("Type mismatch in value serialization");
    }
    
    return Status::OK();
}

Status Serializer::deserializeField(const char* data, uint32_t& offset, 
                                   DataType type, Value& value) {
    try {
        switch (type) {
            case DataType::INT32:
                value = readInt32(data, offset);
                break;
            case DataType::INT64:
                value = readInt64(data, offset);
                break;
            case DataType::FLOAT32:
                value = readFloat(data, offset);
                break;
            case DataType::FLOAT64:
                value = readDouble(data, offset);
                break;
            case DataType::BOOLEAN:
                value = readBool(data, offset);
                break;
            case DataType::VARCHAR:
                value = readString(data, offset);
                break;
            case DataType::DATE:
                value = readUInt32(data, offset);
                break;
            case DataType::TIMESTAMP:
                value = readUInt64(data, offset);
                break;
            default:
                value = std::monostate{};
                return Status::NotSupported("Unsupported data type");
        }
    } catch (const std::exception& e) {
        return Status::Corruption("Failed to deserialize field: " + std::string(e.what()));
    }
    
    return Status::OK();
}

// Helper write methods
void Serializer::writeInt32(std::vector<char>& buffer, int32_t value) {
    char* ptr = reinterpret_cast<char*>(&value);
    buffer.insert(buffer.end(), ptr, ptr + sizeof(int32_t));
}

void Serializer::writeInt64(std::vector<char>& buffer, int64_t value) {
    char* ptr = reinterpret_cast<char*>(&value);
    buffer.insert(buffer.end(), ptr, ptr + sizeof(int64_t));
}

void Serializer::writeFloat(std::vector<char>& buffer, float value) {
    char* ptr = reinterpret_cast<char*>(&value);
    buffer.insert(buffer.end(), ptr, ptr + sizeof(float));
}

void Serializer::writeDouble(std::vector<char>& buffer, double value) {
    char* ptr = reinterpret_cast<char*>(&value);
    buffer.insert(buffer.end(), ptr, ptr + sizeof(double));
}

void Serializer::writeString(std::vector<char>& buffer, const std::string& str) {
    uint16_t length = static_cast<uint16_t>(str.length());
    writeUInt32(buffer, length); // Write length prefix
    buffer.insert(buffer.end(), str.begin(), str.end());
}

void Serializer::writeBool(std::vector<char>& buffer, bool value) {
    buffer.push_back(value ? 1 : 0);
}

void Serializer::writeUInt32(std::vector<char>& buffer, uint32_t value) {
    char* ptr = reinterpret_cast<char*>(&value);
    buffer.insert(buffer.end(), ptr, ptr + sizeof(uint32_t));
}

void Serializer::writeUInt64(std::vector<char>& buffer, uint64_t value) {
    char* ptr = reinterpret_cast<char*>(&value);
    buffer.insert(buffer.end(), ptr, ptr + sizeof(uint64_t));
}

// Helper read methods
int32_t Serializer::readInt32(const char* data, uint32_t& offset) {
    int32_t value;
    std::memcpy(&value, data + offset, sizeof(int32_t));
    offset += sizeof(int32_t);
    return value;
}

int64_t Serializer::readInt64(const char* data, uint32_t& offset) {
    int64_t value;
    std::memcpy(&value, data + offset, sizeof(int64_t));
    offset += sizeof(int64_t);
    return value;
}

float Serializer::readFloat(const char* data, uint32_t& offset) {
    float value;
    std::memcpy(&value, data + offset, sizeof(float));
    offset += sizeof(float);
    return value;
}

double Serializer::readDouble(const char* data, uint32_t& offset) {
    double value;
    std::memcpy(&value, data + offset, sizeof(double));
    offset += sizeof(double);
    return value;
}

std::string Serializer::readString(const char* data, uint32_t& offset) {
    uint32_t length = readUInt32(data, offset);
    if (length == 0) return "";
    std::string result(data + offset, length);
    offset += length;
    return result;
}

bool Serializer::readBool(const char* data, uint32_t& offset) {
    bool value = data[offset] != 0;
    offset += 1;
    return value;
}

uint32_t Serializer::readUInt32(const char* data, uint32_t& offset) {
    uint32_t value;
    std::memcpy(&value, data + offset, sizeof(uint32_t));
    offset += sizeof(uint32_t);
    return value;
}

uint64_t Serializer::readUInt64(const char* data, uint32_t& offset) {
    uint64_t value;
    std::memcpy(&value, data + offset, sizeof(uint64_t));
    offset += sizeof(uint64_t);
    return value;
}

} // namespace db