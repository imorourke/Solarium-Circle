//
// kernel.cpp
//
// This program is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
//
// This program is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
//
// You should have received a copy of the GNU General Public License
// along with this program.  If not, see <http://www.gnu.org/licenses/>.
//
#include "kernel.h"
#include "jiblink.h"

#include <array>
#include <dirent.h>
#include <errno.h>
#include <fstream>
#include <iostream>
#include <math.h>
#include <memory>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>

#include <circle/timer.h>

#define USE_AUTO_CMD

#ifdef USE_AUTO_CMD
#include "auto_cmd.h"
#endif

CKernel::CKernel() : CStdlibAppStdio("jib") { mActLED.Blink(5); }

static CKernel *s_kernel{};

#ifdef USE_AUTO_CMD
void auto_cmd_put_char(char c) {
  if (s_kernel)
    s_kernel->WriteChar(c);
}
#endif

extern "C" uint64_t get_micros() { return CTimer::GetClockTicks64(); }

extern "C" uint64_t get_millis() { return get_micros() / 1000; }

extern "C" ComputerTimestamp get_timestamp() {
  if (s_kernel) {
    auto val = s_kernel->GetTime();

    ComputerTimestamp ts{};
    ts.year = val.GetYear();
    ts.month = val.GetMonth();
    ts.day0 = val.GetMonthDay();
    ts.hour = val.GetHours();
    ts.minute = val.GetMinutes();
    ts.second = val.GetSeconds();
    ts.timestamp_millis = get_millis() % 1000;

    return ts;
  } else {
    return {};
  }
}

extern "C" void write_to_log(const char *msg) { printf("%s\n", msg); }

extern "C" void clear_screen() { s_kernel->ClearScreen(); }

std::vector<uint8_t> CKernel::read_file(const std::string &name) {
  FILE *fp = fopen(name.c_str(), "rb");
  if (fp != nullptr) {
    // Attempt to find the file size
    if (0 != fseek(fp, 0, SEEK_END)) {
      mLogger.Write(GetKernelName(), LogPanic, "Cannot seek to end");
    }

    auto pos = ftell(fp);
    if (pos < 0) {
      mLogger.Write(GetKernelName(), LogPanic, "Unable to get file size");
    }

    if (0 != fseek(fp, 0, SEEK_SET)) {
      mLogger.Write(GetKernelName(), LogPanic, "Cannot seek to beginning");
    }

    std::vector<uint8_t> data_vals(pos);
    auto res = fread(data_vals.data(), 1, pos, fp);
    if (static_cast<int>(res) != pos) {
      mLogger.Write(GetKernelName(), LogPanic, "Unable to read full file data");
    }

    if (0 != fclose(fp)) {
      mLogger.Write(GetKernelName(), LogPanic, "Cannot close file");
    }

    return data_vals;
  } else {
    mLogger.Write(GetKernelName(), LogPanic, "Cannot open file");
    return {};
  }
}

void CKernel::ClearScreen() {
  const static std::string clear_cmd = "\x1b[H\x1b[J";
  mScreen.Write(clear_cmd.c_str(), clear_cmd.size());
}

CTime CKernel::GetTime() {
  CTime time;
  time.Set(mTimer.GetTime());
  return time;
}

void CKernel::WriteChar(char c) { mConsole.Write(&c, 1); }

CStdlibApp::TShutdownMode CKernel::Run() {
  auto os_data = read_file("cbos/cbos.img");
  auto bootloader_data = read_file("cbos/bootloader.bin");
  s_kernel = this;

  cpu = jib_new(os_data.data(), os_data.size(), bootloader_data.data(),
                bootloader_data.size());
  if (cpu == nullptr) {
    mLogger.Write(GetKernelName(), LogPanic, "Unable to initialize cpu");
  }

  mLogger.Write(GetKernelName(), LogNotice, "Jib CPU Initialized");

  ClearScreen();

  int ppincr = 0;
  std::array<uint8_t, 256> input_buffer{};

#ifdef USE_AUTO_CMD
  auto auto_state =
      auto_cmd_state_t(auto_cmd_state_t::read_input_commands("jib_cmds.txt"));
#endif

  while (true) {
    ppincr += 1;
    if (ppincr >= 200) {
      mConsole.UpdatePlugAndPlay();
      ppincr = 0;
    }

#ifdef USE_AUTO_CMD
    auto_state.update(cpu);
#endif

    int num_in = mConsole.Read(input_buffer.data(), input_buffer.size());
    if (num_in > 0) {
      for (int i = 0; i < num_in; ++i) {
        jib_serial_put(cpu, input_buffer[i]);
      }
    }

    const auto res = jib_step_many(cpu, 1024);
    if (res != 0) {
      mLogger.Write(GetKernelName(), LogPanic, "CPU error");
    }

    uint8_t val;
    static_assert(sizeof(char) == sizeof(val), "mismatch in data sizes");
    for (int i = 0; i < 1000 && jib_serial_get(cpu, &val) > 0; ++i) {
      char c;
      memcpy(&c, &val, sizeof(val));
      WriteChar(c);
    }
  }

  if (cpu != nullptr) {
    jib_destroy(cpu);
    cpu = nullptr;
  }

  s_kernel = nullptr;
  return ShutdownHalt;
}
