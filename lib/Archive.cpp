#include "Archive.h"
#include "Hamming.h"

#include <algorithm>
#include <filesystem>
#include <limits>
#include <cstdio>

namespace {
size_t GetEncodedChunkSize(size_t chunk_size) {
  if (chunk_size == 0) {
    return 0;
  }
  size_t data_bits = chunk_size * kByte;
  size_t control_bits = CountControlBits(data_bits);
  size_t total_bits = data_bits + control_bits;
  return (total_bits + kByte - 1) / kByte;
}

size_t GetEncodedSize(size_t file_size) {
  size_t encoded_size = 0;
  size_t full_chunks = file_size / kBufferSizeInput;
  size_t remainder = file_size % kBufferSizeInput;
  encoded_size += full_chunks * GetEncodedChunkSize(kBufferSizeInput);
  if (remainder > 0) {
    encoded_size += GetEncodedChunkSize(remainder);
  }
  return encoded_size;
}
 
std::string GetStoredFileName(const std::string& source_path) {
  std::filesystem::path path(source_path);
  if (path.has_filename()) {
    return path.filename().string();
  }
  return source_path;
}

uint8_t GetStoredNameSize(const std::string& stored_name) {
  if (stored_name.size() > std::numeric_limits<uint8_t>::max()) {
    std::cerr << "File name is too long to store in archive\n";
    std::exit(EXIT_FAILURE);
  }
  return static_cast<uint8_t>(stored_name.size());
}
}  // namespace

Archive::Archive() : name_("unknown.haf") {
}

Archive::Archive(const std::string& path) : name_(path) {
}

void Archive::AddFileToList(const std::string &file) {
  files_.push_back(file);
}

void Archive::AddFilesToList(const std::vector<std::string> &files) {
  for (const auto& element : files) {
    AddFileToList(element);
  }
}


void Archive::AddFileToArchive(const std::string& file) {
  std::ofstream archive(name_, std::ios::binary | std::ios::app);

  if (!archive.is_open()) {
    std::cerr << "Unable to open archive: " << name_ << "\n";
    std::exit(EXIT_FAILURE);
  }

  std::ifstream new_file(file, std::ios::binary);
  if (!new_file.is_open()) {
    std::cerr << "Unable to open file: " << file << "\n";
    std::exit(EXIT_FAILURE);
  }

  new_file.seekg(0, std::ios::end);
  size_t file_size = static_cast<size_t>(new_file.tellg());
  new_file.seekg(0, std::ios::beg);

  std::string stored_name = GetStoredFileName(file);
  uint8_t name_size = GetStoredNameSize(stored_name);
  archive.write(reinterpret_cast<const char*>(&name_size), sizeof(uint8_t));
  archive.write(stored_name.c_str(), stored_name.size());

  size_t remain = file_size;
  size_t encoded_size = GetEncodedSize(file_size);
  archive.write(reinterpret_cast<const char*>(&file_size), sizeof(file_size));
  archive.write(reinterpret_cast<const char*>(&encoded_size), sizeof(encoded_size));

  std::vector<char> buffer(kBufferSizeInput);

  while (remain > 0) {
    size_t chunk = std::min(remain, static_cast<size_t>(kBufferSizeInput));
    buffer.resize(chunk);
    new_file.read(reinterpret_cast<char*>(buffer.data()), chunk);
    std::vector<char> ham = EncodeHam(buffer);
    archive.write(reinterpret_cast<const char*>(ham.data()), ham.size());
    remain -= chunk;
  }


  new_file.close();
  archive.close();
}

void Archive::Create() {
  std::ofstream archive(name_, std::ios::binary);
  if (!archive.is_open()) {
    std::cerr << "Unable to create file\n";
    std::exit(EXIT_FAILURE);
  }

  for (const auto& file_name : files_) {
    std::ifstream opened_file(file_name, std::ios::binary);
    if (!opened_file.is_open()) {
      std::cerr << "Unable to open file: " << file_name << "\n";
      std::exit(EXIT_FAILURE);
    }

    opened_file.seekg(0, std::ios::end);
    size_t file_size = static_cast<size_t>(opened_file.tellg());
    opened_file.seekg(0, std::ios::beg);

    std::string stored_name = GetStoredFileName(file_name);
    uint8_t name_size = GetStoredNameSize(stored_name);
    archive.write(reinterpret_cast<const char*>(&name_size), sizeof(uint8_t));
    archive.write(stored_name.c_str(), stored_name.size());

    size_t remain = file_size;
    size_t encoded_size = GetEncodedSize(file_size);
    archive.write(reinterpret_cast<const char*>(&file_size), sizeof(file_size));
    archive.write(reinterpret_cast<const char*>(&encoded_size), sizeof(encoded_size));

    std::vector<char> buffer(kBufferSizeInput);

    while (remain > 0) {
      size_t chunk = std::min(remain, static_cast<size_t>(kBufferSizeInput));
      buffer.resize(chunk);
      opened_file.read(reinterpret_cast<char*>(buffer.data()), chunk);
      std::vector<char> ham = EncodeHam(buffer);
      archive.write(reinterpret_cast<const char*>(ham.data()), ham.size());
      remain -= chunk;
    }

    opened_file.close();
  }
  archive.close();
}

