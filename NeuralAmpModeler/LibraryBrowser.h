#pragma once
#include "CaptureLibrary.h"
#include <algorithm>
#include <cctype>
#include <set>
#ifdef _WIN32
#include <windows.h>
#endif

namespace nam_library
{
inline std::vector<std::string> DetailValues(const Capture& capture, const std::string& key)
{
  std::vector<std::string> values;
  for (const auto& hint : capture.hints)
    if (hint.key == key)
    {
      size_t start = 0;
      do
      {
        const auto end = key == "model" ? hint.value.find(" + ", start) : std::string::npos;
        const auto value = hint.value.substr(start, end == std::string::npos ? end : end - start);
        if (!value.empty() && std::find(values.begin(), values.end(), value) == values.end()) values.push_back(value);
        if (end == std::string::npos) break;
        start = end + 3;
      } while (start < hint.value.size());
    }
  return values;
}

inline std::string DetailQuery(const std::string& key, const std::string& value)
{
  std::string query = (key == "vendor" ? "maker" : key) + ":\"";
  for (const auto c : value) { if (c == '"' || c == '\\') query += '\\'; query += c; }
  return query + '"';
}

inline std::string BoundedQuery(std::string query)
{
  if (query.size() <= 512) return query;
  size_t end = 512;
  while (end > 0 && (static_cast<unsigned char>(query[end]) & 0xc0) == 0x80) --end;
  query.resize(end);
  return query;
}
enum class BrowserContext { Library, Cell, Rig };
inline bool Allows(BrowserContext context, FileKind kind)
{
  if (kind == FileKind::SlotPreset) return false;
  return context == BrowserContext::Library
         || (context == BrowserContext::Rig ? kind == FileKind::RigPreset
                                            : kind == FileKind::NAM || kind == FileKind::IR || kind == FileKind::Module);
}

// Fold ASCII and common Latin accents without changing the original UTF-8 paths/labels.
inline std::string SearchText(std::string text)
{
  // Each replacement fits in the bytes it consumes.
  size_t out = 0;
  for (size_t i = 0; i < text.size(); ++i)
  {
    auto c = static_cast<unsigned char>(text[i]);
    if (c == 0xc3 && i + 1 < text.size())
    {
      const auto next = static_cast<unsigned char>(text[i + 1]);
      const char* fold = nullptr;
      if ((next >= 0x80 && next <= 0x85) || (next >= 0xa0 && next <= 0xa5)) fold = "a";
      else if (next == 0x87 || next == 0xa7) fold = "c";
      else if ((next >= 0x88 && next <= 0x8b) || (next >= 0xa8 && next <= 0xab)) fold = "e";
      else if ((next >= 0x8c && next <= 0x8f) || (next >= 0xac && next <= 0xaf)) fold = "i";
      else if (next == 0x91 || next == 0xb1) fold = "n";
      else if ((next >= 0x92 && next <= 0x96) || (next >= 0xb2 && next <= 0xb6)
               || next == 0x98 || next == 0xb8) fold = "o";
      else if ((next >= 0x99 && next <= 0x9c) || (next >= 0xb9 && next <= 0xbc)) fold = "u";
      else if (next == 0x9d || next == 0xbd || next == 0xbf) fold = "y";
      else if (next == 0x9f) fold = "ss";
      if (fold)
      {
        text[out++] = fold[0];
        if (fold[1]) text[out++] = fold[1];
        ++i;
        continue;
      }
    }
    text[out++] = c >= 'A' && c <= 'Z' ? static_cast<char>(std::tolower(c)) : static_cast<char>(c);
  }
  text.resize(out);
  return text;
}

class Search
{
public:
  explicit Search(const std::string& query)
  {
    const auto text = SearchText(BoundedQuery(query));
    for (size_t i = 0; i < text.size();)
    {
      while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) ++i;
      if (i == text.size()) break;
      Term term;
      if (text[i] == '-') { term.exclude = true; ++i; }
      bool quoted = false;
      while (i < text.size())
      {
        const char c = text[i++];
        if (c == '\\' && i < text.size() && (text[i] == '"' || text[i] == '\\')) { term.text += text[i++]; continue; }
        if (c == '"') { quoted = !quoted; continue; }
        if (!quoted && std::isspace(static_cast<unsigned char>(c))) break;
        term.text += c;
      }
      if (!term.text.empty() && term.text.front() == '#')
      {
        term.field = "tag";
        term.text = NormalizeTag(term.text.substr(1));
      }
      else
      {
        const auto colon = term.text.find(':');
        if (colon != std::string::npos)
        {
          const auto field = term.text.substr(0, colon);
          if (field == "name" || field == "maker" || field == "model" || field == "path" || field == "gear" || field == "tag"
              || field == "vendor" || field == "creator" || field == "eq" || field == "gain" || field == "category" || field == "collection"
              || field == "channel" || field == "chain" || field == "settings" || field == "format" || field == "platform" || field == "mic/cab" || field == "speaker")
          {
            term.field = field;
            term.text.erase(0, colon + 1);
            if (field == "tag") term.text = NormalizeTag(term.text);
          }
        }
      }
      if (!term.text.empty()) mTerms.push_back(std::move(term));
    }
  }
  int Score(const Capture& file, std::string* stemOut = nullptr,
            const CustomTags* customTags = nullptr,
            const std::filesystem::path& favoritesFolder = {}) const
  {
    if (mTerms.empty()) return 0;
    const auto hintValues = [&](const std::string& key) {
      std::string result;
      for (const auto& hint : file.hints)
        if (hint.key == key) result.append(" ").append(hint.value).append(" ").append(hint.aliases);
      return SearchText(std::move(result));
    };
    std::string filename, maker, model, path, gear, tagText, all;
    bool hasFilename = false, hasMaker = false, hasModel = false, hasPath = false, hasGear = false, hasTags = false, hasAll = false;
    const std::vector<std::string>* itemTags = nullptr;
    const auto getItemTags = [&]() -> const std::vector<std::string>* {
      if (!hasTags)
      {
        hasTags = true;
        if (customTags && !customTags->empty())
        {
          const auto key = StarKey(file, favoritesFolder);
          if (!key.empty())
            if (auto it = customTags->find(key); it != customTags->end())
            {
              itemTags = &it->second;
              for (const auto& t : *itemTags) tagText += " #" + t + " " + t;
            }
        }
      }
      return itemTags;
    };
    const auto getFilename = [&]() -> const std::string& {
      if (!hasFilename) { filename = SearchText(PathText(file.path.stem())); hasFilename = true; }
      return filename;
    };
    const auto getMaker = [&]() -> const std::string& {
      if (!hasMaker) { maker = SearchText(file.maker) + hintValues("vendor"); hasMaker = true; }
      return maker;
    };
    const auto getModel = [&]() -> const std::string& {
      if (!hasModel) { model = SearchText(file.model) + hintValues("model"); hasModel = true; }
      return model;
    };
    const auto getPath = [&]() -> const std::string& {
      if (!hasPath) { path = SearchText(PathText(file.path)); hasPath = true; }
      return path;
    };
    const auto getGear = [&]() -> const std::string& {
      if (!hasGear) { gear = file.kind == FileKind::NAM ? SearchText(GearName(file.gear)) : std::string{}; hasGear = true; }
      return gear;
    };
    const auto getAll = [&]() -> const std::string& {
      if (!hasAll)
      {
        getItemTags();
        const auto hints = SearchText(HintSearchText(file));
        all.reserve(getFilename().size() + file.name.size() + getMaker().size() + getModel().size()
                    + getPath().size() + getGear().size() + hints.size() + tagText.size() + 6);
        all.append(getFilename()).append(" ").append(SearchText(file.name)).append(" ").append(getMaker())
           .append(" ").append(getModel()).append(" ").append(getPath()).append(" ").append(getGear())
           .append(" ").append(hints).append(tagText);
        hasAll = true;
      }
      return all;
    };
    int score = 0;
    for (const auto& term : mTerms)
    {
      bool found = false;
      if (term.field == "name") found = getFilename().find(term.text) != std::string::npos;
      else if (term.field == "maker") found = getMaker().find(term.text) != std::string::npos;
      else if (term.field == "model") found = getModel().find(term.text) != std::string::npos;
      else if (term.field == "path") found = getPath().find(term.text) != std::string::npos;
      else if (term.field == "gear") found = getGear().find(term.text) != std::string::npos;
      else if (term.field == "tag")
      {
        if (const auto* tags = getItemTags())
          found = std::find(tags->begin(), tags->end(), term.text) != tags->end();
      }
      else if (term.field.empty())
        found = getFilename().find(term.text) != std::string::npos || getAll().find(term.text) != std::string::npos;
      else found = hintValues(term.field).find(term.text) != std::string::npos;
      if (found == term.exclude) return -1;
      if (!term.exclude)
      {
        const auto& fn = getFilename();
        score += fn == term.text ? 100 : fn.find(term.text) == 0 ? 60
                 : fn.find(term.text) != std::string::npos ? 30 : 5;
      }
    }
    if (stemOut && hasFilename) *stemOut = std::move(filename);
    return score;
  }
private:
  struct Term { std::string text, field; bool exclude = false; };
  std::vector<Term> mTerms;
};

