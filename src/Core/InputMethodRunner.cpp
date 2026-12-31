#include <Core/InputMethodRunner.h>
#include <Core/Log.h>
#include <CZ/Settings/CZConfigInputMethod.h>
#include <CZ/Core/CZTime.h>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <sys/epoll.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace CZ;

static constexpr UInt32 KillMs { 2000 };     // Asked to end, then killed
static constexpr UInt32 RestartMs { 1000 };
static constexpr UInt32 HealthyMs { 30000 }; // Ending after this isn't one more failure in a row
static constexpr int MaxFailures { 5 };

// Its panel is the one that talks to the compositor, and runs the daemon
static std::string IBusCommand() noexcept
{
    for (const char *panel : { "/usr/libexec/ibus-ui-gtk3", "/usr/lib/ibus/ibus-ui-gtk3", "/usr/lib/ibus-ui-gtk3" })
        if (access(panel, X_OK) == 0)
            return std::string("exec ") + panel + " --enable-wayland-im --exec-daemon --daemon-args '--panel disable'";

    return {};
}

InputMethodRunner::InputMethodRunner() noexcept :
    m_watch(CZConfigInputMethod::FilePath(), [this](CZFileMonitor*){ load(); }, 50)
{
    m_restart.setCallback([this](CZTimer*){ sync(); });
    m_kill.setCallback([this](CZTimer*){
        if (m_pid > 0)
            kill(-m_pid, SIGKILL);
    });

    load();
}

InputMethodRunner::~InputMethodRunner() noexcept
{
    if (m_pid > 0)
        kill(-m_pid, SIGTERM);
}

void InputMethodRunner::load() noexcept
{
    const auto [method, command] { CZConfigInputMethod::Load() };
    std::string wanted;

    if (method == "ibus")
        wanted = IBusCommand();
    else if (method == "fcitx5")
        wanted = "exec fcitx5 --replace";
    else if (method == "custom")
        wanted = command;

    if (wanted.empty() && !method.empty())
        Log(CZWarning, CZLN, "The input method \"{}\" can't be run", method);

    // Chosen again: given another chance
    if (wanted != m_wanted)
        m_failures = 0;

    m_wanted = wanted;
    sync();
}

void InputMethodRunner::sync() noexcept
{
    if (m_pid > 0)
    {
        // The new one is started once it ends
        if (m_running != m_wanted)
            stop();
    }
    else if (!m_wanted.empty() && m_failures < MaxFailures)
        start();
}

void InputMethodRunner::start() noexcept
{
    m_restart.stop();
    const pid_t parent { getpid() };
    const pid_t pid { fork() };

    if (pid < 0)
    {
        Log(CZError, CZLN, "Can't run the input method: {}", strerror(errno));
        return;
    }

    if (pid == 0)
    {
        // It ends with this process, even if it crashes
        setpgid(0, 0);
        prctl(PR_SET_PDEATHSIG, SIGTERM);

        if (getppid() != parent)
            _exit(1);

        sigset_t none;
        sigemptyset(&none);
        sigprocmask(SIG_SETMASK, &none, nullptr);

        // They'd use its own modules instead of the compositor
        unsetenv("GTK_IM_MODULE");
        unsetenv("QT_IM_MODULE");
        execl("/bin/sh", "sh", "-c", m_wanted.c_str(), nullptr);
        _exit(127);
    }

    setpgid(pid, pid); // Whichever comes first
    m_pid = pid;
    m_running = m_wanted;
    m_startMs = CZTime::Ms();
    const int fd { int(syscall(SYS_pidfd_open, pid, 0)) };

    if (fd < 0)
    {
        Log(CZError, CZLN, "Can't watch the input method: {}", strerror(errno));
        return;
    }

    fcntl(fd, F_SETFD, FD_CLOEXEC);
    m_exit = CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [this](int, UInt32, CZEventSource *){ ended(); });
}

void InputMethodRunner::stop() noexcept
{
    if (m_kill.running())
        return;

    kill(-m_pid, SIGTERM);
    m_kill.start(KillMs);
}

void InputMethodRunner::ended() noexcept
{
    const auto source { m_exit }; // Alive until this returns
    m_exit.reset();
    m_kill.stop();
    waitpid(m_pid, nullptr, 0);
    kill(-m_pid, SIGTERM); // What it left running
    m_pid = 0;

    if (m_running != m_wanted)
        return sync();

    // By itself
    m_failures = CZTime::Ms() - m_startMs > HealthyMs ? 1 : m_failures + 1;

    if (m_failures < MaxFailures)
        m_restart.start(RestartMs);
    else
        Log(CZError, CZLN, "The input method keeps ending: not started again until it's chosen again");
}
