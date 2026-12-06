#include <chrono>
#include <cstdint>
#include <iostream>
#include <ostream>
#include <poll.h>
#include <stdexcept>
#include <stdio.h>
#include <string.h>
#include <string>
#include <sys/poll.h>
#include <sys/select.h>
#include <unistd.h>
#include <vector>

#include "jiblink.h"

#define USE_AUTO_CMD

#ifdef USE_AUTO_CMD
#include "../src/auto_cmd.h"

void auto_cmd_put_char(char c) { std::cout << c; }
#endif

extern "C" void write_to_log(const char *msg) { std::cerr << msg << '\n'; }

extern "C" void clear_screen() { system("clear"); }

static const auto INIT_TIME = std::chrono::system_clock::now();

extern "C" uint64_t get_micros() {
  return std::chrono::duration_cast<std::chrono::microseconds>(
             std::chrono::system_clock::now() - INIT_TIME)
      .count();
}

extern "C" uint64_t get_millis() { return get_micros() / 1000; }

extern "C" ComputerTimestamp get_timestamp() {
  std::time_t t1 = std::time(nullptr);
  auto result = gmtime(&t1);

  ComputerTimestamp ts{};
  ts.year = result->tm_year + 1900;
  ts.month = result->tm_mon + 1;
  ts.day0 = result->tm_mday;
  ts.hour = result->tm_hour;
  ts.minute = result->tm_min;
  ts.second = result->tm_sec;
  ts.timestamp_millis = 0;

  return ts;
}

static std::vector<uint8_t> read_file(const std::string &name) {
  FILE *fp = fopen(name.c_str(), "rb");
  if (fp != nullptr) {
    // Attempt to find the file size
    if (0 != fseek(fp, 0, SEEK_END)) {
      fclose(fp);
      throw std::runtime_error("unable to get seek in file");
    }

    auto pos = ftell(fp);
    if (pos < 0) {
      fclose(fp);
      throw std::runtime_error("Unable to get file size");
    }

    if (0 != fseek(fp, 0, SEEK_SET)) {
      fclose(fp);
      throw std::runtime_error("Cannot seek to beginning");
    }

    std::vector<uint8_t> data_vals(pos);
    auto res = fread(data_vals.data(), 1, pos, fp);
    if (static_cast<int>(res) != pos) {
      fclose(fp);
      throw std::runtime_error("Unable to read full file data");
    }

    if (0 != fclose(fp)) {
      fclose(fp);
      throw std::runtime_error("Cannot close file");
    }

    std::cout << "Loaded " << name << " with size " << data_vals.size() << '\n';

    return data_vals;
  } else {
    throw std::runtime_error("Cannot open file");
  }
}

bool is_input_available() {
  struct pollfd fds{};
  fds.fd = STDIN_FILENO;
  fds.events = POLLIN;

  return poll(&fds, 1, 0) > 0;
}

int main() {
  auto hd_img = read_file("cbos.img");
  auto bootloader = read_file("bootloader.bin");

  auto c = jib_new(hd_img.data(), hd_img.size(), bootloader.data(),
                   bootloader.size());
  if (c == nullptr) {
    throw std::runtime_error("unable to build computer img");
  }

  std::cout << "Initial Position: 0x" << std::hex << jib_current_pos(c) << '\n';
  uint32_t last_pos = jib_current_pos(c);

#ifdef USE_AUTO_CMD
  auto auto_state =
      auto_cmd_state_t(auto_cmd_state_t::read_input_commands("jib_cmds.txt"));

  std::cout << "Read " << std::dec << auto_state.commands.size()
            << " commands over " << static_cast<int>(auto_state.total_time()) << " msec\n";
#endif

  for (int i = 0; true; ++i) {
#ifdef USE_AUTO_CMD
    auto_state.update(c);
#endif

    while (is_input_available()) {
      std::string str;
      std::getline(std::cin, str);

      for (const auto ch : str) {
        uint8_t inval{};
        memcpy(&inval, &ch, sizeof(inval));
        if (jib_serial_put(c, inval) != 0) {
          throw std::runtime_error("error putting character");
        }
      }

      if (jib_serial_put(c, static_cast<uint8_t>('\n')) != 0) {
        throw std::runtime_error("error putting character");
      }
    }

    if (0 != jib_step(c)) {
      throw std::runtime_error("Error stepping CPU");
    }

    const auto current_pos = jib_current_pos(c);

    // std::cout << "CPU[" << i << "] = 0x" << std::hex << current_pos << '\n';

    bool any_written = false;
    uint8_t raw_char;
    for (int j = 0; j < 100 && jib_serial_get(c, &raw_char) > 0; ++j) {
      char cval;
      memcpy(&cval, &raw_char, sizeof(cval));
      static_assert(sizeof(cval) == sizeof(raw_char),
                    "invalid sizing provided");
      std::cout << cval;
      any_written = true;
    }
    if (any_written) {
      std::cout << std::flush;
    }
  }

  return 0;
}
