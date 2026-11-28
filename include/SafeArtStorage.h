#pragma once
#include <Arduino.h>
#include <FS.h>
#include <vfs_api.h>
#include <esp_littlefs.h>
#include <esp_partition.h>
#include "Logic.h"

// LittleFS.begin() in Arduino ESP32 3.3.11 enables grow_on_mount. If an old
// superblock describes a larger filesystem, LittleFS asserts instead of
// returning an error. Probe read-only with growth disabled before allowing I/O.
class SafeArtStorage : public fs::FS {
public:
  SafeArtStorage() : fs::FS(fs::FSImplPtr(new VFSImpl())) {}

  bool begin() {
    error_ = "";
    if (!unmount()) return false;
    const esp_partition_t* part = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "spiffs");
    if (!part) { error_ = "Art partition not found"; return false; }

    esp_vfs_littlefs_conf_t conf = {};
    conf.base_path = "/littlefs";
    conf.partition_label = "spiffs";
    conf.format_if_mount_failed = false;
    conf.read_only = true;
    conf.dont_mount = false;
    conf.grow_on_mount = false;
    esp_err_t err = esp_vfs_littlefs_register(&conf);
    if (err != ESP_OK) {
      error_ = String("Art storage probe failed: ") + esp_err_to_name(err);
      return false;
    }
    registered_ = true;
    size_t recordedBytes = 0;
    // A null used-byte argument avoids traversing files from incompatible media.
    err = esp_littlefs_info("spiffs", &recordedBytes, nullptr);
    if (!unmount()) return false;
    if (err != ESP_OK || !PanelLogic::storageFits(recordedBytes, part->size)) {
      error_ = "Art storage size mismatch: recorded=" + String((unsigned long)recordedBytes) +
               ", partition=" + String((unsigned long)part->size) +
               ". Old data kept; initialize art storage only if you accept deleting it.";
      return false;
    }

    conf.read_only = false;
    // Never grow, shrink, or format automatically, including the writable mount.
    err = esp_vfs_littlefs_register(&conf);
    if (err != ESP_OK) {
      error_ = String("Art storage mount failed: ") + esp_err_to_name(err);
      return false;
    }
    registered_ = true;
    _impl->mountpoint("/littlefs");
    return true;
  }

  // Call only from the explicit authenticated, user-confirmed initialization API.
  bool formatAndBegin() {
    if (!unmount()) return false;
    esp_err_t err = esp_littlefs_format("spiffs");
    if (err != ESP_OK) {
      error_ = String("Art storage format failed: ") + esp_err_to_name(err);
      return false;
    }
    return begin();
  }

  const String& error() const { return error_; }

private:
  bool registered_ = false;
  String error_;

  bool unmount() {
    _impl->mountpoint(nullptr);
    if (!registered_) return true;
    esp_err_t err = esp_vfs_littlefs_unregister("spiffs");
    if (err != ESP_OK) {
      error_ = String("Art storage unmount failed: ") + esp_err_to_name(err);
      return false;
    }
    registered_ = false;
    return true;
  }
};
