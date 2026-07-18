#include "BufferPool.h"


namespace bustub {

BufferPoolManager::BufferPoolManager(size_t pool_size, DiskManager *disk_manager)
    : pool_size_(pool_size), disk_manager_(disk_manager) {
  // Allocate the entire buffer pool as a contiguous array of Page objects
  pages_ = new Page[pool_size_];
  
  // Initialize the free list with all frame ids
  // Frame id corresponds to the index in the pages_ array
  for (size_t i = 0; i < pool_size_; i++) {
    free_list_.push_back(static_cast<frame_id_t>(i));
  }
}

BufferPoolManager::~BufferPoolManager() {
  // Ensure all dirty pages are written to disk before destruction
  FlushAllPages();
  delete[] pages_;
}

auto BufferPoolManager::GetFreeFrame() -> frame_id_t {
  // Strategy 1: Use a frame from the free list (has never been used or was deleted)
  if (!free_list_.empty()) {
    frame_id_t frame_id = free_list_.front();
    free_list_.pop_front();
    return frame_id;
  }
  
  // Strategy 2: No free frames, try to evict one using the LRU replacer
  frame_id_t victim_frame_id;
  if (replacer_.Victim(&victim_frame_id)) {
    // Found a victim frame to evict
    Page *victim_page = &pages_[victim_frame_id];
    
    // If the victim page is dirty, write it back to disk before evicting
    if (victim_page->IsDirty()) {
      disk_manager_->WritePage(victim_page->GetPageId(), victim_page->GetData());
      victim_page->is_dirty_ = false;
    }
    
    // Remove the victim from the page table
    page_table_.erase(victim_page->GetPageId());
    
    // Reset the victim page to clean state
    victim_page->ResetMemory();
    victim_page->page_id_ = INVALID_PAGE_ID;
    victim_page->pin_count_ = 0;
    victim_page->is_dirty_ = false;
    
    return victim_frame_id;
  }
  
  // Strategy 3: All frames are pinned, no victim available
  return -1;
}

auto BufferPoolManager::FetchPage(page_id_t page_id) -> Page * {
  std::lock_guard<std::mutex> lock(latch_);
  
  // Case 1: Page is already in the buffer pool (cache hit)
  auto it = page_table_.find(page_id);
  if (it != page_table_.end()) {
    frame_id_t frame_id = it->second;
    Page *page = &pages_[frame_id];
    
    // Pin the page - it's now in use and cannot be evicted
    page->pin_count_++;
    
    // Tell the replacer this frame is now pinned (removes from eviction candidates)
    replacer_.Pin(frame_id);
    
    return page;
  }
  
  // Case 2: Page is not in memory (cache miss), need to load from disk
  frame_id_t frame_id = GetFreeFrame();
  if (frame_id == static_cast<frame_id_t>(-1)) {
    // No free frame available - all frames are pinned
    return nullptr;
  }
  
  // Load the page data from disk into the free frame
  Page *page = &pages_[frame_id];
  disk_manager_->ReadPage(page_id, page->GetData());
  
  // Set up page metadata
  page->page_id_ = page_id;
  page->pin_count_ = 1;  // Page starts pinned when fetched
  page->is_dirty_ = false;  // Just read from disk, not dirty yet
  
  // Add to page table for future lookups
  page_table_[page_id] = frame_id;
  
  return page;
}

auto BufferPoolManager::UnpinPage(page_id_t page_id, bool is_dirty) -> bool {
  std::lock_guard<std::mutex> lock(latch_);
  
  // Find the page in the page table
  auto it = page_table_.find(page_id);
  if (it == page_table_.end()) {
    // Page is not in the buffer pool
    return false;
  }
  
  frame_id_t frame_id = it->second;
  Page *page = &pages_[frame_id];
  
  // Cannot unpin a page that is not pinned
  if (page->pin_count_ <= 0) {
    return false;
  }
  
  // Decrement the pin count
  page->pin_count_--;
  
  // Update dirty flag: OR with existing to preserve previous dirty state
  // If any modification happened, the page stays dirty until flushed
  if (is_dirty) {
    page->is_dirty_ = true;
  }
  
  // If fully unpinned, the page becomes an eviction candidate
  if (page->pin_count_ == 0) {
    replacer_.Unpin(frame_id);
  }
  
  return true;
}

auto BufferPoolManager::FlushPage(page_id_t page_id) -> bool {
  std::lock_guard<std::mutex> lock(latch_);
  
  // Find the page in the page table
  auto it = page_table_.find(page_id);
  if (it == page_table_.end()) {
    // Page not found in buffer pool
    return false;
  }
  
  frame_id_t frame_id = it->second;
  Page *page = &pages_[frame_id];
  
  // Write the page data to disk
  disk_manager_->WritePage(page_id, page->GetData());
  
  // Mark as clean after successful write
  page->is_dirty_ = false;
  
  return true;
}

void BufferPoolManager::FlushAllPages() {
  std::lock_guard<std::mutex> lock(latch_);
  
  // Iterate through all frames and flush dirty pages
  for (size_t i = 0; i < pool_size_; i++) {
    Page *page = &pages_[i];
    if (page->page_id_ != INVALID_PAGE_ID && page->IsDirty()) {
      disk_manager_->WritePage(page->GetPageId(), page->GetData());
      page->is_dirty_ = false;
    }
  }
}

auto BufferPoolManager::NewPage(page_id_t *page_id) -> Page * {
  std::lock_guard<std::mutex> lock(latch_);
  
  // Get a free frame for the new page
  frame_id_t frame_id = GetFreeFrame();
  if (frame_id == static_cast<frame_id_t>(-1)) {
    // No free frame available
    return nullptr;
  }
  
  // Allocate a new page on disk
  *page_id = disk_manager_->AllocatePage();
  
  // Initialize the new page in memory
  Page *page = &pages_[frame_id];
  page->page_id_ = *page_id;
  page->pin_count_ = 1;  // New page starts pinned
  page->is_dirty_ = false;  // New page is clean
  
  // Zero out the page data for security and correctness
  page->ResetMemory();
  
  // Add to page table for future lookups
  page_table_[*page_id] = frame_id;
  
  return page;
}

auto BufferPoolManager::DeletePage(page_id_t page_id) -> bool {
  std::lock_guard<std::mutex> lock(latch_);
  
  // Find the page in the page table
  auto it = page_table_.find(page_id);
  if (it == page_table_.end()) {
    // Page doesn't exist in buffer pool - already deleted or never loaded
    return true;
  }
  
  frame_id_t frame_id = it->second;
  Page *page = &pages_[frame_id];
  
  // Cannot delete a page that is currently in use (pinned)
  if (page->pin_count_ > 0) {
    return false;
  }
  
  // Remove from page table
  page_table_.erase(it);
  
  // Reset the page metadata and data
  page->page_id_ = INVALID_PAGE_ID;
  page->pin_count_ = 0;
  page->is_dirty_ = false;
  page->ResetMemory();
  
  // Remove from replacer if it was there (it should be, since pin_count was 0)
  replacer_.Pin(frame_id);
  
  // Add back to free list for reuse
  free_list_.push_back(frame_id);
  
  // Deallocate the page on disk
  disk_manager_->DeallocatePage(page_id);
  
  return true;
}

}  // namespace bustub