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

#include <errno.h>
#include <iostream>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <array>
#include <dirent.h>
#include <string.h>

#include <circle/timer.h>

CKernel::CKernel(void)
    : CStdlibAppStdio("jib"), m_USBHCI(&mInterrupt, &mTimer) {
  mActLED.Blink(5); // show we are alive
}

extern "C" void write_to_log(const char *msg) { printf("%s\n", msg); }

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

uint64_t circle_get_micros() { return CTimer::GetClockTicks64(); }

static CKernel *s_kernel{};
void CKernel::KeyPressedHandler(const char *pString) {
  if (!s_kernel) {
    return;
  }

  while (*pString) {
    uint8_t var;
    memcpy(&var, pString, sizeof(var));
    if (0 != jib_serial_put(s_kernel->cpu, var)) {
      s_kernel->mLogger.Write(s_kernel->GetKernelName(), LogError,
                              "Unable add character");
    } else {
      putchar(*pString);
      fflush(stdin);
    }
    ++pString;
  }
}

CStdlibApp::TShutdownMode CKernel::Run(void) {
  auto os_data = read_file("cbos/cbos.img");
  auto bootloader_data = read_file("cbos/bootloader.bin");
  s_kernel = this;

  cpu = jib_new(os_data.data(), os_data.size(), bootloader_data.data(),
                bootloader_data.size());
  if (cpu == nullptr) {
    mLogger.Write(GetKernelName(), LogPanic, "Unable to initialize cpu");
  }

  mLogger.Write(GetKernelName(), LogNotice, "Jib CPU Initialized");

  /*
CUSBKeyboardDevice *pKeyboard =
  (CUSBKeyboardDevice *)mDeviceNameService.GetDevice("ukbd1", FALSE);
if (pKeyboard != nullptr) {
pKeyboard->RegisterKeyPressedHandler(KeyPressedHandler);
} else {
mLogger.Write(GetKernelName(), LogWarning, "No keyboard found");
}
*/

  mScreen.Initialize();
  std::array<uint8_t, 256> input_buffer{};

  while (true) {
    mConsole.UpdatePlugAndPlay();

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

    bool any_written = false;
    uint8_t val;
    char c;
    static_assert(sizeof(c) == sizeof(val), "mismatch in data sizes");
    for (int i = 0; i < 1000 && jib_serial_get(cpu, &val) > 0; ++i) {
      memcpy(&c, &val, sizeof(c));
      mConsole.Write(&c, 1);
      any_written = true;
    }

    if (any_written) {
      //fflush(stdout);
    }
  }

  if (cpu != nullptr) {
    jib_destroy(cpu);
    cpu = nullptr;
  }

  s_kernel = nullptr;

  return ShutdownHalt;
}
