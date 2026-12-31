#ifndef INPUTMETHODRUNNER_H
#define INPUTMETHODRUNNER_H

#include <CZ/Core/CZEventSource.h>
#include <CZ/Core/CZFileMonitor.h>
#include <CZ/Core/CZTimer.h>
#include <memory>
#include <string>
#include <sys/types.h>

/**
 * @brief Runs the input method chosen in System Settings (Keyboard), e.g. IBus, while it's the chosen one.
 *
 * As saved in CZ::CZConfigInputMethod, which is watched. What `custom` runs must use the
 * input-method-unstable-v2 protocol.
 *
 * It's started again if it ends by itself, unless it keeps doing it.
 */
class InputMethodRunner
{
public:
    InputMethodRunner() noexcept;
    ~InputMethodRunner() noexcept;

private:
    void load() noexcept;
    void sync() noexcept;
    void start() noexcept;
    void stop() noexcept;
    void ended() noexcept;

    std::string m_wanted;  // Shell commands, empty for none
    std::string m_running;
    pid_t m_pid { 0 };     // Also its process group
    int m_failures { 0 };  // One after another
    CZ::UInt32 m_startMs { 0 };
    std::shared_ptr<CZ::CZEventSource> m_exit;
    CZ::CZFileMonitor m_watch;
    CZ::CZTimer m_restart, m_kill;
};

#endif // INPUTMETHODRUNNER_H
