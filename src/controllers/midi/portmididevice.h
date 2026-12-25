#pragma once

#include <portmidi.h>

#ifdef _MSC_VER
#include <excpt.h>
#endif

class PortMidiDevice {
  public:
    PortMidiDevice(const PmDeviceInfo* deviceInfo,
                   int deviceIndex)
            : m_pDeviceInfo(deviceInfo),
              m_deviceIndex(deviceIndex),
              m_pStream(NULL) {
    }

    virtual ~PortMidiDevice() {
    }

    virtual const PmDeviceInfo* info() const {
        return m_pDeviceInfo;
    }

    virtual int index() const {
        return m_deviceIndex;
    }

    virtual bool isOpen() const {
        return m_pStream != NULL;
    }

    virtual PmError openInput(int32_t bufferSize) {
        return Pm_OpenInput(&m_pStream, m_deviceIndex,
                            NULL, // no drive hacks
                            bufferSize,
                            NULL,
                            NULL);
    }

    virtual PmError openOutput() {
        return Pm_OpenOutput(&m_pStream,
                             m_deviceIndex,
                             NULL, // No driver hacks
                             0, // No buffering
                             NULL, // Use PortTime for timing
                             NULL, // No time info
                             0); // No latency compensation.
    }

    virtual PmError close() {
        PmError err = Pm_Close(m_pStream);
        m_pStream = NULL;
        return err;
    }

    /// Forgets the stream without closing it. For a device that was unplugged:
    /// Windows already released it, and any further call with the old handle
    /// (closing included) crashes.
    virtual void abandon() {
        m_pStream = NULL;
    }

    /// True if Windows had already released the port when it was used: the
    /// controller was unplugged, maybe only for a moment (then its name is in
    /// the list again, but this handle stays dead)
    bool isLost() const {
        return m_lost;
    }

    virtual PmError poll() {
        return Pm_Poll(m_pStream);
    }

    virtual int read(PmEvent* buffer, int32_t length) {
#ifdef _MSC_VER
        __try {
            return Pm_Read(m_pStream, buffer, length);
        } __except (accessViolationOnly(_exception_code())) {
            m_lost = true;
            return pmHostError;
        }
#else
        return Pm_Read(m_pStream, buffer, length);
#endif
    }

    virtual PmError writeShort(int32_t message) {
#ifdef _MSC_VER
        __try {
            return Pm_WriteShort(m_pStream, 0, message);
        } __except (accessViolationOnly(_exception_code())) {
            m_lost = true;
            return pmHostError;
        }
#else
        return Pm_WriteShort(m_pStream, 0, message);
#endif
    }

    virtual PmError writeSysEx(unsigned char* message) {
#ifdef _MSC_VER
        __try {
            return Pm_WriteSysEx(m_pStream, 0, message);
        } __except (accessViolationOnly(_exception_code())) {
            m_lost = true;
            return pmHostError;
        }
#else
        return Pm_WriteSysEx(m_pStream, 0, message);
#endif
    }

  private:
#ifdef _MSC_VER
    static int accessViolationOnly(unsigned long code) {
        // EXCEPTION_ACCESS_VIOLATION, EXCEPTION_INVALID_HANDLE
        return code == 0xC0000005UL || code == 0xC0000008UL
                ? EXCEPTION_EXECUTE_HANDLER
                : EXCEPTION_CONTINUE_SEARCH;
    }
#endif

    bool m_lost{false};
    const PmDeviceInfo* m_pDeviceInfo;
    int m_deviceIndex;
    PortMidiStream* m_pStream;
};
