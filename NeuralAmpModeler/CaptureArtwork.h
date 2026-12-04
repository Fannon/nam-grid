#pragma once
#include "CaptureLibrary.h"
#include <algorithm>
#include <array>
#include <fstream>

namespace nam_library
{
// Called only for the selected file. Bound both compressed bytes and decoded
// dimensions before handing optional artwork to the graphics backend.
inline std::vector<unsigned char> ReadCaptureArtwork(const Capture& capture)
{
  if ((capture.kind != FileKind::NAM && capture.kind != FileKind::IR) || capture.path.empty())
    return {};
  auto path = capture.path;
  path.replace_extension(".png");
  std::error_code error;
  if (!std::filesystem::is_regular_file(std::filesystem::symlink_status(path, error)) || error)
    return {};
  constexpr std::streamoff maxBytes = 4 * 1024 * 1024;
  constexpr uint32_t maxSide = 2048;
  std::ifstream input(path, std::ios::binary | std::ios::ate);
  const std::streamoff size = input.tellg();
  constexpr std::array<unsigned char, 16> prefix{
    137, 'P', 'N', 'G', 13, 10, 26, 10, 0, 0, 0, 13, 'I', 'H', 'D', 'R'
  };
  std::array<unsigned char, 24> header{};
  if (size < static_cast<std::streamoff>(header.size()) || size > maxBytes
      || !input.seekg(0) || !input.read(reinterpret_cast<char*>(header.data()), header.size())
      || !std::equal(prefix.begin(), prefix.end(), header.begin()))
    return {};
  const auto be32 = [&](size_t i) {
    return uint32_t(header[i]) << 24 | uint32_t(header[i + 1]) << 16 | uint32_t(header[i + 2]) << 8 | header[i + 3];
  };
  const auto width = be32(16), height = be32(20);
  if (!width || !height || width > maxSide || height > maxSide)
    return {};
  std::vector<unsigned char> bytes(static_cast<size_t>(size));
  std::copy(header.begin(), header.end(), bytes.begin());
  if (!input.read(reinterpret_cast<char*>(bytes.data() + header.size()), size - header.size()))
    return {};
  return bytes;
}

// Artwork follows the content: when the selected file has no PNG beside it, use the one beside
// another indexed copy with the same content hash (same kind), preferring the lowest path.
inline std::vector<unsigned char> ReadCaptureArtwork(const Snapshot& library, const Capture& capture)
{
  if (auto bytes = ReadCaptureArtwork(capture); !bytes.empty() || capture.hash.empty())
    return bytes;
  std::vector<const Capture*> copies;
  for (const auto& file : library.captures)
    if (file.kind == capture.kind && file.hash == capture.hash && file.path != capture.path)
      copies.push_back(&file);
  std::sort(copies.begin(), copies.end(), [](const Capture* a, const Capture* b) { return a->path < b->path; });
  for (const auto* copy : copies)
    if (auto bytes = ReadCaptureArtwork(*copy); !bytes.empty())
      return bytes;
  return {};
}
} // namespace nam_library
