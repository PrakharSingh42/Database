#pragma once

#include <list>
#include <unordered_map>
#include <mutex>
#include "common/config.h"

namespace bustub {

/**
 * LRUReplacer implements the LRU replacement policy.
 * It tracks frame access patterns to choose victims when buffer is full.
 * Pinned pages cannot be evicted - this is crucial for correctness.
 */
class LRUReplacer {
 public:
  /**
   * Create a new LRUReplacer.
   */
  explicit LRUReplacer();
  
  /**
   * Destroy the LRUReplacer.
   */
  ~LRUReplacer();

  // Delete copy/move constructors and assignment operators
  LRUReplacer(const LRUReplacer &) = delete;
  LRUReplacer &operator=(const LRUReplacer &) = delete;
  LRUReplacer(LRUReplacer &&) = delete;
  LRUReplacer &operator=(LRUReplacer &&) = delete;

  /**
   * Remove the victim frame as defined by the LRU policy.
   * The victim is the least recently used frame among all unpinned frames.
   * @param[out] frame_id id of frame that was removed, undefined on failure
   * @return true if a victim frame was found, false otherwise
   */
  auto Victim(frame_id_t *frame_id) -> bool;

  /**
   * Pins a frame, indicating that it should not be victimized until it is unpinned.
   * If the frame was in the replacer, it is removed.
   * If the frame was not in the replacer, this is a no-op.
   * @param frame_id the id of the frame to pin
   */
  void Pin(frame_id_t frame_id);

  /**
   * Unpins a frame, indicating that it can now be victimized.
   * The frame is added to the replacer as the most recently used frame.
   * If the frame is already in the replacer, this is a no-op.
   * @param frame_id the id of the frame to unpin
   */
  void Unpin(frame_id_t frame_id);

  /**
   * @return the number of frames currently in the replacer that can be victimized
   */
  auto Size() -> size_t;

 private:
  // Doubly-linked list maintaining LRU order
  // Front = Most Recently Used (MRU)
  // Back = Least Recently Used (LRU)
  std::list<frame_id_t> lru_list_;
  
  // Hash map for O(1) lookup of frames in the list
  // Maps frame_id to its iterator in the lru_list_
  std::unordered_map<frame_id_t, std::list<frame_id_t>::iterator> lru_map_;
  
  // Mutex for thread safety
  std::mutex latch_;
};

}  // namespace bustub