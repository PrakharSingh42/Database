#pragma once

#include <list>
#include <unordered_map>
#include <mutex>
#include "buffer/lru_replacer.h"
#include "common/config.h"
#include "storage/disk/disk_manager.h"
#include "storage/page/page.h"

namespace bustub {

/**
 * BufferPoolManager manages the buffer pool, which caches disk pages in memory.
 * It sits between storage and the rest of the system and is performance-critical.
 * 
 * Core responsibilities:
 * - Maps disk pages to memory frames (page_table_)
 * - Fetches pages from disk when not in memory
 * - Evicts pages using LRU policy when buffer is full
 * - Manages dirty page flushing
 * - Ensures pinned pages are not evicted
 */
class BufferPoolManager {
 public:
  /**
   * Creates a new BufferPoolManager.
   * @param pool_size the size of the buffer pool (number of frames)
   * @param disk_manager the disk manager for disk I/O operations
   */
  BufferPoolManager(size_t pool_size, DiskManager *disk_manager);
  
  /**
   * Destroys the BufferPoolManager, flushing all dirty pages first.
   */
  ~BufferPoolManager();

  // Delete copy/move constructors and assignment operators
  BufferPoolManager(const BufferPoolManager &) = delete;
  BufferPoolManager &operator=(const BufferPoolManager &) = delete;
  BufferPoolManager(BufferPoolManager &&) = delete;
  BufferPoolManager &operator=(BufferPoolManager &&) = delete;

  /**
   * Fetch the requested page from the buffer pool.
   * If the page is already in memory, pin it and return it.
   * If not, read it from disk into a free frame (evicting if necessary).
   * 
   * @param page_id id of page to be fetched
   * @return pointer to the requested page, or nullptr if no free frame available
   */
  auto FetchPage(page_id_t page_id) -> Page *;

  /**
   * Unpin the target page from the buffer pool.
   * Decrements the pin count and marks the page as evictable if pin count reaches 0.
   * 
   * @param page_id id of page to be unpinned
   * @param is_dirty true if the page was modified since it was fetched
   * @return false if the page pin count is <= 0 before this call, true otherwise
   */
  auto UnpinPage(page_id_t page_id, bool is_dirty) -> bool;

  /**
   * Flushes the target page to disk. Does NOT remove from buffer pool.
   * 
   * @param page_id id of page to be flushed
   * @return false if the page could not be found, true otherwise
   */
  auto FlushPage(page_id_t page_id) -> bool;

  /**
   * Creates a new page in the buffer pool and on disk.
   * The new page is pinned and its data is zeroed out.
   * 
   * @param[out] page_id id of the newly created page
   * @return pointer to the new page, or nullptr if no free frame available
   */
  auto NewPage(page_id_t *page_id) -> Page *;

  /**
   * Deletes a page from the buffer pool and from disk.
   * The page must be unpinned before deletion.
   * 
   * @param page_id id of page to be deleted
   * @return false if the page is pinned and cannot be deleted, true otherwise
   */
  auto DeletePage(page_id_t page_id) -> bool;

  /**
   * Flushes all dirty pages in the buffer pool to disk.
   * Called during shutdown and checkpoint operations.
   */
  void FlushAllPages();

 private:
  /**
   * Finds a free frame for a new page.
   * First checks the free list, then tries to evict using the replacer.
   * 
   * @return frame_id of a free frame, or -1 if no frame is available (all pinned)
   */
  auto GetFreeFrame() -> frame_id_t;

  /** Number of frames in the buffer pool */
  size_t pool_size_;
  
  /** Array of page objects representing the actual buffer pool memory */
  Page *pages_;
  
  /** Maps page_id to frame_id for O(1) page lookup */
  std::unordered_map<page_id_t, frame_id_t> page_table_;
  
  /** LRU replacer for selecting victim frames during eviction */
  LRUReplacer replacer_;
  
  /** List of frame ids that are free (no page loaded) */
  std::list<frame_id_t> free_list_;
  
  /** Pointer to the disk manager for I/O operations */
  DiskManager *disk_manager_;
  
  /** Mutex for thread safety (serializes all operations) */
  std::mutex latch_;
};

}  // namespace bustub