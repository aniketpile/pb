// Project Binary (.pbf / PBF3) rosbag2_storage plugin.
// Compatible with ROS 2 Humble (0.15.x), Jazzy (0.26.x), and Lyrical Luth (0.33.x).
// Links strictly against include/pb_fleet.h and precompiled libpb_core.so.

#include "pb_fleet.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "pluginlib/class_list_macros.hpp"
#include "rcutils/types/uint8_array.h"
#include "rosbag2_storage/bag_metadata.hpp"
#include "rosbag2_storage/serialized_bag_message.hpp"
#include "rosbag2_storage/storage_filter.hpp"
#include "rosbag2_storage/storage_interfaces/read_write_interface.hpp"
#include "rosbag2_storage/topic_metadata.hpp"

#ifndef PB_ROSBAG2_MAJOR
#define PB_ROSBAG2_MAJOR 0
#endif
#ifndef PB_ROSBAG2_MINOR
#define PB_ROSBAG2_MINOR 26
#endif
#ifndef PB_ROSBAG2_PATCH
#define PB_ROSBAG2_PATCH 0
#endif

#define PB_ROSBAG2_AT_LEAST(maj, min) \
  ((PB_ROSBAG2_MAJOR > (maj)) || (PB_ROSBAG2_MAJOR == (maj) && PB_ROSBAG2_MINOR >= (min)))

#if PB_ROSBAG2_AT_LEAST(0, 26)
#include "rosbag2_storage/message_definition.hpp"
#endif

namespace rosbag2_storage_pb
{

namespace
{

constexpr uint64_t kDefaultMaxRamBytes = 64ULL * 1024ULL * 1024ULL;
constexpr uint64_t kEdgeMaxRamBytes = 32ULL * 1024ULL * 1024ULL;
constexpr uint64_t kDefaultWindowSec = 5ULL;
constexpr uint64_t kMinSplitFileSize = 1024ULL * 1024ULL;

struct WriterConfig
{
  uint64_t window_sec = kDefaultWindowSec;
  uint32_t precision_um = 0;  // 0 = lossless, 1000 = 1mm
  uint32_t fast_mode = 1;     // 1 = fast, 0 = balanced
  uint64_t max_ram_bytes = kDefaultMaxRamBytes;
  uint32_t fsync_each_window = 1;
};

struct WindowBound
{
  uint64_t window_id = 0;
  uint64_t start_ns = 0;
  uint64_t end_ns = 0;
};

struct ParsedSchema
{
  uint16_t id = 0;
  std::string name;
  std::string encoding;
};

struct ParsedChannel
{
  uint16_t id = 0;
  uint16_t schema_id = 0;
  std::string topic;
  std::string message_encoding;
};

struct ParsedTopicStat
{
  std::string topic;
  uint64_t messages = 0;
};

uint16_t read_u16_le(const uint8_t * p)
{
  return static_cast<uint16_t>(p[0]) | (static_cast<uint16_t>(p[1]) << 8);
}

uint32_t read_u32_le(const uint8_t * p)
{
  return static_cast<uint32_t>(p[0]) |
         (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) |
         (static_cast<uint32_t>(p[3]) << 24);
}

uint64_t read_u64_le(const uint8_t * p)
{
  uint64_t v = 0;
  for (int i = 0; i < 8; ++i) {
    v |= (static_cast<uint64_t>(p[i]) << (i * 8));
  }
  return v;
}

std::string err_to_string(const uint8_t * buf, size_t cap)
{
  const char * cstr = reinterpret_cast<const char *>(buf);
  return std::string(cstr, ::strnlen(cstr, cap));
}

bool ends_with(const std::string & s, const std::string & suffix)
{
  return s.size() >= suffix.size() &&
         s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
}

std::string trim_copy(const std::string & s)
{
  size_t a = 0;
  while (a < s.size() && std::isspace(static_cast<unsigned char>(s[a]))) {
    ++a;
  }
  size_t b = s.size();
  while (b > a && std::isspace(static_cast<unsigned char>(s[b - 1]))) {
    --b;
  }
  return s.substr(a, b - a);
}

std::string lower_copy(std::string s)
{
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
    return static_cast<char>(std::tolower(c));
  });
  return s;
}

std::string unquote_copy(const std::string & s)
{
  if (s.size() >= 2 &&
      ((s.front() == '"' && s.back() == '"') || (s.front() == '\'' && s.back() == '\'')))
  {
    return s.substr(1, s.size() - 2);
  }
  return s;
}

bool parse_bool_val(const std::string & raw, uint32_t & out)
{
  const std::string v = lower_copy(raw);
  if (v == "1" || v == "true" || v == "yes" || v == "on") {
    out = 1;
    return true;
  }
  if (v == "0" || v == "false" || v == "no" || v == "off") {
    out = 0;
    return true;
  }
  return false;
}