void Archive::WriteFileList() {
  std::ifstream archive(name_, std::ios::binary);

  if (!archive.is_open()) {
    std::cerr << "Unable to open archive\n";
    std::exit(EXIT_FAILURE);
  }

  uint8_t name_size;
  std::string file_name;
  size_t file_size;
  size_t encoded_size;

  while (archive.read(reinterpret_cast<char*>(&name_size), sizeof(uint8_t)))  {
    file_name.resize(name_size);
    archive.read(&file_name[0], name_size);

    archive.read(reinterpret_cast<char*>(&file_size), sizeof(size_t));
    archive.read(reinterpret_cast<char*>(&encoded_size), sizeof(size_t));

    std::cout << "File Name: " << file_name << " File Size: " << file_size << '\n';
    archive.seekg(encoded_size, std::ios::cur);
  }
  archive.close();
}

void Archive::Extract(const std::string &file) {
  std::ifstream archive(name_, std::ios::binary);

  if (!archive.is_open()) {
    std::cerr << "Unable to open archive\n";
    std::exit(EXIT_FAILURE);
  }

  uint8_t name_size;
  std::string file_name;
  size_t file_size;
  size_t encoded_size;

  bool found = false;
  while (archive.read(reinterpret_cast<char*>(&name_size), sizeof(uint8_t))) {
    file_name.resize(name_size);
    archive.read(&file_name[0], name_size);

    archive.read(reinterpret_cast<char*>(&file_size), sizeof(file_size));
    archive.read(reinterpret_cast<char*>(&encoded_size), sizeof(encoded_size));

    if (file_name == file) {
      found = true;
      std::ofstream extract_file(file_name, std::ios::binary);
      if (!extract_file.is_open()) {
        std::cerr << "Unable to open extracted file: " << file_name << "\n";
        archive.seekg(static_cast<std::streamoff>(encoded_size), std::ios::cur);
        continue;
      }

      std::vector<char> buffer;
      size_t remain_original = file_size;
      size_t remain_encoded = encoded_size;
      while (remain_original > 0 && remain_encoded > 0) {
        size_t chunk_original = std::min(remain_original, static_cast<size_t>(kBufferSizeInput));
        size_t chunk_encoded = GetEncodedChunkSize(chunk_original);
        buffer.resize(chunk_encoded);
        archive.read(reinterpret_cast<char*>(buffer.data()), chunk_encoded);
        std::vector<char> unham = DecodeHam(buffer);
        size_t to_write = std::min(unham.size(), remain_original);
        extract_file.write(reinterpret_cast<char*>(unham.data()), to_write);
        remain_original -= to_write;
        if (remain_encoded < chunk_encoded) {
          break;
        }
        remain_encoded -= chunk_encoded;
      }
      extract_file.close();
      if (remain_encoded > 0) {
        archive.seekg(static_cast<std::streamoff>(remain_encoded), std::ios::cur);
      }
      break;
    } else {
      archive.seekg(static_cast<std::streamoff>(encoded_size), std::ios::cur);
    }
  }
  archive.close();
  if (!found) {
    std::cerr << "File not found in archive: " << file << '\n';
  }
}