inline bool SamePath(std::filesystem::path first, std::filesystem::path second)
{
  first = first.lexically_normal().make_preferred();
  second = second.lexically_normal().make_preferred();
#ifdef _WIN32
  return CompareStringOrdinal(first.c_str(), -1, second.c_str(), -1, TRUE) == CSTR_EQUAL;
#else
  return first == second;
#endif
}

inline std::vector<std::string> ContentFolders(const Snapshot& library, const Capture& selected)
{
  std::vector<std::filesystem::path> folders{selected.path.parent_path()};
  if (!selected.hash.empty())
    for (const auto& file : library.captures)
      if (file.kind == selected.kind && file.hash == selected.hash
          && std::none_of(folders.begin(), folders.end(), [&](const auto& folder) { return SamePath(folder, file.path.parent_path()); }))
        folders.push_back(file.path.parent_path());
  std::vector<std::string> result;
  for (const auto& folder : folders) result.push_back(PathText(folder));
  return result;
}

inline std::filesystem::path ContentCopyInFolder(const Snapshot& library, const Capture& selected,
                                                 const std::filesystem::path& folder)
{
  if (SamePath(selected.path.parent_path(), folder)) return selected.path;
  std::filesystem::path result;
  if (!selected.hash.empty())
    for (const auto& file : library.captures)
      if (file.kind == selected.kind && file.hash == selected.hash && SamePath(file.path.parent_path(), folder)
          && (result.empty() || file.path < result)) result = file.path;
  return result;
}