void apply_preset(const std::string & raw_preset, WriterConfig & cfg)
{
  const std::string p = lower_copy(trim_copy(raw_preset));
  if (p.empty() || p == "default" || p == "none" || p == "n" || p == "lossless" || p == "lossless_fast") {
    cfg.precision_um = 0;
    cfg.fast_mode = 1;
    cfg.window_sec = kDefaultWindowSec;
    cfg.max_ram_bytes = kDefaultMaxRamBytes;
    cfg.fsync_each_window = 1;
  } else if (p == "lossless_balanced" || p == "balanced") {
    cfg.precision_um = 0;
    cfg.fast_mode = 0;
    cfg.window_sec = kDefaultWindowSec;
    cfg.max_ram_bytes = kDefaultMaxRamBytes;
    cfg.fsync_each_window = 1;
  } else if (p == "lidar_1mm" || p == "quant_1mm" || p == "1mm") {
    cfg.precision_um = 1000;
    cfg.fast_mode = 1;
    cfg.window_sec = kDefaultWindowSec;
    cfg.max_ram_bytes = kDefaultMaxRamBytes;
    cfg.fsync_each_window = 1;
  } else if (p == "lidar_1mm_balanced" || p == "quant_1mm_balanced" || p == "1mm_balanced") {
    cfg.precision_um = 1000;
    cfg.fast_mode = 0;
    cfg.window_sec = kDefaultWindowSec;
    cfg.max_ram_bytes = kDefaultMaxRamBytes;
    cfg.fsync_each_window = 1;
  } else if (p == "edge" || p == "edge_lossless") {
    cfg.precision_um = 0;
    cfg.fast_mode = 1;
    cfg.window_sec = kDefaultWindowSec;
    cfg.max_ram_bytes = kEdgeMaxRamBytes;
    cfg.fsync_each_window = 1;
  } else if (p == "edge_1mm") {
    cfg.precision_um = 1000;
    cfg.fast_mode = 1;
    cfg.window_sec = kDefaultWindowSec;
    cfg.max_ram_bytes = kEdgeMaxRamBytes;
    cfg.fsync_each_window = 1;
  } else {
    throw std::runtime_error(
      "Unknown pb storage preset profile '" + raw_preset +
      "' (valid: default, lossless, lossless_balanced, lidar_1mm, lidar_1mm_balanced, edge, edge_1mm)");
  }
}

void apply_config_file(const std::string & path, WriterConfig & cfg)
{
  std::ifstream ifs(path);
  if (!ifs.is_open()) {
    throw std::runtime_error("Failed to open pb storage_config_uri: " + path);
  }
  std::string line;
  while (std::getline(ifs, line)) {
    const size_t hash_pos = line.find('#');
    if (hash_pos != std::string::npos) {
      line.resize(hash_pos);
    }
    line = trim_copy(line);
    if (line.empty()) {
      continue;
    }
    size_t sep = line.find(':');
    if (sep == std::string::npos) {
      sep = line.find('=');
    }
    if (sep == std::string::npos) {
      continue;
    }
    const std::string key = lower_copy(trim_copy(line.substr(0, sep)));
    const std::string val = unquote_copy(trim_copy(line.substr(sep + 1)));
    if (val.empty()) {
      continue;
    }
    if (key == "profile" || key == "preset") {
      apply_preset(val, cfg);
    } else if (key == "window_sec") {
      cfg.window_sec = std::stoull(val);
    } else if (key == "precision_um") {
      cfg.precision_um = static_cast<uint32_t>(std::stoul(val));
    } else if (key == "fast_mode") {
      uint32_t b = 1;
      if (!parse_bool_val(val, b)) {
        throw std::runtime_error("Invalid fast_mode value in storage_config_uri: " + val);
      }
      cfg.fast_mode = b;
    } else if (key == "level") {
      const std::string lv = lower_copy(val);
      if (lv == "fast") {
        cfg.fast_mode = 1;
      } else if (lv == "balanced") {
        cfg.fast_mode = 0;
      } else {
        throw std::runtime_error("Invalid level value in storage_config_uri: " + val);
      }
    } else if (key == "max_ram_mb") {
      cfg.max_ram_bytes = std::stoull(val) * 1024ULL * 1024ULL;
    } else if (key == "max_ram_bytes") {
      cfg.max_ram_bytes = std::stoull(val);
    } else if (key == "fsync_each_window") {
      uint32_t b = 1;
      if (!parse_bool_val(val, b)) {
        throw std::runtime_error("Invalid fsync_each_window value in storage_config_uri: " + val);
      }
      cfg.fsync_each_window = b;
    }
  }
}

// ---------------------------------------------------------------------------
// Minimal zero-dependency JSON parser for pb_pbf_info_json() output.
// ---------------------------------------------------------------------------
class JsonScanner
{
public:
  explicit JsonScanner(const std::string & s)
  : s_(s)
  {
  }

  void skip_ws()
  {
    while (p_ < s_.size() && std::isspace(static_cast<unsigned char>(s_[p_]))) {
      ++p_;
    }
  }

  bool eof()
  {
    skip_ws();
    return p_ >= s_.size();
  }

