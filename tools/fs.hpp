#ifndef FS_HPP
#define FS_HPP

#include <experimental/filesystem>
#include <system_error>

namespace fs
{
using namespace std::experimental::filesystem;
using error_code = std::error_code;
} // namespace fs

#endif // FS_HPP
