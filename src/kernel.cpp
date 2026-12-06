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
#include "jibcomputer.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include <dirent.h>
#include <string.h>

#include <circle/timer.h>


CKernel::CKernel(void) : CStdlibAppStdio("jib") {
  mActLED.Blink(5); // show we are alive
}

extern "C" void write_to_log(const char *msg) { printf("%s\n", msg); }

std::vector<uint8_t> CKernel::read_file(const std::string &name) {
  FILE *fp = fopen(name.c_str(), "r");
  if (fp != nullptr) {
    // Attempt to find the file size
    if (0 != fseek(fp, 0, SEEK_END)) {
      mLogger.Write(GetKernelName(), LogPanic, "Cannot seek to end");
    }

    fpos_t pos;
    if (0 != fgetpos(fp, &pos)) {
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

uint64_t circle_get_micros() {
    return CTimer::GetClockTicks64();
}

CStdlibApp::TShutdownMode CKernel::Run(void) {
  auto os_data = read_file("cbos/cbos.img");
  auto bootloader_data = read_file("cbos/bootloader.bin");

  cpu = jib_new(os_data.data(), os_data.size(), bootloader_data.data(),
                bootloader_data.size());
  if (cpu == nullptr) {
    mLogger.Write(GetKernelName(), LogPanic, "Unable to initialize cpu");
  }

  mLogger.Write(GetKernelName(), LogNotice, "Jib CPU Initialized");

  while (true) {
    auto res = jib_step(cpu);
    if (res != 0) {
      mLogger.Write(GetKernelName(), LogPanic, "CPU error");
    }

    uint8_t val;
    char c;
    static_assert(sizeof(c) == sizeof(val), "mismatch in data sizes");
    for (int i = 0; i < 1000 && jib_serial_get(cpu, &val) > 0; ++i) {
      memcpy(&c, &val, sizeof(c));
      putchar(c);
    }
  }

  if (cpu != nullptr) {
    jib_destroy(cpu);
    cpu = nullptr;
  }

  return ShutdownHalt;
}