  char peek()
  {
    skip_ws();
    return (p_ < s_.size()) ? s_[p_] : '\0';
  }

  bool consume(char ch)
  {
    skip_ws();
    if (p_ < s_.size() && s_[p_] == ch) {
      ++p_;
      return true;
    }
    return false;
  }

  std::string parse_string()
  {
    skip_ws();
    if (p_ >= s_.size() || s_[p_] != '"') {
      return {};
    }
    ++p_;
    std::string out;
    while (p_ < s_.size()) {
      char c = s_[p_++];
      if (c == '"') {
        break;
      }
      if (c == '\\' && p_ < s_.size()) {
        char e = s_[p_++];
        switch (e) {
          case '"': out.push_back('"'); break;
          case '\\': out.push_back('\\'); break;
          case '/': out.push_back('/'); break;
          case 'b': out.push_back('\b'); break;
          case 'f': out.push_back('\f'); break;
          case 'n': out.push_back('\n'); break;
          case 'r': out.push_back('\r'); break;
          case 't': out.push_back('\t'); break;
          case 'u':
            if (p_ + 4 <= s_.size()) {
              unsigned int code = 0;
              for (int i = 0; i < 4; ++i) {
                char h = s_[p_++];
                code <<= 4;
                if (h >= '0' && h <= '9') {
                  code |= static_cast<unsigned int>(h - '0');
                } else if (h >= 'a' && h <= 'f') {
                  code |= static_cast<unsigned int>(10 + (h - 'a'));
                } else if (h >= 'A' && h <= 'F') {
                  code |= static_cast<unsigned int>(10 + (h - 'A'));
                }
              }
              if (code < 0x80) {
                out.push_back(static_cast<char>(code));
              } else {
                out.push_back('?');
              }
            }
            break;
          default:
            out.push_back(e);
            break;
        }
      } else {
        out.push_back(c);
      }
    }
    return out;
  }

  uint64_t parse_u64()
  {
    skip_ws();
    uint64_t v = 0;
    while (p_ < s_.size() && s_[p_] >= '0' && s_[p_] <= '9') {
      v = v * 10ULL + static_cast<uint64_t>(s_[p_] - '0');
      ++p_;
    }
    return v;
  }

  void skip_value()
  {
    skip_ws();
    if (p_ >= s_.size()) {
      return;
    }
    const char c = s_[p_];
    if (c == '"') {
      (void)parse_string();
    } else if (c == '{') {
      ++p_;
      if (consume('}')) {
        return;
      }
      while (!eof()) {
        (void)parse_string();
        (void)consume(':');
        skip_value();
        if (!consume(',')) {
          (void)consume('}');
          break;
        }
      }
    } else if (c == '[') {
      ++p_;
      if (consume(']')) {
        return;
      }
      while (!eof()) {
        skip_value();
        if (!consume(',')) {
          (void)consume(']');
          break;
        }
      }
    } else {
      while (p_ < s_.size() && s_[p_] != ',' && s_[p_] != '}' && s_[p_] != ']' &&
             !std::isspace(static_cast<unsigned char>(s_[p_])))
      {
        ++p_;
      }
    }
  }

private:
  const std::string & s_;
  size_t p_ = 0;
};

struct ParsedIndexInfo
{
  uint64_t total_messages = 0;
  uint64_t start_ns = 0;
  uint64_t end_ns = 0;
  std::vector<ParsedSchema> schemas;
  std::vector<ParsedChannel> channels;
  std::vector<ParsedTopicStat> topics;
  std::vector<WindowBound> windows;
};