void Archive::ExtractAll() {
  std::ifstream archive(name_, std::ios::binary);

  if (!archive.is_open()) {
    std::cerr << "Unable to open archive\n";
    std::exit(EXIT_FAILURE);
  }

  uint8_t name_size;
  std::string file_name;
  size_t file_size;
  size_t encoded_size;

  while (archive.read(reinterpret_cast<char*>(&name_size), sizeof(uint8_t))) {
    file_name.resize(name_size);
    archive.read(&file_name[0], name_size);

    archive.read(reinterpret_cast<char*>(&file_size), sizeof(file_size));
    archive.read(reinterpret_cast<char*>(&encoded_size), sizeof(encoded_size));

    std::ofstream extract_file(file_name, std::ios::binary);

    if (!extract_file.is_open()) {
      std::cerr << "Unable to open extracted file: " << file_name << "\n";
      archive.seekg(static_cast<std::streamoff>(encoded_size), std::ios::cur);
      continue;
    }

    std::vector<char> buffer;
    size_t remain_original = file_size;
    size_t remain_encoded = encoded_size;
    while (remain_original > 0 && remain_encoded > 0) {
      size_t chunk_original = std::min(remain_original, static_cast<size_t>(kBufferSizeInput));
      size_t chunk_encoded = GetEncodedChunkSize(chunk_original);
      buffer.resize(chunk_encoded);
      archive.read(reinterpret_cast<char*>(buffer.data()), chunk_encoded);
      std::vector<char> unham = DecodeHam(buffer);
      size_t to_write = std::min(unham.size(), remain_original);
      extract_file.write(reinterpret_cast<char*>(unham.data()), to_write);
      remain_original -= to_write;
      if (remain_encoded < chunk_encoded) {
        break;
      }
      remain_encoded -= chunk_encoded;
    }
    if (remain_encoded > 0) {
      archive.seekg(static_cast<std::streamoff>(remain_encoded), std::ios::cur);
    }
    extract_file.close();

  }
  archive.close();
}

void Archive::DeleteFile(const std::string& file_to_delete) {
  std::string temp_archive_name = "temp_archive.haf";
  std::ofstream temp_archive(temp_archive_name, std::ios::binary);
  if (!temp_archive.is_open()) {
    std::cerr << "Unable to create temp archive\n";
    std::exit(EXIT_FAILURE);
  }

  std::ifstream archive(name_, std::ios::binary);
  if (!archive.is_open()) {
    std::cerr << "Unable to open archive\n";
    std::exit(EXIT_FAILURE);
  }

  uint8_t name_size;
  std::string file_name;
  size_t file_size;
  size_t encoded_size;

  while (archive.read(reinterpret_cast<char*>(&name_size), sizeof(uint8_t))) {
    file_name.resize(name_size);
    archive.read(&file_name[0], name_size);

    archive.read(reinterpret_cast<char*>(&file_size), sizeof(file_size));
    archive.read(reinterpret_cast<char*>(&encoded_size), sizeof(encoded_size));

    if (file_name != file_to_delete) {
      temp_archive.write(reinterpret_cast<char*>(&name_size), sizeof(uint8_t));
      temp_archive.write(file_name.c_str(), file_name.size());
      temp_archive.write(reinterpret_cast<char*>(&file_size), sizeof(file_size));
      temp_archive.write(reinterpret_cast<char*>(&encoded_size), sizeof(encoded_size));

      std::vector<char> buffer(kBufferSizeOutput);
      size_t remain = encoded_size;
      while (remain > 0) {
        size_t read_size = std::min(remain, static_cast<size_t>(kBufferSizeOutput));
        archive.read(reinterpret_cast<char*>(buffer.data()), read_size);

        if (archive.fail()) {
          std::cerr << "Unable to read from archive\n";
          break;
        }

        temp_archive.write(reinterpret_cast<char*>(buffer.data()), read_size);
        remain -= read_size;
      }
    } else {
      archive.seekg(static_cast<std::streamoff>(encoded_size), std::ios::cur);
    }
  }

  archive.close();
  temp_archive.close();

  std::remove(name_.c_str());
  std::rename(temp_archive_name.c_str(), name_.c_str());
}

void Archive::Concatenate(const std::string& name_arch1, const std::string& name_arch2) {
  std::ifstream arch1(name_arch1, std::ios::binary);
  std::ifstream arch2(name_arch2, std::ios::binary);

  std::ofstream concatenated(name_, std::ios::binary | std::ios::trunc);
  if (!arch2.is_open() || !arch1.is_open() || !concatenated.is_open()) {
    std::cerr << "Unable to open archive\n";
    std::exit(EXIT_FAILURE);
  }

  const size_t buffer_size = kBufferSizeInput;
  char buffer[buffer_size];

  while (!arch1.eof()) {
    arch1.read(buffer, buffer_size);
    concatenated.write(buffer, arch1.gcount());
  }

  while (!arch2.eof()) {
    arch2.read(buffer, buffer_size);
    concatenated.write(buffer, arch2.gcount());
  }

  arch1.close();
  arch2.close();
  concatenated.close();
}
