#ifndef STATUS_H
#define STATUS_H

#include <string>
#include <memory>

namespace db {

class Status {
public:
    enum class Code {
        OK = 0,
        NOT_FOUND,
        CORRUPTION,
        NOT_SUPPORTED,
        INVALID_ARGUMENT,
        IO_ERROR,
        OUT_OF_MEMORY,
        BUFFER_FULL,
        PAGE_FULL,
        DISK_FULL,
        PERMISSION_DENIED,
        INTERNAL_ERROR,
        TIMEOUT,
        ABORTED
    };

    // Factory methods for creating status objects
    static Status OK() { return Status(Code::OK, ""); }
    
    static Status NotFound(const std::string& msg) { 
        return Status(Code::NOT_FOUND, msg); 
    }
    
    static Status Corruption(const std::string& msg) { 
        return Status(Code::CORRUPTION, msg); 
    }
    
    static Status NotSupported(const std::string& msg) { 
        return Status(Code::NOT_SUPPORTED, msg); 
    }
    
    static Status InvalidArgument(const std::string& msg) { 
        return Status(Code::INVALID_ARGUMENT, msg); 
    }
    
    static Status IOError(const std::string& msg) { 
        return Status(Code::IO_ERROR, msg); 
    }
    
    static Status OutOfMemory(const std::string& msg) { 
        return Status(Code::OUT_OF_MEMORY, msg); 
    }
    
    static Status BufferFull(const std::string& msg) { 
        return Status(Code::BUFFER_FULL, msg); 
    }
    
    static Status PageFull(const std::string& msg) { 
        return Status(Code::PAGE_FULL, msg); 
    }
    
    static Status DiskFull(const std::string& msg) { 
        return Status(Code::DISK_FULL, msg); 
    }
    
    static Status InternalError(const std::string& msg) { 
        return Status(Code::INTERNAL_ERROR, msg); 
    }

    // Query methods
    bool ok() const { return code_ == Code::OK; }
    bool IsNotFound() const { return code_ == Code::NOT_FOUND; }
    bool IsCorruption() const { return code_ == Code::CORRUPTION; }
    bool IsIOError() const { return code_ == Code::IO_ERROR; }
    bool IsDiskFull() const { return code_ == Code::DISK_FULL; }
    
    Code code() const { return code_; }
    const std::string& message() const { return msg_; }
    
    std::string ToString() const {
        if (ok()) return "OK";
        return "Error(" + std::to_string(static_cast<int>(code_)) + "): " + msg_;
    }

    // Allow if(Status) checks
    explicit operator bool() const { return ok(); }

private:
    Status(Code code, const std::string& msg) 
        : code_(code), msg_(msg) {}
    
    Code code_;
    std::string msg_;
};

// Macro for convenient error checking
#define RETURN_IF_ERROR(status) \
    do { \
        Status _status = (status); \
        if (!_status.ok()) return _status; \
    } while(0)

#define ASSIGN_OR_RETURN(lhs, rhs) \
    auto&& _result = (rhs); \
    if (!_result.status().ok()) return _result.status(); \
    lhs = std::move(_result.value())

} // namespace db

#endif // STATUS_H