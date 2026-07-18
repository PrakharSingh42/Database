#ifndef FILE_MANAGER_H
#define FILE_MANAGER_H

#include "Page/Page.h"
#include "Page/PageHeader.h"
#include "Common/types.h"
#include "Common/status.h"
#include <string>
#include <fstream>
#include <map>
#include <mutex>

namespace db {

class FileManager {
public:
    FileManager(const std::string& data_directory);
    ~FileManager();
    
    // Prevent copying
    FileManager(const FileManager&) = delete;
    FileManager& operator=(const FileManager&) = delete;
    
    // Page-level operations
    Status readPage(const std::string& filename, PageID page_id, char* buffer);
    Status writePage(const std::string& filename, PageID page_id, const char* buffer);
    Status allocatePage(const std::string& filename, PageID* page_id);
    Status deallocatePage(const std::string& filename, PageID page_id);
    
    // File-level operations
    Status createFile(const std::string& filename);
    Status deleteFile(const std::string& filename);
    Status openFile(const std::string& filename);
    Status closeFile(const std::string& filename);
    bool fileExists(const std::string& filename);
    
    // File information
    uint32_t getPageCount(const std::string& filename);
    uint64_t getFileSize(const std::string& filename);
    
    // Synchronization
    Status syncFile(const std::string& filename);
    Status syncAll();
    
    // Space management
    Status truncateFile(const std::string& filename, PageID num_pages);
    bool hasFreePages(const std::string& filename);

private:
    struct FileInfo {
        std::fstream file;
        std::string filename;
        uint32_t page_count;
        uint64_t file_size;
        std::mutex mutex;  // Per-file synchronization
    };
    
    std::string data_directory_;
    std::map<std::string, std::unique_ptr<FileInfo>> open_files_;
    std::mutex manager_mutex_;
    
    // Internal helpers
    std::string getFullPath(const std::string& filename) const;
    FileInfo* getFileInfo(const std::string& filename);
    Status ensureFileOpen(const std::string& filename, FileInfo** info);
    off_t getPageOffset(PageID page_id) const;
    void validateFileHeader(FileInfo* info);
};

} // namespace db

#endif // FILE_MANAGER_H