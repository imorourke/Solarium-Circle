#include <chrono>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

#include "jiblink.h"

extern "C" void write_to_log(const char *msg) { std::cerr << msg << '\n'; }

extern "C" uint64_t circle_get_micros() {
  static const auto init = std::chrono::system_clock::now();
  auto current = std::chrono::system_clock::now();
  return std::chrono::duration_cast<std::chrono::microseconds>(init - current)
      .count();
}

static std::vector<uint8_t> read_file(const std::string &name) {
  FILE *fp = fopen(name.c_str(), "rb");
  if (fp != nullptr) {
    // Attempt to find the file size
    if (0 != fseek(fp, 0, SEEK_END)) {
      throw std::runtime_error("unable to get seek in file");
    }

    auto pos = ftell(fp);
    if (pos < 0) {
      throw std::runtime_error("Unable to get file size");
    }

    if (0 != fseek(fp, 0, SEEK_SET)) {
      throw std::runtime_error("Cannot seek to beginning");
    }

    std::vector<uint8_t> data_vals(pos);
    auto res = fread(data_vals.data(), 1, pos, fp);
    if (static_cast<int>(res) != pos) {
      throw std::runtime_error("Unable to read full file data");
    }

    if (0 != fclose(fp)) {
      throw std::runtime_error("Cannot close file");
    }

    return data_vals;
  } else {
    throw std::runtime_error("Cannot open file");
  }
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

  for (int i = 0; i < 10000; ++i) {
    if (0 != jib_step(c)) {
      throw std::runtime_error("Error stepping CPU");
    }

    const auto current_pos = jib_current_pos(c);

    std::cout << "CPU[" << i << "] = 0x" << std::hex << current_pos << '\n';

    if (last_pos == current_pos) {
      throw std::runtime_error("duplicate position detected!!!");
    }
    last_pos = current_pos;

    uint8_t raw_char;
    for (int j = 0; j < 100 && jib_serial_get(c, &raw_char) > 0; ++j) {
      char cval;
      memcpy(&cval, &raw_char, sizeof(cval));
      static_assert(sizeof(cval) == sizeof(raw_char),
                    "invalid sizing provided");
      std::cout << cval;
    }
  }

  return 0;
}
