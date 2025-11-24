#include "lib/ArgParser.h"
#include "lib/Archive.h"

#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

struct Options {
  bool create = false;
  bool list = false;
  bool extract = false;
  bool append = false;
  bool del = false;
  bool concatenate = false;

  std::string file;
  std::vector<std::string> files;
};

int main(int argc, char** argv) {
  Options options;
  ArgumentParser::ArgParser parser("hamarc");
  parser.AddHelp('h', "help", "Hamming-based archive utility");
  parser.AddFlag('c', "create").StoreValue(options.create).Default(false);
  parser.AddFlag('a', "append").StoreValue(options.append).Default(false);
  parser.AddFlag('d', "delete").StoreValue(options.del).Default(false);
  parser.AddFlag('A', "concatenate").StoreValue(options.concatenate).Default(false);
  parser.AddFlag('x', "extract").StoreValue(options.extract).Default(false);
  parser.AddFlag('l', "list").StoreValue(options.list).Default(false);
  parser.AddStringArgument("files").StoreValues(options.files).MultiValue(0).Positional();
  parser.AddStringArgument('f', "file").StoreValue(options.file);

  if (!parser.Parse(argc, argv)) {
    std::cerr << "Failed to parse arguments\n";
    std::cerr << parser.HelpDescription();
    return EXIT_FAILURE;
  }

  if (parser.Help()) {
    std::cout << parser.HelpDescription();
    return EXIT_SUCCESS;
  }

  const int action_count = static_cast<int>(options.create) + static_cast<int>(options.list) +
                           static_cast<int>(options.extract) + static_cast<int>(options.append) +
                           static_cast<int>(options.del) + static_cast<int>(options.concatenate);

  if (action_count == 0) {
    std::cerr << "No action specified. Use --help for usage instructions\n";
    return EXIT_FAILURE;
  }

  if (action_count > 1) {
    std::cerr << "Specify only one action at a time\n";
    return EXIT_FAILURE;
  }

  if (options.file.empty()) {
    std::cerr << "Target archive is not specified. Use --file\n";
    return EXIT_FAILURE;
  }

  if (options.create) {
    if (options.files.empty()) {
      std::cerr << "Provide at least one input file for archive creation\n";
      return EXIT_FAILURE;
    }
    Archive archive(options.file);
    archive.AddFilesToList(options.files);
    archive.Create();
    return EXIT_SUCCESS;
  }

  Archive archive(options.file);

  if (options.list) {
    archive.WriteFileList();
    return EXIT_SUCCESS;
  }

  if (options.extract) {
    if (options.files.empty()) {
      archive.ExtractAll();
    } else {
      for (const auto& file_name : options.files) {
        archive.Extract(file_name);
      }
    }
    return EXIT_SUCCESS;
  }

  if (options.append) {
    if (options.files.empty()) {
      std::cerr << "Provide at least one file to append\n";
      return EXIT_FAILURE;
    }
    for (const auto& file_name : options.files) {
      archive.AddFileToArchive(file_name);
    }
    return EXIT_SUCCESS;
  }

  if (options.del) {
    if (options.files.empty()) {
      std::cerr << "Provide at least one file name to delete from archive\n";
      return EXIT_FAILURE;
    }
    for (const auto& file_name : options.files) {
      archive.DeleteFile(file_name);
    }
    return EXIT_SUCCESS;
  }

  if (options.concatenate) {
    if (options.files.size() != 2) {
      std::cerr << "Concatenate requires exactly two archive names\n";
      return EXIT_FAILURE;
    }
    archive.Concatenate(options.files[0], options.files[1]);
    return EXIT_SUCCESS;
  }

  return EXIT_SUCCESS;
}
