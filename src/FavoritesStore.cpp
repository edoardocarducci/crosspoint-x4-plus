#include "FavoritesStore.h"

#include <Logging.h>

#include <algorithm>

void FavoritesStore::toJson(JsonDocument& doc) const {
  JsonArray arr = doc["favorites"].to<JsonArray>();
  for (const auto& path : paths_) {
    arr.add(path);
  }
}

bool FavoritesStore::fromJson(JsonVariantConst doc) {
  paths_.clear();
  JsonArrayConst arr = doc["favorites"].as<JsonArrayConst>();
  paths_.reserve(std::min(arr.size(), MAX_FAVORITES));
  for (JsonVariantConst val : arr) {
    if (paths_.size() >= MAX_FAVORITES) break;
    const char* s = val.as<const char*>();
    if (!s || s[0] == '\0') continue;
    std::string candidate(s);
    if (std::find(paths_.begin(), paths_.end(), candidate) == paths_.end()) {
      paths_.push_back(std::move(candidate));
    }
  }
  LOG_DBG("FAV", "Favorites loaded (%u entries)", static_cast<unsigned>(paths_.size()));
  return true;
}

bool FavoritesStore::isFavorite(const std::string& path) const {
  return std::find(paths_.begin(), paths_.end(), path) != paths_.end();
}

bool FavoritesStore::toggleFavorite(const std::string& path) {
  if (path.empty()) return false;
  auto it = std::find(paths_.begin(), paths_.end(), path);
  if (it != paths_.end()) {
    paths_.erase(it);
    saveToFile();
    return false;
  }
  if (paths_.size() >= MAX_FAVORITES) {
    return false;
  }
  paths_.insert(paths_.begin(), path);
  saveToFile();
  return true;
}

bool FavoritesStore::removeByPath(const std::string& path) {
  auto it = std::find(paths_.begin(), paths_.end(), path);
  if (it == paths_.end()) return false;
  paths_.erase(it);
  saveToFile();
  return true;
}
