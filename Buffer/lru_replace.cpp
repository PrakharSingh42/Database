#include "buffer/lru_replacer.h"

namespace bustub {

LRUReplacer::LRUReplacer() = default;

LRUReplacer::~LRUReplacer() = default;

auto LRUReplacer::Victim(frame_id_t *frame_id) -> bool {
  std::lock_guard<std::mutex> lock(latch_);
  
  // No evictable frames available
  if (lru_list_.empty()) {
    return false;
  }
  
  // Get the least recently used frame (back of the list)
  *frame_id = lru_list_.back();
  
  // Remove the victim from both data structures
  lru_map_.erase(*frame_id);
  lru_list_.pop_back();
  
  return true;
}

void LRUReplacer::Pin(frame_id_t frame_id) {
  std::lock_guard<std::mutex> lock(latch_);
  
  // Check if the frame is in the replacer
  auto it = lru_map_.find(frame_id);
  if (it == lru_map_.end()) {
    // Frame not in replacer, nothing to do
    // This can happen when pinning a newly allocated frame
    return;
  }
  
  // Remove the frame from the replacer
  lru_list_.erase(it->second);
  lru_map_.erase(it);
}

void LRUReplacer::Unpin(frame_id_t frame_id) {
  std::lock_guard<std::mutex> lock(latch_);
  
  // If frame is already in the replacer, don't add it again
  // This can happen if Unpin is called multiple times
  if (lru_map_.find(frame_id) != lru_map_.end()) {
    return;
  }
  
  // Add the frame as most recently used (front of the list)
  lru_list_.push_front(frame_id);
  lru_map_[frame_id] = lru_list_.begin();
}

auto LRUReplacer::Size() -> size_t {
  std::lock_guard<std::mutex> lock(latch_);
  return lru_list_.size();
}

}  // namespace bustub