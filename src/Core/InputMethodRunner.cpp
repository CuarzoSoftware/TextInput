#include <Core/InputMethodRunner.h>
#include <Core/Log.h>
#include <CZ/Core/CZTime.h>
#include <cerrno>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <sys/epoll.h>
#include <sys/inotify.h>
#include <sys/prctl.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

using namespace CZ;
namespace fs = std::filesystem;

static constexpr UInt32 KillMs { 2000 };     // Asked to end, then killed
static constexpr UInt32 RestartMs { 1000 };
static constexpr UInt32 HealthyMs { 30000 }; // Ending after this isn't one more failure in a row
static constexpr int MaxFailures { 5 };

static fs::path ConfigDir() noexcept
{
    if (const char *config { getenv("XDG_CONFIG_HOME") }; config && config[0] == '/')
        return fs::path(config) / "cz-text-input";

    if (const char *home { getenv("HOME") })
        return fs::path(home) / ".config" / "cz-text-input";

    return {};
}

static std::string Trim(const std::string &str) noexcept
{
    const auto b { str.find_first_not_of(" \t\r\n") };
    return b == std::string::npos ? std::string() : str.substr(b, str.find_last_not_of(" \t\r\n") - b + 1);
}

// Its panel is the one that talks to the compositor, and runs the daemon
static std::string IBusCommand() noexcept
{
    for (const char *panel : { "/usr/libexec/ibus-ui-gtk3", "/usr/lib/ibus/ibus-ui-gtk3", "/usr/lib/ibus-ui-gtk3" })
        if (access(panel, X_OK) == 0)
            return std::string("exec ") + panel + " --enable-wayland-im --exec-daemon --daemon-args '--panel disable'";

    return {};
}

InputMethodRunner::InputMethodRunner() noexcept
{
    m_restart.setCallback([this](CZTimer*){ sync(); });
    m_kill.setCallback([this](CZTimer*){
        if (m_pid > 0)
            kill(-m_pid, SIGKILL);
    });

    load();

    // The file is renamed into place (see System Settings): the directory is watched
    const auto dir { ConfigDir() };
    std::error_code ec;
    fs::create_directories(dir, ec);
    const int fd { inotify_init1(IN_NONBLOCK | IN_CLOEXEC) };

    if (fd < 0 || inotify_add_watch(fd, dir.c_str(), IN_CLOSE_WRITE | IN_MOVED_TO | IN_DELETE) < 0)
    {
        if (fd >= 0)
            close(fd);

        Log(CZWarning, CZLN, "Can't watch {}: settings apply on restart only", dir.string());
        return;
    }

    m_watch = CZEventSource::Make(fd, EPOLLIN, CZOwn::Own, [this](int fd, UInt32, CZEventSource *){
        alignas(inotify_event) char buf[4096];
        bool changed { false };

        for (ssize_t n; (n = read(fd, buf, sizeof(buf))) > 0;)
            for (char *p { buf }; p < buf + n;)
            {
                const auto *ev { reinterpret_cast<const inotify_event*>(p) };
                changed |= ev->len > 0 && strcmp(ev->name, "settings.conf") == 0;
                p += sizeof(inotify_event) + ev->len;
            }

        if (changed)
            load();
    });
}

InputMethodRunner::~InputMethodRunner() noexcept
{
    if (m_pid > 0)
        kill(-m_pid, SIGTERM);
}

void InputMethodRunner::load() noexcept
{
    std::ifstream file { ConfigDir() / "settings.conf" };
    std::string line, method, command;

    while (std::getline(file, line))
    {
        const auto eq { line.find('=') };

        if (line.empty() || line[0] == '#' || line[0] == '[' || eq == std::string::npos)
            continue;

        const std::string key { Trim(line.substr(0, eq)) }, value { Trim(line.substr(eq + 1)) };

        if (key == "InputMethod")
            method = value;
        else if (key == "Command")
            command = value;
    }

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