inline bool Within(const std::filesystem::path& file, const std::filesystem::path& folder)
{
  if (folder.empty()) return true;
  auto a = file.begin(), b = folder.begin();
  for (; b != folder.end(); ++a, ++b)
  {
    if (a == file.end()) return false;
#ifdef _WIN32
    if (CompareStringOrdinal(a->c_str(), -1, b->c_str(), -1, TRUE) != CSTR_EQUAL) return false;
#else
    if (*a != *b) return false;
#endif
  }
  return true;
}

inline std::vector<size_t> Browse(const Snapshot& library, FileKind kind, const std::string& query,
                                  const std::filesystem::path& folder = {}, int gear = -1, bool relevance = true,
                                  const CustomTags* customTags = nullptr,
                                  const std::filesystem::path& favoritesFolder = {})
{
  const Search search(query);
  struct Match { size_t index; int score; std::string name, path; };
  std::vector<Match> matches;
  matches.reserve(library.captures.size());
  for (size_t i = 0; i < library.captures.size(); ++i)
  {
    const auto& file = library.captures[i];
    if (file.kind != kind || !Within(file.path, folder)
        || (kind == FileKind::NAM && gear >= 0 && static_cast<int>(file.gear) != gear)) continue;
    std::string stem;
    const int score = search.Score(file, &stem, customTags, favoritesFolder);
    if (score >= 0)
    {
      if (stem.empty()) stem = SearchText(PathText(file.path.stem()));
      matches.push_back({i, score, std::move(stem), PathText(file.path)});
    }
  }
  std::sort(matches.begin(), matches.end(), [relevance](const auto& a, const auto& b) {
    if (relevance && a.score != b.score) return a.score > b.score;
    return a.name == b.name ? a.path < b.path : a.name < b.name;
  });
  std::vector<size_t> result;
  result.reserve(matches.size());
  for (const auto& match : matches) result.push_back(match.index);
  return result;
}

// The browser's Starred filter: keeps the results that carry any star, in their order.
inline std::vector<size_t> KeepStarred(const Snapshot& library, std::vector<size_t> results, const Stars& stars,
                                       const std::filesystem::path& favoritesFolder)
{
  results.erase(std::remove_if(results.begin(), results.end(), [&](size_t index) {
    const auto key = StarKey(library.captures[index], favoritesFolder);
    return key.empty() || !stars.count(key);
  }), results.end());
  return results;
}

