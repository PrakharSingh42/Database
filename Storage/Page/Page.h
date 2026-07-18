#ifndef PAGE_H
#define PAGE_H

#include <cstdint>
#include <atomic>
#include <memory>
#include "Common/constants.h"
#include "Common/types.h"

namespace db {

class Page {
public:
    Page();
    virtual ~Page();
    
    // Prevent copying, allow moving
    Page(const Page&) = delete;
    Page& operator=(const Page&) = delete;
    Page(Page&& other) noexcept;
    Page& operator=(Page&& other) noexcept;
    
    // Pin/Unpin for buffer pool management
    void pin();
    void unpin();
    uint32_t getPinCount() const { return pin_count_.load(); }
    bool isPinned() const { return pin_count_.load() > 0; }
    
    // Dirty flag management
    void markDirty();
    void clearDirty();
    bool isDirty() const { return dirty_flag_.load(); }
    
    // Page identification
    PageID getPageID() const { return page_id_; }
    void setPageID(PageID page_id) { page_id_ = page_id; }
    
    // Frame identification (for buffer pool)
    FrameID getFrameID() const { return frame_id_; }
    void setFrameID(FrameID frame_id) { frame_id_ = frame_id; }
    
    // Access to raw data
    char* getData() { return data_.get(); }
    const char* getData() const { return data_.get(); }
    uint32_t getSize() const { return PAGE_SIZE; }
    
    // LSN for WAL integration (can be extended later)
    uint64_t getLSN() const { return lsn_; }
    void setLSN(uint64_t lsn) { lsn_ = lsn; }
    
    // Virtual methods for page type identification
    virtual PageType getPageType() const = 0;
    virtual bool isValid() const { return true; }
    
    // Reset page to clean state
    virtual void reset();
    
    // Access timestamps for buffer pool eviction policy
    uint64_t getLastAccessTime() const { return last_access_time_; }
    void setLastAccessTime(uint64_t time) { last_access_time_ = time; }

protected:
    std::unique_ptr<char[]> data_;     // Raw page data
    PageID page_id_;                   // Page ID on disk
    FrameID frame_id_;                 // Frame ID in buffer pool
    std::atomic<uint32_t> pin_count_;  // Reference count for buffer pool
    std::atomic<bool> dirty_flag_;     // Modified since last write
    uint64_t lsn_;                     // Log sequence number
    uint64_t last_access_time_;        // For LRU eviction
    
    // Initialize with given size
    explicit Page(uint32_t size);
};

// Result wrapper for operations that can fail
template<typename T>
class PageResult {
public:
    PageResult(Status s) : status_(std::move(s)), value_() {}
    PageResult(T val) : status_(Status::OK()), value_(std::move(val)) {}
    
    const Status& status() const { return status_; }
    T& value() { return value_; }
    const T& value() const { return value_; }
    
private:
    Status status_;
    T value_;
};

} // namespace db

#endif // PAGE_H