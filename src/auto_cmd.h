#pragma once

#include <cstdint>
#include <fstream>
#include <memory>
#include <string.h>
#include <string>
#include <vector>

#include "jiblink.h"

extern "C" uint64_t get_millis();
void auto_cmd_put_char(char c);

struct command_val_t {
  virtual ~command_val_t() = default;
};

struct wait_cmd_t : command_val_t {
  wait_cmd_t(uint32_t wait_msec) : wait_msec{wait_msec} {}
  uint32_t wait_msec;
};

struct enter_cmd_t : command_val_t {
  enter_cmd_t(const std::string &msg) : msg{msg} {}
  std::string msg;
};

struct auto_cmd_state_t {
  std::vector<std::unique_ptr<command_val_t>> commands;
  size_t command_pos;
  uint64_t next_millis;

  auto_cmd_state_t(std::vector<std::unique_ptr<command_val_t>> &&vals)
      : commands{std::move(vals)}, command_pos(0), next_millis(get_millis()) {}

  static std::vector<std::unique_ptr<command_val_t>>
  read_input_commands(const std::string &test_path) {
    std::ifstream in_file(test_path);
    std::vector<std::unique_ptr<command_val_t>> output_vals{};
    std::string line;
    while (getline(in_file, line)) {
      if (line.size() == 0) {
        continue;
      }

      auto c1 = line[0];

      if (c1 == 'C') {
        output_vals.push_back(std::make_unique<enter_cmd_t>(line.substr(1)));
      } else if (c1 == 'W') {
        output_vals.push_back(
            std::make_unique<wait_cmd_t>(std::stoi(line.substr(1))));
      } else {
        throw std::runtime_error("unknown starting sequency provided!");
      }
    }
    return output_vals;
  }

  void update(Computer *cpu) {
    if (command_pos < commands.size() && next_millis < get_millis()) {
      const command_val_t *current = commands[command_pos].get();
      if (auto wait_cmd = dynamic_cast<const wait_cmd_t *>(current); wait_cmd) {
        next_millis += wait_cmd->wait_msec;
      } else if (auto msg_cmd = dynamic_cast<const enter_cmd_t *>(current);
                 msg_cmd) {
        for (const auto ch : msg_cmd->msg) {
          uint8_t inval{};
          static_assert(sizeof(ch) == sizeof(inval), "mismatch in data sizes");
          memcpy(&inval, &ch, sizeof(inval));
          if (jib_serial_put(cpu, inval) != 0) {
            throw std::runtime_error("error putting character");
          }
          auto_cmd_put_char(ch);
        }

        if (jib_serial_put(cpu, static_cast<uint8_t>('\n')) != 0) {
          throw std::runtime_error("error putting character");
        }
        auto_cmd_put_char('\n');
      }
      command_pos += 1;
    }
  }

  uint32_t total_time() const {
      uint32_t total = 0;
      for (const auto &c : commands) {
        if (auto time_cmd = dynamic_cast<const wait_cmd_t *>(c.get()); time_cmd) {
          total += time_cmd->wait_msec;
        }
      }
      return total;
  }
};
