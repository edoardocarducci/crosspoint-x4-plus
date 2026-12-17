#pragma once

#include <ArduinoJson.h>
#include <PersistableStore.h>

#include <string>
#include <vector>

class FavoritesStore : public PersistableStore<FavoritesStore> {
 public:
  static constexpr size_t MAX_FAVORITES = 64;

 private:
  std::vector<std::string> paths_;

  FavoritesStore() = default;
  ~FavoritesStore() = default;

  friend class PersistableStore<FavoritesStore>;

 public:
  static const char* getFilePath() { return "/.crosspoint/favorites.json"; }

  void toJson(JsonDocument& doc) const;
  bool fromJson(JsonVariantConst doc);

  bool isFavorite(const std::string& path) const;
  bool toggleFavorite(const std::string& path);
  bool removeByPath(const std::string& path);
  const std::vector<std::string>& getPaths() const { return paths_; }
  size_t count() const { return paths_.size(); }
};

#define FAVORITES FavoritesStore::getInstance()
