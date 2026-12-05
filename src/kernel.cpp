#include "kernel.h"

static const char FromKernel[] = "kernel";

CKernel::CKernel(void)
    : m_Screen(m_Options.GetWidth(), m_Options.GetHeight()),
      m_Timer(&m_Interrupt), m_Logger(m_Options.GetLogLevel(), &m_Timer) {
  m_ActLED.Blink(5);
  m_cpu = jib_new();
}

CKernel::~CKernel(void) {
    if (m_cpu != nullptr) {
        jib_destroy(m_cpu);
    }
}

boolean CKernel::Initialize(void) {
  boolean bOK = TRUE;

  if (bOK) {
    bOK = m_Screen.Initialize();
  }

  if (bOK) {
    bOK = m_Serial.Initialize(115200);
  }

  if (bOK) {
    CDevice *pTarget =
        m_DeviceNameService.GetDevice(m_Options.GetLogDevice(), FALSE);
    if (pTarget == 0) {
      pTarget = &m_Screen;
    }

    bOK = m_Logger.Initialize(pTarget);
  }

  if (bOK) {
    bOK = m_Interrupt.Initialize();
  }

  if (bOK) {
    bOK = m_Timer.Initialize();
  }

  return bOK;
}

TShutdownMode CKernel::Run(void) {
  m_Logger.Write(FromKernel, LogNotice,
                 "An exception will occur after 15 seconds from now");

  m_Timer.StartKernelTimer(15 * HZ, TimerHandler);

  unsigned nTime = m_Timer.GetTime();
  while (1) {
    while (nTime == m_Timer.GetTime()) {
      // just wait a second
    }

    nTime = m_Timer.GetTime();

    m_Logger.Write(FromKernel, LogNotice, "Time is %u", nTime);
  }

  return ShutdownHalt;
}

void CKernel::TimerHandler(TKernelTimerHandle hTimer, void *pParam,
                           void *pContext) {
  void (*pInvalid)(void) = (void (*)(void))0x500000;

  (*pInvalid)();
}