ParsedIndexInfo parse_index_json(const std::string & json)
{
  ParsedIndexInfo info;
  JsonScanner sc(json);
  if (!sc.consume('{')) {
    return info;
  }
  while (!sc.eof() && sc.peek() != '}') {
    const std::string key = sc.parse_string();
    (void)sc.consume(':');
    if (key == "total_messages") {
      info.total_messages = sc.parse_u64();
    } else if (key == "start_ns") {
      info.start_ns = sc.parse_u64();
    } else if (key == "end_ns") {
      info.end_ns = sc.parse_u64();
    } else if (key == "schemas" && sc.consume('[')) {
      while (!sc.eof() && sc.peek() != ']') {
        ParsedSchema item;
        if (sc.consume('{')) {
          while (!sc.eof() && sc.peek() != '}') {
            const std::string fk = sc.parse_string();
            (void)sc.consume(':');
            if (fk == "id") {
              item.id = static_cast<uint16_t>(sc.parse_u64());
            } else if (fk == "name") {
              item.name = sc.parse_string();
            } else if (fk == "encoding") {
              item.encoding = sc.parse_string();
            } else {
              sc.skip_value();
            }
            (void)sc.consume(',');
          }
          (void)sc.consume('}');
          info.schemas.push_back(std::move(item));
        } else {
          sc.skip_value();
        }
        (void)sc.consume(',');
      }
      (void)sc.consume(']');
    } else if (key == "channels" && sc.consume('[')) {
      while (!sc.eof() && sc.peek() != ']') {
        ParsedChannel item;
        if (sc.consume('{')) {
          while (!sc.eof() && sc.peek() != '}') {
            const std::string fk = sc.parse_string();
            (void)sc.consume(':');
            if (fk == "id") {
              item.id = static_cast<uint16_t>(sc.parse_u64());
            } else if (fk == "schema_id") {
              item.schema_id = static_cast<uint16_t>(sc.parse_u64());
            } else if (fk == "topic") {
              item.topic = sc.parse_string();
            } else if (fk == "message_encoding") {
              item.message_encoding = sc.parse_string();
            } else {
              sc.skip_value();
            }
            (void)sc.consume(',');
          }
          (void)sc.consume('}');
          info.channels.push_back(std::move(item));
        } else {
          sc.skip_value();
        }
        (void)sc.consume(',');
      }
      (void)sc.consume(']');
    } else if (key == "topics" && sc.consume('[')) {
      while (!sc.eof() && sc.peek() != ']') {
        ParsedTopicStat item;
        if (sc.consume('{')) {
          while (!sc.eof() && sc.peek() != '}') {
            const std::string fk = sc.parse_string();
            (void)sc.consume(':');
            if (fk == "topic") {
              item.topic = sc.parse_string();
            } else if (fk == "messages") {
              item.messages = sc.parse_u64();
            } else {
              sc.skip_value();
            }
            (void)sc.consume(',');
          }
          (void)sc.consume('}');
          info.topics.push_back(std::move(item));
        } else {
          sc.skip_value();
        }
        (void)sc.consume(',');
      }
      (void)sc.consume(']');
    } else if (key == "windows" && sc.consume('[')) {
      while (!sc.eof() && sc.peek() != ']') {
        WindowBound item;
        if (sc.consume('{')) {
          while (!sc.eof() && sc.peek() != '}') {
            const std::string fk = sc.parse_string();
            (void)sc.consume(':');
            if (fk == "window_id") {
              item.window_id = sc.parse_u64();
            } else if (fk == "start_ns") {
              item.start_ns = sc.parse_u64();
            } else if (fk == "end_ns") {
              item.end_ns = sc.parse_u64();
            } else {
              sc.skip_value();
            }
            (void)sc.consume(',');
          }
          (void)sc.consume('}');
          info.windows.push_back(std::move(item));
        } else {
          sc.skip_value();
        }
        (void)sc.consume(',');
      }
      (void)sc.consume(']');
    } else {
      sc.skip_value();
    }
    (void)sc.consume(',');
  }
  return info;
}

std::chrono::time_point<std::chrono::high_resolution_clock> ns_to_time_point(uint64_t ns)
{
  return std::chrono::time_point<std::chrono::high_resolution_clock>(
    std::chrono::duration_cast<std::chrono::high_resolution_clock::duration>(
      std::chrono::nanoseconds(ns)));
}

}  // namespace

class PbStoragePlugin : public rosbag2_storage::storage_interfaces::ReadWriteInterface
{
public:
  PbStoragePlugin()
  {
    if (pb_fleet_abi_version() != PB_FLEET_ABI_VERSION) {
      throw std::runtime_error("Incompatible pb_core fleet ABI version");
    }
  }

  ~PbStoragePlugin() override
  {
    close_handles();
  }

  void open(
    const rosbag2_storage::StorageOptions & storage_options,
    rosbag2_storage::storage_interfaces::IOFlag io_flag =
      rosbag2_storage::storage_interfaces::IOFlag::READ_WRITE) override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    close_handles_locked();
    reset_state_locked();

    max_bagfile_size_ = storage_options.max_bagfile_size;
    max_cache_size_ = storage_options.max_cache_size;

    const char * env_key = std::getenv("PB_AUTH_KEY");
    const std::string auth_key = env_key ? std::string(env_key) : std::string();
    const uint8_t * key_ptr = auth_key.empty() ? nullptr :
      reinterpret_cast<const uint8_t *>(auth_key.data());
    const size_t key_len = auth_key.size();

    uint8_t err[512] = {0};
    if (io_flag == rosbag2_storage::storage_interfaces::IOFlag::READ_ONLY) {
      relative_path_ = storage_options.uri;
      int32_t rc = pb_pbf_open(
        reinterpret_cast<const uint8_t *>(relative_path_.data()), relative_path_.size(),
        key_ptr, key_len, 0, kDefaultMaxRamBytes, &reader_, err, sizeof(err));
      if (rc != PB_STATUS_OK) {
        throw std::runtime_error("pb_pbf_open failed: " + err_to_string(err, sizeof(err)));
      }
      window_count_ = pb_pbf_window_count(reader_);
      load_index_metadata_locked();
      is_read_ = true;
    } else {
      relative_path_ = ends_with(storage_options.uri, ".pbf") ?
        storage_options.uri : (storage_options.uri + ".pbf");

      WriterConfig cfg;
      if (!storage_options.storage_preset_profile.empty()) {
        apply_preset(storage_options.storage_preset_profile, cfg);
      } else if (const char * env_preset = std::getenv("PB_STORAGE_PRESET")) {
        if (*env_preset != '\0') {
          apply_preset(std::string(env_preset), cfg);
        }
      }
      if (!storage_options.storage_config_uri.empty()) {
        apply_config_file(storage_options.storage_config_uri, cfg);
      }

      int32_t rc = pb_pbf_writer_create(
        reinterpret_cast<const uint8_t *>(relative_path_.data()), relative_path_.size(),
        cfg.window_sec, cfg.precision_um, cfg.fast_mode, cfg.max_ram_bytes,
        key_ptr, key_len, cfg.fsync_each_window, &writer_, err, sizeof(err));
      if (rc != PB_STATUS_OK) {
        throw std::runtime_error(
          "pb_pbf_writer_create failed: " + err_to_string(err, sizeof(err)));
      }
      is_read_ = false;
    }
  }

