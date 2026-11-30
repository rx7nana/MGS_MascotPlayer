#pragma once
#include <cstdint>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>

// Exact document URLs, not an origin-prefix match. These are the two native
// Navigate targets; arbitrary same-origin files do not acquire bridge access.
namespace bridge_security {
enum class Page { Main, Settings };
inline bool allowed(Page page, const std::wstring &uri) {
  // Fragments identify positions in the same document and may change without
  // NavigationStarting. They do not grant a different document any privileges.
  return uri.substr(0, uri.find(L'#')) == (page == Page::Main ? L"https://mgs.local/index.html"
                                    : L"https://mgs.local/settings.html");
}
struct Route { Page page; std::uint64_t epoch; std::string originalId; };
class Ledger {
  std::uint64_t mainEpoch = 0, settingsEpoch = 0, sequence = 0;
  std::map<std::string, Route> pending;
public:
  std::uint64_t epoch(Page page) const {
    return page == Page::Main ? mainEpoch : settingsEpoch;
  }
  void invalidate(Page page) {
    (page == Page::Main ? mainEpoch : settingsEpoch)++;
    for (auto it = pending.begin(); it != pending.end();)
      if (it->second.page == page) it = pending.erase(it); else ++it;
  }
  std::string issue(Page page, const std::string &id) {
    if (id.empty() || id.size() > 256 || pending.size() >= 16384)
      throw std::runtime_error("Bridge request limit");
    auto key = "bridge-" + std::to_string(++sequence);
    pending.emplace(key, Route{page, epoch(page), id});
    return key;
  }
  std::optional<Route> take(const std::string &id) {
    auto it = pending.find(id);
    if (it == pending.end()) return std::nullopt;
    auto route = it->second;
    pending.erase(it);
    if (route.epoch != epoch(route.page)) return std::nullopt;
    return route;
  }
};
}
