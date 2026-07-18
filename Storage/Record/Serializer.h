#ifndef SERIALIZER_H
#define SERIALIZER_H

#include "types.h"
#include "status.h"
#include <vector>
#include <string>

namespace db {

class Schema;

class Serializer {
public:
    // Serialize a record to byte array
    static Status serialize(const Record& record, const Schema& schema, 
                           std::vector<char>& output);
    
    // Deserialize byte array to record
    static Status deserialize(const char* data, uint32_t length, 
                             const Schema& schema, Record& record);
    
    // Calculate serialized size without actually serializing
    static uint32_t getSerializedSize(const Record& record, const Schema& schema);
    
    // Single field serialization utilities
    static Status serializeField(const Value& value, DataType type, 
                                std::vector<char>& output);
    static Status deserializeField(const char* data, uint32_t& offset,
                                  DataType type, Value& value);

private:
    // Format helpers
    static void writeInt32(std::vector<char>& buffer, int32_t value);
    static void writeInt64(std::vector<char>& buffer, int64_t value);
    static void writeFloat(std::vector<char>& buffer, float value);
    static void writeDouble(std::vector<char>& buffer, double value);
    static void writeString(std::vector<char>& buffer, const std::string& str);
    static void writeBool(std::vector<char>& buffer, bool value);
    static void writeUInt32(std::vector<char>& buffer, uint32_t value);
    static void writeUInt64(std::vector<char>& buffer, uint64_t value);
    
    static int32_t readInt32(const char* data, uint32_t& offset);
    static int64_t readInt64(const char* data, uint32_t& offset);
    static float readFloat(const char* data, uint32_t& offset);
    static double readDouble(const char* data, uint32_t& offset);
    static std::string readString(const char* data, uint32_t& offset);
    static bool readBool(const char* data, uint32_t& offset);
    static uint32_t readUInt32(const char* data, uint32_t& offset);
    static uint64_t readUInt64(const char* data, uint32_t& offset);
};

} // namespace db

#endif // SERIALIZER_H