#if PB_ROSBAG2_AT_LEAST(0, 26)
  void create_topic(
    const rosbag2_storage::TopicMetadata & topic,
    const rosbag2_storage::MessageDefinition & message_definition) override
  {
    const std::string schema_enc = message_definition.encoding.empty() ?
      std::string("ros2msg") : message_definition.encoding;
    create_topic_impl(topic, schema_enc, message_definition.encoded_message_definition);
  }
#else
  void create_topic(const rosbag2_storage::TopicMetadata & topic) override
  {
    create_topic_impl(topic, "ros2msg", "");
  }
#endif

  void remove_topic(const rosbag2_storage::TopicMetadata & topic) override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = topic_to_channel_.find(topic.name);
    if (it != topic_to_channel_.end()) {
      channel_to_topic_.erase(it->second);
      topic_to_channel_.erase(it);
    }
  }

#if PB_ROSBAG2_AT_LEAST(0, 30)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wdeprecated-declarations"
#endif
  void write(std::shared_ptr<const rosbag2_storage::SerializedBagMessage> msg) override
  {
    if (!write_impl(msg)) {
      throw std::runtime_error("PbStoragePlugin write failed");
    }
  }

  void write(
    const std::vector<std::shared_ptr<const rosbag2_storage::SerializedBagMessage>> & msgs) override
  {
    for (const auto & m : msgs) {
      write(m);
    }
  }
#if PB_ROSBAG2_AT_LEAST(0, 30)
#pragma GCC diagnostic pop
#endif

#if PB_ROSBAG2_AT_LEAST(0, 30)
  bool write_message(std::shared_ptr<const rosbag2_storage::SerializedBagMessage> msg) override
  {
    return write_impl(msg);
  }

  std::vector<size_t> write_messages(
    const rosbag2_storage::SerializedBagMessages & messages) override
  {
    std::vector<size_t> failed;
    for (size_t i = 0; i < messages.size(); ++i) {
      if (!write_impl(messages[i])) {
        failed.push_back(i);
      }
    }
    return failed;
  }
#endif

#if PB_ROSBAG2_AT_LEAST(0, 26)
  bool set_read_order(const rosbag2_storage::ReadOrder & read_order) override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!reader_) {
      throw std::runtime_error("PbStoragePlugin reader not open");
    }
    if (read_order.reverse) {
      return false;
    }
    return read_order.sort_by == rosbag2_storage::ReadOrder::ReceivedTimestamp ||
           read_order.sort_by == rosbag2_storage::ReadOrder::File;
  }

  void get_all_message_definitions(
    std::vector<rosbag2_storage::MessageDefinition> & definitions) override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    definitions = message_definitions_;
  }
#endif

  bool has_next() override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    return has_next_locked();
  }

  std::shared_ptr<rosbag2_storage::SerializedBagMessage> read_next() override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!has_next_locked()) {
      return nullptr;
    }
    return cur_msgs_[cur_msg_idx_++];
  }

  std::vector<rosbag2_storage::TopicMetadata> get_all_topics_and_types() override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    return topics_metadata_;
  }

  rosbag2_storage::BagMetadata get_metadata() override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    rosbag2_storage::BagMetadata meta{};
    meta.storage_identifier = get_storage_identifier();
    meta.relative_file_paths = {relative_path_};
    meta.bag_size = file_size_locked();
    meta.message_count = message_count_;
    if (has_timestamps_) {
      meta.starting_time = ns_to_time_point(min_ts_ns_);
      meta.duration = std::chrono::nanoseconds(
        (max_ts_ns_ >= min_ts_ns_) ? (max_ts_ns_ - min_ts_ns_) : 0);
    } else {
      meta.starting_time = ns_to_time_point(0);
      meta.duration = std::chrono::nanoseconds(0);
    }
    for (const auto & tm : topics_metadata_) {
      rosbag2_storage::TopicInformation ti{};
      ti.topic_metadata = tm;
      auto it = topic_msg_counts_.find(tm.name);
      ti.message_count = (it != topic_msg_counts_.end()) ? it->second : 0;
      meta.topics_with_message_count.push_back(std::move(ti));
    }
    return meta;
  }

  std::string get_relative_file_path() const override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    return relative_path_;
  }

  uint64_t get_bagfile_size() const override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    return file_size_locked();
  }

  std::string get_storage_identifier() const override
  {
    return "pb";
  }

  uint64_t get_minimum_split_file_size() const override
  {
    return kMinSplitFileSize;
  }

  void set_filter(const rosbag2_storage::StorageFilter & storage_filter) override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    filter_csv_.clear();
    for (size_t i = 0; i < storage_filter.topics.size(); ++i) {
      if (i > 0) {
        filter_csv_.push_back(',');
      }
      filter_csv_ += storage_filter.topics[i];
    }
    excluded_topics_.clear();