struct BrowserFolder { std::filesystem::path path; std::string label; int depth = 0, rootIndex = -1; size_t count = 0; };
inline std::vector<BrowserFolder> BrowserFolders(const Snapshot& library, FileKind kind,
                                                const std::vector<std::string>& roots)
{
  size_t totalKind = 0;
  for (const auto& file : library.captures)
    if (file.kind == kind) ++totalKind;
  std::vector<BrowserFolder> result{{{}, "All folders", 0, -1, totalKind}};
  std::vector<std::filesystem::path> rootPaths;
  std::vector<std::string> rootNames;
  rootPaths.reserve(roots.size());
  rootNames.reserve(roots.size());
  for (const auto& r : roots)
  {
    auto p = std::filesystem::u8path(r);
    rootNames.push_back(SearchText(PathText(p.filename())));
    rootPaths.push_back(std::move(p));
  }
  for (size_t i = 0; i < roots.size(); ++i)
  {
    const auto& root = rootPaths[i];
    // Hide roots that only hold other kinds (e.g. an IR-only folder in NAM captures).
    // Empty, missing or unscanned roots stay listed so they can still be removed.
    bool other = false;
    size_t rootCount = 0;
    // Key child counts case-insensitively on Windows so differently cased ancestors never split counts.
    struct ChildInfo { std::filesystem::path path; size_t count = 0; };
    std::map<std::string, ChildInfo> childCounts;
    // Snapshots are normally sorted by path. Reuse the ancestor counters for
    // adjacent siblings, and look them up again if the folder reappears later.
    std::filesystem::path lastFolder;
    std::vector<ChildInfo*> ancestors;
    for (const auto& file : library.captures)
    {
      if (!Within(file.path, root)) continue;
      if (file.kind != kind) { other = true; continue; }
      ++rootCount;
      auto parent = file.path.parent_path();
      if (parent != lastFolder)
      {
        lastFolder = parent;
        ancestors.clear();
        while (!parent.empty() && !SamePath(parent, root) && Within(parent, root))
        {
          auto& info = childCounts[SearchText(PathText(parent.lexically_normal()))];
          if (info.path.empty()) info.path = parent;
          ancestors.push_back(&info);
          auto next = parent.parent_path();
          if (next == parent) break;
          parent = std::move(next);
        }
      }
      for (auto* ancestor : ancestors) ++ancestor->count;
    }
    if (other && !rootCount) continue;
    auto label = PathText(root.filename());
    if (label.empty()) label = roots[i];
    const auto foldedLabel = SearchText(label);
    // Same basenames stay distinguishable, including empty or unavailable sources.
    for (size_t j = 0; j < roots.size(); ++j)
      if (i != j && rootNames[j] == foldedLabel)
      { label += " (" + std::to_string(i + 1) + ")"; break; }
    result.push_back({root, label, 0, static_cast<int>(i), rootCount});
    // Precompute relative path segments once so std::sort never re-runs
    // lexically_relative() or SearchText() inside the comparator.
    struct OrderedFolder
    {
      std::filesystem::path path;
      size_t count = 0;
      std::vector<std::pair<std::string, std::string>> parts;
    };
    std::vector<OrderedFolder> ordered;
    ordered.reserve(childCounts.size());
    for (const auto& [key, info] : childCounts)
    {
      OrderedFolder entry{info.path, info.count, {}};
      for (const auto& part : info.path.lexically_relative(root))
      {
        auto raw = PathText(part);
        auto folded = SearchText(raw);
        entry.parts.emplace_back(std::move(folded), std::move(raw));
      }
      ordered.push_back(std::move(entry));
    }
    // Compare each path component so underscore folders lead among siblings,
    // while every parent stays immediately before its own descendants.
    std::sort(ordered.begin(), ordered.end(), [](const OrderedFolder& a, const OrderedFolder& b) {
      const size_t n = std::min(a.parts.size(), b.parts.size());
      for (size_t k = 0; k < n; ++k)
      {
        const auto& [an, ar] = a.parts[k];
        const auto& [bn, br] = b.parts[k];
        if (an == bn) { if (ar != br) return ar < br; continue; }
        const bool au = !an.empty() && an.front() == '_', bu = !bn.empty() && bn.front() == '_';
        return au != bu ? au : an < bn;
      }
      return a.parts.size() < b.parts.size();
    });
    for (const auto& child : ordered)
      result.push_back({child.path, PathText(child.path.filename()), static_cast<int>(child.parts.size()), -1, child.count});
  }
  return result;
}

inline std::string HintLabel(const std::string& key)
{
  if (key == "eq") return "EQ";
  if (key == "mic/cab") return "Mic / Cab";
  if (key == "chain") return "Captured FX";
  auto label = key;
  if (!label.empty()) label[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(label[0])));
  return label;
}

} // namespace nam_library
