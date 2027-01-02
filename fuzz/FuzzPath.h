#pragma once

#include "quill/backend/BackendUtilities.h"

#include <filesystem>
#include <string>
#include <system_error>

/**
 * The path of a file in a folder of this process, because libFuzzer can run several processes of a fuzzer at once. The
 * folder is in the temporary directory, the only place where OSS-Fuzz lets a fuzzer write
 */
inline std::filesystem::path fuzz_path(std::string const& filename)
{
  struct Folder
  {
    Folder() { std::filesystem::create_directories(path); }

    ~Folder()
    {
      std::error_code error;
      std::filesystem::remove_all(path, error);
    }

    std::filesystem::path path{std::filesystem::temp_directory_path() /
                               ("quill_fuzz_" + std::to_string(quill::detail::get_process_id()))};
  };

  static Folder const folder;
  return folder.path / filename;
}