#if PB_ROSBAG2_AT_LEAST(0, 26)
    for (const auto & t : storage_filter.exclude_topics) {
      excluded_topics_.insert(t);
    }
#endif
    cur_msgs_.clear();
    cur_msg_idx_ = 0;
  }

  void reset_filter() override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    filter_csv_.clear();
    excluded_topics_.clear();
    cur_msgs_.clear();
    cur_msg_idx_ = 0;
  }

  void seek(const rcutils_time_point_value_t & timestamp) override
  {
    std::lock_guard<std::mutex> lock(mutex_);
    const uint64_t target = (timestamp > 0) ? static_cast<uint64_t>(timestamp) : 0ULL;
    seek_target_ns_ = target;
    cur_msgs_.clear();
    cur_msg_idx_ = 0;

    if (!window_bounds_.empty()) {
      auto it = std::lower_bound(
        window_bounds_.begin(), window_bounds_.end(), target,
        [](const WindowBound & wb, uint64_t ts) { return wb.end_ns < ts; });
      cur_window_ = static_cast<uint64_t>(it - window_bounds_.begin());
    } else {
      cur_window_ = 0;
    }
  }

#if PB_ROSBAG2_AT_LEAST(0, 26)
  void update_metadata(const rosbag2_storage::BagMetadata & metadata) override
  {
    (void)metadata;
  }
#endif

private:
  void create_topic_impl(
    const rosbag2_storage::TopicMetadata & topic,
    const std::string & schema_enc,
    const std::string & schema_data)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!writer_) {
      throw std::runtime_error("PbStoragePlugin writer not open");
    }
    if (topic_to_channel_.count(topic.name) != 0) {
      return;
    }
    const uint16_t schema_id = next_schema_id_++;
    const uint16_t channel_id = next_channel_id_++;
    uint8_t err[512] = {0};

    const uint8_t * sdata_ptr = schema_data.empty() ? nullptr :
      reinterpret_cast<const uint8_t *>(schema_data.data());
    int32_t rc = pb_pbf_writer_add_schema(
      writer_, schema_id,
      reinterpret_cast<const uint8_t *>(topic.type.data()), topic.type.size(),
      reinterpret_cast<const uint8_t *>(schema_enc.data()), schema_enc.size(),
      sdata_ptr, schema_data.size(), err, sizeof(err));
    if (rc != PB_STATUS_OK) {
      throw std::runtime_error(
        "pb_pbf_writer_add_schema failed: " + err_to_string(err, sizeof(err)));
    }

    rc = pb_pbf_writer_add_channel(
      writer_, channel_id, schema_id,
      reinterpret_cast<const uint8_t *>(topic.name.data()), topic.name.size(),
      reinterpret_cast<const uint8_t *>(topic.serialization_format.data()),
      topic.serialization_format.size(),
      err, sizeof(err));
    if (rc != PB_STATUS_OK) {
      throw std::runtime_error(
        "pb_pbf_writer_add_channel failed: " + err_to_string(err, sizeof(err)));
    }

    topic_to_channel_[topic.name] = channel_id;
    channel_to_topic_[channel_id] = topic.name;
    topic_seq_[channel_id] = 0;
    topic_msg_counts_[topic.name] = 0;
    topics_metadata_.push_back(topic);
  }

  bool write_impl(std::shared_ptr<const rosbag2_storage::SerializedBagMessage> msg)
  {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!writer_ || !msg) {
      throw std::runtime_error("PbStoragePlugin writer not open");
    }
    auto it = topic_to_channel_.find(msg->topic_name);
    if (it == topic_to_channel_.end()) {
      throw std::runtime_error("Unknown topic: " + msg->topic_name);
    }
    const uint16_t ch_id = it->second;

#if PB_ROSBAG2_AT_LEAST(0, 26)
    const uint64_t log_time = static_cast<uint64_t>(msg->recv_timestamp);
    const uint64_t pub_time = (msg->send_timestamp != 0) ?
      static_cast<uint64_t>(msg->send_timestamp) : log_time;
#else
    const uint64_t log_time = static_cast<uint64_t>(msg->time_stamp);
    const uint64_t pub_time = log_time;
#endif

#if PB_ROSBAG2_AT_LEAST(0, 30)
    const uint32_t seq = (msg->sequence_number != 0) ?
      msg->sequence_number : topic_seq_[ch_id]++;
