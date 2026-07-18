#include "Record.h"
#include <sstream>

namespace db {

Record::Record(uint32_t num_fields) 
    : fields_(num_fields, std::monostate{})
    , record_id_{INVALID_PAGE_ID, INVALID_SLOT_ID} {
}

Status Record::setValue(uint32_t field_index, Value value) {
    if (field_index >= fields_.size()) {
        return Status::InvalidArgument("Field index out of bounds");
    }
    
    fields_[field_index] = std::move(value);
    return Status::OK();
}

Status Record::getValue(uint32_t field_index, Value& value) const {
    if (field_index >= fields_.size()) {
        return Status::InvalidArgument("Field index out of bounds");
    }
    
    value = fields_[field_index];
    return Status::OK();
}

bool Record::isNull(uint32_t field_index) const {
    if (field_index >= fields_.size()) {
        return true;
    }
    return std::holds_alternative<std::monostate>(fields_[field_index]);
}

void Record::setNull(uint32_t field_index) {
    if (field_index < fields_.size()) {
        fields_[field_index] = std::monostate{};
    }
}

bool Record::isValid() const {
    return record_id_.isValid() && !fields_.empty();
}

bool Record::operator==(const Record& other) const {
    if (fields_.size() != other.fields_.size()) {
        return false;
    }
    
    for (size_t i = 0; i < fields_.size(); ++i) {
        if (fields_[i] != other.fields_[i]) {
            return false;
        }
    }
    
    return true;
}

std::string Record::toString() const {
    std::ostringstream oss;
    oss << "Record[RID=(" << record_id_.page_id << "," << record_id_.slot_id << "), fields=[";
    
    for (size_t i = 0; i < fields_.size(); ++i) {
        if (i > 0) oss << ", ";
        
        std::visit([&oss](const auto& val) {
            using T = std::decay_t<decltype(val)>;
            if constexpr (std::is_same_v<T, std::monostate>) {
                oss << "NULL";
            } else if constexpr (std::is_same_v<T, std::string>) {
                oss << "'" << val << "'";
            } else if constexpr (std::is_same_v<T, bool>) {
                oss << (val ? "true" : "false");
            } else {
                oss << val;
            }
        }, fields_[i]);
    }
    
    oss << "]]";
    return oss.str();
}

} // namespace db