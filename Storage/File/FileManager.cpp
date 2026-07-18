#include "FileManager.h"
#include <sys/stat.h>
#include <cstring>
#include "Common/config.h"
namespace db {

FileManager::FileManager(const std::string& data_directory) 
    : data_directory_(data_directory) {
    // Ensure data directory exists
    #ifdef _WIN32
        _mkdir(data_directory_.c_str());
    #else
        mkdir(data_directory_.c_str(), 0755);
    #endif
}

FileManager::~FileManager() {
    // Close all open files
    for (auto& pair : open_files_) {
        if (pair.second->file.is_open()) {
            pair.second->file.close();
        }
    }
}

Status FileManager::readPage(const std::string& filename, PageID page_id, char* buffer) {
    FileInfo* info = nullptr;
    RETURN_IF_ERROR(ensureFileOpen(filename, &info));
    
    std::lock_guard<std::mutex> lock(info->mutex);
    
    if (page_id >= info->page_count) {
        return Status::InvalidArgument("Page ID out of bounds");
    }
    
    off_t offset = getPageOffset(page_id);
    info->file.seekg(offset, std::ios::beg);
    
    if (!info->file.good()) {
        return Status::IOError("Failed to seek to page " + std::to_string(page_id));
    }
    
    info->file.read(buffer, Config::Instance().page_size);
    
    if (info->file.fail()) {
        return Status::IOError("Failed to read page " + std::to_string(page_id));
    }
    
    return Status::OK();
}

Status FileManager::writePage(const std::string& filename, PageID page_id, const char* buffer) {
    FileInfo* info = nullptr;
    RETURN_IF_ERROR(ensureFileOpen(filename, &info));
    
    std::lock_guard<std::mutex> lock(info->mutex);
    
    if (page_id >= info->page_count) {
        return Status::InvalidArgument("Page ID out of bounds");
    }
    
    off_t offset = getPageOffset(page_id);
    info->file.seekp(offset, std::ios::beg);
    
    if (!info->file.good()) {
        return Status::IOError("Failed to seek to page " + std::to_string(page_id));
    }
    
    info->file.write(buffer, Config::Instance().page_size);
    
    if (info->file.fail()) {
        return Status::IOError("Failed to write page " + std::to_string(page_id));
    }
    
    // Flush immediately if configured for durability
    if (Config::Instance().fsync_on_commit) {
        info->file.flush();
    }
    
    return Status::OK();
}

Status FileManager::allocatePage(const std::string& filename, PageID* page_id) {
    FileInfo* info = nullptr;
    RETURN_IF_ERROR(ensureFileOpen(filename, &info));
    
    std::lock_guard<std::mutex> lock(info->mutex);
    
    // Simple strategy: always append at end
    *page_id = info->page_count++;
    
    // Extend the file to accommodate the new page
    off_t offset = getPageOffset(*page_id + 1);
    info->file.seekp(offset - 1, std::ios::beg);
    info->file.write("", 1);  // Extend file by one byte
    
    if (info->file.fail()) {
        return Status::DiskFull("Failed to allocate new page - disk may be full");
    }
    
    info->file_size = offset;
    
    // Initialize the new page with zeros
    char zero_page[Config::Instance().page_size] = {0};
    RETURN_IF_ERROR(writePage(filename, *page_id, zero_page));
    
    return Status::OK();
}

Status FileManager::deallocatePage(const std::string& filename, PageID page_id) {
    // Simple implementation: just mark page as free in the page header
    // A production system would maintain a free list
    PageHeader header;
    header.init(PageType::FREE_PAGE);
    
    char buffer[Config::Instance().page_size] = {0};
    std::memcpy(buffer, &header, sizeof(PageHeader));
    
    return writePage(filename, page_id, buffer);
}

Status FileManager::createFile(const std::string& filename) {
    std::string full_path = getFullPath(filename);
    
    if (fileExists(filename)) {
        return Status::InvalidArgument("File already exists: " + filename);
    }
    
    std::fstream file(full_path, std::ios::out | std::ios::binary);
    if (!file.is_open()) {
        return Status::IOError("Failed to create file: " + filename);
    }
    
    // Write file header page
    char header_page[Config::Instance().page_size] = {0};
    PageHeader* header = reinterpret_cast<PageHeader*>(header_page);
    header->init(PageType::FILE_HEADER);
    header->magic = FILE_MAGIC;
    
    file.write(header_page, Config::Instance().page_size);
    file.close();
    
    return Status::OK();
}

Status FileManager::deleteFile(const std::string& filename) {
    closeFile(filename);
    
    std::string full_path = getFullPath(filename);
    if (std::remove(full_path.c_str()) != 0) {
        return Status::IOError("Failed to delete file: " + filename);
    }
    
    return Status::OK();
}

Status FileManager::openFile(const std::string& filename) {
    std::lock_guard<std::mutex> lock(manager_mutex_);
    
    if (open_files_.find(filename) != open_files_.end()) {
        return Status::OK();  // Already open
    }
    
    if (!fileExists(filename)) {
        return Status::NotFound("File not found: " + filename);
    }
    
    std::string full_path = getFullPath(filename);
    auto info = std::make_unique<FileInfo>();
    info->filename = filename;
    info->file.open(full_path, std::ios::in | std::ios::out | std::ios::binary);
    
    if (!info->file.is_open()) {
        return Status::IOError("Failed to open file: " + filename);
    }
    
    // Get file size and calculate page count
    info->file.seekg(0, std::ios::end);
    info->file_size = info->file.tellg();
    info->file.seekg(0, std::ios::beg);
    info->page_count = info->file_size / Config::Instance().page_size;
    
    validateFileHeader(info.get());
    
    open_files_[filename] = std::move(info);
    
    return Status::OK();
}

Status FileManager::closeFile(const std::string& filename) {
    std::lock_guard<std::mutex> lock(manager_mutex_);
    
    auto it = open_files_.find(filename);
    if (it != open_files_.end()) {
        it->second->file.close();
        open_files_.erase(it);
    }
    
    return Status::OK();
}

bool FileManager::fileExists(const std::string& filename) {
    std::string full_path = getFullPath(filename);
    struct stat buffer;
    return (stat(full_path.c_str(), &buffer) == 0);
}

uint32_t FileManager::getPageCount(const std::string& filename) {
    FileInfo* info = getFileInfo(filename);
    return info ? info->page_count : 0;
}

uint64_t FileManager::getFileSize(const std::string& filename) {
    FileInfo* info = getFileInfo(filename);
    return info ? info->file_size : 0;
}

Status FileManager::syncFile(const std::string& filename) {
    FileInfo* info = getFileInfo(filename);
    if (!info) {
        return Status::NotFound("File not open: " + filename);
    }
    
    std::lock_guard<std::mutex> lock(info->mutex);
    info->file.flush();
    
    // On POSIX systems, also sync to disk
    #ifndef _WIN32
    // sync() would be called here if needed
    #endif
    
    return Status::OK();
}

Status FileManager::syncAll() {
    for (auto& pair : open_files_) {
        RETURN_IF_ERROR(syncFile(pair.first));
    }
    return Status::OK();
}

Status FileManager::truncateFile(const std::string& filename, PageID num_pages) {
    FileInfo* info = nullptr;
    RETURN_IF_ERROR(ensureFileOpen(filename, &info));
    
    std::lock_guard<std::mutex> lock(info->mutex);
    
    off_t new_size = getPageOffset(num_pages);
    
    #ifdef _WIN32
    // Windows truncation
    info->file.close();
    info->file.open(getFullPath(filename), std::ios::in | std::ios::out | std::ios::binary);
    // Truncate using Windows API if needed
    #else
    if (truncate(getFullPath(filename).c_str(), new_size) != 0) {
        return Status::IOError("Failed to truncate file: " + filename);
    }
    #endif
    
    info->page_count = num_pages;
    info->file_size = new_size;
    
    return Status::OK();
}

bool FileManager::hasFreePages(const std::string& filename) {
    // Simple implementation: check for FREE_PAGE type pages
    // A production system would maintain this metadata
    FileInfo* info = getFileInfo(filename);
    if (!info) return false;
    
    char buffer[Config::Instance().page_size];
    for (PageID i = 0; i < info->page_count; ++i) {
        Status s = readPage(filename, i, buffer);
        if (s.ok()) {
            const PageHeader* header = reinterpret_cast<const PageHeader*>(buffer);
            if (header->getPageType() == PageType::FREE_PAGE) {
                return true;
            }
        }
    }
    
    return false;
}

// Private helper methods
std::string FileManager::getFullPath(const std::string& filename) const {
    return data_directory_ + "/" + filename;
}

FileManager::FileInfo* FileManager::getFileInfo(const std::string& filename) {
    std::lock_guard<std::mutex> lock(manager_mutex_);
    auto it = open_files_.find(filename);
    return (it != open_files_.end()) ? it->second.get() : nullptr;
}

Status FileManager::ensureFileOpen(const std::string& filename, FileInfo** info) {
    *info = getFileInfo(filename);
    if (!*info) {
        RETURN_IF_ERROR(openFile(filename));
        *info = getFileInfo(filename);
        if (!*info) {
            return Status::InternalError("Failed to open file after attempt");
        }
    }
    return Status::OK();
}

off_t FileManager::getPageOffset(PageID page_id) const {
    return static_cast<off_t>(page_id) * Config::Instance().page_size;
}

void FileManager::validateFileHeader(FileInfo* info) {
    if (info->page_count < 1) return;
    
    char buffer[Config::Instance().page_size];
    info->file.seekg(0, std::ios::beg);
    info->file.read(buffer, Config::Instance().page_size);
    
    const PageHeader* header = reinterpret_cast<const PageHeader*>(buffer);
    if (header->magic != FILE_MAGIC) {
        // Invalid file header, but don't fail - just log it
        // In production, this would trigger recovery
    }
    
    info->file.seekg(0, std::ios::beg);
}

} // namespace db