#else
    const uint32_t seq = topic_seq_[ch_id]++;
#endif

    const uint8_t * data_ptr = msg->serialized_data ? msg->serialized_data->buffer : nullptr;
    const size_t data_len = msg->serialized_data ? msg->serialized_data->buffer_length : 0;

    uint8_t err[512] = {0};
    const int32_t rc = pb_pbf_writer_write_msg(
      writer_, ch_id, seq, log_time, pub_time, data_ptr, data_len, err, sizeof(err));
    if (rc != PB_STATUS_OK) {
      return false;
    }

    ++message_count_;
    ++topic_msg_counts_[msg->topic_name];
    if (!has_timestamps_) {
      min_ts_ns_ = log_time;
      max_ts_ns_ = log_time;
      has_timestamps_ = true;
    } else {
      min_ts_ns_ = std::min(min_ts_ns_, log_time);
      max_ts_ns_ = std::max(max_ts_ns_, log_time);
    }
    return true;
  }

  void load_index_metadata_locked()
  {
    uint8_t * out_ptr = nullptr;
    size_t out_len = 0;
    size_t out_cap = 0;
    uint8_t err[512] = {0};
    const int32_t rc = pb_pbf_info_json(
      reader_, &out_ptr, &out_len, &out_cap, err, sizeof(err));
    if (rc != PB_STATUS_OK) {
      throw std::runtime_error("pb_pbf_info_json failed: " + err_to_string(err, sizeof(err)));
    }
    const std::string json(reinterpret_cast<const char *>(out_ptr), out_len);
    if (out_ptr && out_cap > 0) {
      pb_free_buf(out_ptr, out_cap);
    }

    ParsedIndexInfo info = parse_index_json(json);
    message_count_ = info.total_messages;
    if (info.total_messages > 0) {
      min_ts_ns_ = info.start_ns;
      max_ts_ns_ = info.end_ns;
      has_timestamps_ = true;
    }

    std::unordered_map<uint16_t, ParsedSchema> schema_map;
    for (const auto & sc : info.schemas) {
      schema_map[sc.id] = sc;
#if PB_ROSBAG2_AT_LEAST(0, 26)
      rosbag2_storage::MessageDefinition md;
      md.topic_type = sc.name;
      md.encoding = sc.encoding;
      message_definitions_.push_back(std::move(md));
#endif
    }

    for (const auto & ts : info.topics) {
      topic_msg_counts_[ts.topic] = ts.messages;
    }

    for (const auto & ch : info.channels) {
      channel_to_topic_[ch.id] = ch.topic;
      topic_to_channel_[ch.topic] = ch.id;
      rosbag2_storage::TopicMetadata tm{};
#if PB_ROSBAG2_AT_LEAST(0, 26)
      tm.id = ch.id;
#endif
      tm.name = ch.topic;
      tm.serialization_format = ch.message_encoding;
      auto sit = schema_map.find(ch.schema_id);
      tm.type = (sit != schema_map.end()) ? sit->second.name : std::string();
      topics_metadata_.push_back(std::move(tm));
    }

    window_bounds_ = std::move(info.windows);
  }

  bool has_next_locked()
  {
    if (!reader_) {
      return false;
    }
    while (cur_msg_idx_ >= cur_msgs_.size()) {
      if (cur_window_ >= window_count_) {
        return false;
      }
      load_next_window_locked();
    }
    return true;
  }

  void load_next_window_locked()
  {
    cur_msgs_.clear();
    cur_msg_idx_ = 0;

    uint8_t * out_ptr = nullptr;
    size_t out_len = 0;
    size_t out_cap = 0;
    uint8_t err[512] = {0};
    const uint8_t * f_ptr = filter_csv_.empty() ? nullptr :
      reinterpret_cast<const uint8_t *>(filter_csv_.data());

    const int32_t rc = pb_pbf_read_window_msgs(
      reader_, cur_window_++, f_ptr, filter_csv_.size(),
      &out_ptr, &out_len, &out_cap, err, sizeof(err));
    if (rc != PB_STATUS_OK) {
      throw std::runtime_error(
        "pb_pbf_read_window_msgs failed: " + err_to_string(err, sizeof(err)));
    }
    if (!out_ptr || out_len < 4) {
      if (out_ptr && out_cap > 0) {
        pb_free_buf(out_ptr, out_cap);
      }
      return;
    }

    const uint32_t count = read_u32_le(out_ptr);
    size_t pos = 4;
    cur_msgs_.reserve(count);
    for (uint32_t i = 0; i < count && pos + 26 <= out_len; ++i) {
      const uint16_t ch_id = read_u16_le(out_ptr + pos);
      const uint32_t seq = read_u32_le(out_ptr + pos + 2);
      const uint64_t log_time = read_u64_le(out_ptr + pos + 6);
      const uint64_t pub_time = read_u64_le(out_ptr + pos + 14);
      const uint32_t dlen = read_u32_le(out_ptr + pos + 22);
      pos += 26;
      if (pos + dlen > out_len) {
        break;
      }

      auto it = channel_to_topic_.find(ch_id);
      const std::string topic_name = (it != channel_to_topic_.end()) ?
        it->second : ("ch_" + std::to_string(ch_id));

      if (log_time < seek_target_ns_ || excluded_topics_.count(topic_name) != 0) {
        pos += dlen;
        continue;
      }

      auto msg = std::make_shared<rosbag2_storage::SerializedBagMessage>();
      msg->topic_name = topic_name;
#if PB_ROSBAG2_AT_LEAST(0, 26)
      msg->recv_timestamp = static_cast<rcutils_time_point_value_t>(log_time);
      msg->send_timestamp = static_cast<rcutils_time_point_value_t>(pub_time);
#else
      (void)pub_time;
      msg->time_stamp = static_cast<rcutils_time_point_value_t>(log_time);
#endif
#if PB_ROSBAG2_AT_LEAST(0, 30)
      msg->sequence_number = seq;
#else
      (void)seq;
#endif

      auto buf = std::shared_ptr<rcutils_uint8_array_t>(
        new rcutils_uint8_array_t(),
        [](rcutils_uint8_array_t * arr) {
          delete[] arr->buffer;
          delete arr;
        });
      buf->buffer = (dlen > 0) ? new uint8_t[dlen] : nullptr;
      buf->buffer_length = dlen;
      buf->buffer_capacity = dlen;
      if (dlen > 0) {
        std::memcpy(buf->buffer, out_ptr + pos, dlen);
      }
      msg->serialized_data = std::move(buf);
      cur_msgs_.push_back(std::move(msg));
      pos += dlen;
    }

    pb_free_buf(out_ptr, out_cap);
  }

  uint64_t file_size_locked() const
  {
    std::error_code ec;
    const auto sz = std::filesystem::file_size(relative_path_, ec);
    return ec ? max_bagfile_size_ : static_cast<uint64_t>(sz);
  }

  void reset_state_locked()
  {
    relative_path_.clear();
    max_bagfile_size_ = 0;
    max_cache_size_ = 0;
    message_count_ = 0;
    min_ts_ns_ = 0;
    max_ts_ns_ = 0;
    has_timestamps_ = false;
    is_read_ = false;
    next_schema_id_ = 1;
    next_channel_id_ = 1;
    topic_to_channel_.clear();
    channel_to_topic_.clear();
    topic_seq_.clear();
    topic_msg_counts_.clear();
    topics_metadata_.clear();
#if PB_ROSBAG2_AT_LEAST(0, 26)
    message_definitions_.clear();
#endif
    window_bounds_.clear();
    window_count_ = 0;
    cur_window_ = 0;
    seek_target_ns_ = 0;
    filter_csv_.clear();
    excluded_topics_.clear();
    cur_msgs_.clear();
    cur_msg_idx_ = 0;
  }

  void close_handles()
  {
    std::lock_guard<std::mutex> lock(mutex_);
    close_handles_locked();
  }

  void close_handles_locked()
  {
    if (writer_) {
      uint8_t err[512] = {0};
      (void)pb_pbf_writer_finish(writer_, err, sizeof(err));
      writer_ = nullptr;
    }
    if (reader_) {
      pb_pbf_close(reader_);
      reader_ = nullptr;
    }
  }

  mutable std::mutex mutex_;
  std::string relative_path_;
  uint64_t max_bagfile_size_{0};
  uint64_t max_cache_size_{0};
  uint64_t message_count_{0};
  uint64_t min_ts_ns_{0};
  uint64_t max_ts_ns_{0};
  bool has_timestamps_{false};
  bool is_read_{false};

  PbPbfWriterHandle * writer_{nullptr};
  PbPbfReaderHandle * reader_{nullptr};

  uint16_t next_schema_id_{1};
  uint16_t next_channel_id_{1};
  std::unordered_map<std::string, uint16_t> topic_to_channel_;
  std::unordered_map<uint16_t, std::string> channel_to_topic_;
  std::unordered_map<uint16_t, uint32_t> topic_seq_;
  std::unordered_map<std::string, uint64_t> topic_msg_counts_;
  std::vector<rosbag2_storage::TopicMetadata> topics_metadata_;
#if PB_ROSBAG2_AT_LEAST(0, 26)
  std::vector<rosbag2_storage::MessageDefinition> message_definitions_;
#endif

  std::vector<WindowBound> window_bounds_;
  uint64_t window_count_{0};
  uint64_t cur_window_{0};
  uint64_t seek_target_ns_{0};
  std::string filter_csv_;
  std::unordered_set<std::string> excluded_topics_;
  std::vector<std::shared_ptr<rosbag2_storage::SerializedBagMessage>> cur_msgs_;
  size_t cur_msg_idx_{0};
};

}  // namespace rosbag2_storage_pb

PLUGINLIB_EXPORT_CLASS(
  rosbag2_storage_pb::PbStoragePlugin,
  rosbag2_storage::storage_interfaces::ReadWriteInterface)
