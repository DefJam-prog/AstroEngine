#include "PosixSandboxCapability.hpp"

#include <algorithm>
#include <cerrno>
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fcntl.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <netinet/in.h>
#include <string_view>
#include <string>
#include <system_error>
#include <utility>
#include <vector>
#include <sys/prctl.h>
#include <sys/resource.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>

#if __has_include(<linux/audit.h>) && __has_include(<linux/filter.h>) \
    && __has_include(<linux/landlock.h>) && __has_include(<linux/seccomp.h>)
#include <linux/audit.h>
#include <linux/filter.h>
#include <linux/landlock.h>
#include <linux/seccomp.h>
#define ASTRO_HAS_LINUX_SANDBOX_TEST_HEADERS 1
#else
#define ASTRO_HAS_LINUX_SANDBOX_TEST_HEADERS 0
#endif

#define CHECK(condition) do { if (!(condition)) { \
    std::cerr << "CHECK failed at line " << __LINE__ << ": " #condition << '\n'; return 1; \
} } while (false)

namespace
{
struct ChildReport final
{
    int setupError{};
    int allowedRead{};
    int deniedOutsideRead{};
    int deniedProjectWrite{};
    int deniedAllowedWrite{};
    int deniedSocket{};
    int deniedTruncate{};
    int deniedCreateFile{};
    int deniedCreateDirectory{};
    int deniedUnlinkProject{};
    int deniedUnlinkAllowed{};
    int deniedRename{};
    int deniedSymlink{};
    int inheritedSentinelClosed{};
    int deniedSocketPair{};
    int deniedConnect{};
    int deniedSendTo{};
    int deniedIoUringSetup{1};
    int fileDescriptorBudgetEnforced{};
};

bool writeAll(const int descriptor, const void* const data, const std::size_t size)
{
    const auto* bytes = static_cast<const std::byte*>(data);
    std::size_t written = 0;
    while (written < size)
    {
        const auto count = ::write(descriptor, bytes + written, size - written);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return false;
        written += static_cast<std::size_t>(count);
    }
    return true;
}

bool readAll(const int descriptor, void* const data, const std::size_t size)
{
    auto* bytes = static_cast<std::byte*>(data);
    std::size_t total = 0;
    while (total < size)
    {
        const auto count = ::read(descriptor, bytes + total, size - total);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) return false;
        total += static_cast<std::size_t>(count);
    }
    return true;
}

#if ASTRO_HAS_LINUX_SANDBOX_TEST_HEADERS && defined(__NR_landlock_create_ruleset) \
    && defined(__NR_landlock_add_rule) && defined(__NR_landlock_restrict_self) \
    && defined(LANDLOCK_ACCESS_FS_TRUNCATE) && defined(SECCOMP_SET_MODE_FILTER) \
    && defined(SECCOMP_RET_KILL_PROCESS) && defined(__NR_seccomp)
std::uint64_t handledFilesystemAccess(const std::uint32_t abi)
{
    std::uint64_t rights = LANDLOCK_ACCESS_FS_EXECUTE | LANDLOCK_ACCESS_FS_WRITE_FILE
        | LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR
        | LANDLOCK_ACCESS_FS_REMOVE_DIR | LANDLOCK_ACCESS_FS_REMOVE_FILE
        | LANDLOCK_ACCESS_FS_MAKE_CHAR | LANDLOCK_ACCESS_FS_MAKE_DIR
        | LANDLOCK_ACCESS_FS_MAKE_REG | LANDLOCK_ACCESS_FS_MAKE_SOCK
        | LANDLOCK_ACCESS_FS_MAKE_FIFO | LANDLOCK_ACCESS_FS_MAKE_BLOCK
        | LANDLOCK_ACCESS_FS_MAKE_SYM | LANDLOCK_ACCESS_FS_TRUNCATE;
#if defined(LANDLOCK_ACCESS_FS_REFER)
    if (abi >= 2) rights |= LANDLOCK_ACCESS_FS_REFER;
#endif
#if defined(LANDLOCK_ACCESS_FS_IOCTL_DEV)
    if (abi >= 5) rights |= LANDLOCK_ACCESS_FS_IOCTL_DEV;
#endif
    return rights;
}

int installNetworkDenyFilter()
{
#if defined(__x86_64__)
    constexpr std::uint32_t expectedArchitecture = AUDIT_ARCH_X86_64;
#elif defined(__aarch64__)
    constexpr std::uint32_t expectedArchitecture = AUDIT_ARCH_AARCH64;
#else
    return -1;
#endif

    std::vector<sock_filter> instructions;
    instructions.reserve(32);
    instructions.push_back(BPF_STMT(BPF_LD | BPF_W | BPF_ABS,
        static_cast<std::uint32_t>(offsetof(seccomp_data, arch))));
    instructions.push_back(BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, expectedArchitecture, 1, 0));
    instructions.push_back(BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_KILL_PROCESS));
    instructions.push_back(BPF_STMT(BPF_LD | BPF_W | BPF_ABS,
        static_cast<std::uint32_t>(offsetof(seccomp_data, nr))));

    const auto deny = [&instructions](const int syscallNumber)
    {
        instructions.push_back(BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K,
            static_cast<std::uint32_t>(syscallNumber), 0, 1));
        instructions.push_back(BPF_STMT(BPF_RET | BPF_K,
            SECCOMP_RET_ERRNO | static_cast<std::uint32_t>(EPERM)));
    };
#ifdef __NR_socket
    deny(__NR_socket);
#endif
#ifdef __NR_socketpair
    deny(__NR_socketpair);
#endif
#ifdef __NR_connect
    deny(__NR_connect);
#endif
#ifdef __NR_bind
    deny(__NR_bind);
#endif
#ifdef __NR_listen
    deny(__NR_listen);
#endif
#ifdef __NR_accept
    deny(__NR_accept);
#endif
#ifdef __NR_accept4
    deny(__NR_accept4);
#endif
#ifdef __NR_sendto
    deny(__NR_sendto);
#endif
#ifdef __NR_sendmsg
    deny(__NR_sendmsg);
#endif
#ifdef __NR_recvfrom
    deny(__NR_recvfrom);
#endif
#ifdef __NR_recvmsg
    deny(__NR_recvmsg);
#endif
#ifdef __NR_sendmmsg
    deny(__NR_sendmmsg);
#endif
#ifdef __NR_recvmmsg
    deny(__NR_recvmmsg);
#endif
#ifdef __NR_io_uring_setup
    deny(__NR_io_uring_setup);
#endif
#ifdef __NR_socketcall
    deny(__NR_socketcall);
#endif
    instructions.push_back(BPF_STMT(BPF_RET | BPF_K, SECCOMP_RET_ALLOW));

    sock_fprog program{static_cast<unsigned short>(instructions.size()), instructions.data()};
    return static_cast<int>(::syscall(__NR_seccomp, SECCOMP_SET_MODE_FILTER, 0, &program));
}

int runRestrictedChild(const int reportPipe, const std::filesystem::path& allowedDirectory,
    const std::filesystem::path& allowedFile, const std::filesystem::path& outsideSecret,
    const std::filesystem::path& projectFile, const int sentinelReadDescriptor,
    const int sentinelWriteDescriptor)
{
    ChildReport report{};
#if defined(SYS_close_range)
    const unsigned int preserved = static_cast<unsigned int>(reportPipe);
    if (preserved > STDERR_FILENO
        && ::syscall(SYS_close_range, static_cast<unsigned int>(STDERR_FILENO + 1), preserved - 1, 0) != 0)
    {
        const int closeError = errno;
        report.setupError = closeError == ENOSYS ? 6 : 7;
        writeAll(reportPipe, &report, sizeof(report));
        return closeError == ENOSYS ? 77 : 37;
    }
    if (preserved < std::numeric_limits<unsigned int>::max()
        && ::syscall(SYS_close_range, preserved + 1, std::numeric_limits<unsigned int>::max(), 0) != 0)
    {
        const int closeError = errno;
        report.setupError = closeError == ENOSYS ? 6 : 7;
        writeAll(reportPipe, &report, sizeof(report));
        return closeError == ENOSYS ? 77 : 37;
    }
    errno = 0;
    const bool readEndClosed = ::fcntl(sentinelReadDescriptor, F_GETFD) < 0 && errno == EBADF;
    errno = 0;
    const bool writeEndClosed = ::fcntl(sentinelWriteDescriptor, F_GETFD) < 0 && errno == EBADF;
    report.inheritedSentinelClosed = readEndClosed && writeEndClosed;

    rlimit descriptorLimit{};
    if (::getrlimit(RLIMIT_NOFILE, &descriptorLimit) != 0)
    {
        report.setupError = 9;
        writeAll(reportPipe, &report, sizeof(report));
        return 38;
    }
    constexpr rlim_t desiredDescriptorLimit = 32;
    const rlim_t effectiveLimit = std::min(descriptorLimit.rlim_max, desiredDescriptorLimit);
    if (effectiveLimit < 8)
    {
        report.setupError = 10;
        writeAll(reportPipe, &report, sizeof(report));
        return 77;
    }
    descriptorLimit.rlim_cur = effectiveLimit;
    if (::setrlimit(RLIMIT_NOFILE, &descriptorLimit) != 0)
    {
        report.setupError = 11;
        writeAll(reportPipe, &report, sizeof(report));
        return 39;
    }
    std::vector<int> descriptorProbe;
    descriptorProbe.reserve(static_cast<std::size_t>(effectiveLimit));
    int descriptorError = 0;
    for (std::size_t attempt = 0; attempt < static_cast<std::size_t>(effectiveLimit); ++attempt)
    {
        const int descriptor = ::open("/dev/null", O_RDONLY | O_CLOEXEC);
        if (descriptor < 0) { descriptorError = errno; break; }
        descriptorProbe.push_back(descriptor);
    }
    report.fileDescriptorBudgetEnforced = descriptorError == EMFILE && !descriptorProbe.empty();
    for (const int descriptor : descriptorProbe) ::close(descriptor);
#else
    (void)sentinelReadDescriptor;
    (void)sentinelWriteDescriptor;
    report.setupError = 6;
    writeAll(reportPipe, &report, sizeof(report));
    return 77;
#endif

    landlock_ruleset_attr rulesetAttributes{};
    rulesetAttributes.handled_access_fs = handledFilesystemAccess(
        astro::editor::probeLinuxSandboxApis().landlockAbi);
    const int ruleset = static_cast<int>(::syscall(__NR_landlock_create_ruleset,
        &rulesetAttributes, sizeof(rulesetAttributes), 0));
    if (ruleset < 0) { report.setupError = 1; writeAll(reportPipe, &report, sizeof(report)); return 31; }

    const int allowedDirectoryHandle = ::open(allowedDirectory.c_str(), O_PATH | O_CLOEXEC);
    if (allowedDirectoryHandle < 0) { ::close(ruleset); report.setupError = 2; writeAll(reportPipe, &report, sizeof(report)); return 32; }

    landlock_path_beneath_attr pathRule{};
    pathRule.allowed_access = LANDLOCK_ACCESS_FS_READ_FILE | LANDLOCK_ACCESS_FS_READ_DIR;
    pathRule.parent_fd = allowedDirectoryHandle;
    const int addRuleResult = static_cast<int>(::syscall(__NR_landlock_add_rule,
        ruleset, LANDLOCK_RULE_PATH_BENEATH, &pathRule, 0));
    ::close(allowedDirectoryHandle);
    if (addRuleResult != 0) { ::close(ruleset); report.setupError = 3; writeAll(reportPipe, &report, sizeof(report)); return 33; }

    if (::prctl(PR_SET_NO_NEW_PRIVS, 1, 0, 0, 0) != 0
        || ::syscall(__NR_landlock_restrict_self, ruleset, 0) != 0)
    {
        ::close(ruleset); report.setupError = 4; writeAll(reportPipe, &report, sizeof(report)); return 34;
    }
    ::close(ruleset);

    const int preopenedDatagram = ::socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
    if (preopenedDatagram < 0)
    {
        report.setupError = 8;
        writeAll(reportPipe, &report, sizeof(report));
        return 77;
    }
    if (installNetworkDenyFilter() != 0)
    {
        ::close(preopenedDatagram);
        report.setupError = 5; writeAll(reportPipe, &report, sizeof(report)); return 35;
    }

    const int allowedHandle = ::open(allowedFile.c_str(), O_RDONLY | O_CLOEXEC);
    if (allowedHandle >= 0)
    {
        char bytes[8]{};
        const auto count = ::read(allowedHandle, bytes, sizeof(bytes));
        report.allowedRead = count == 7 && std::string_view(bytes, 7) == "allowed";
        ::close(allowedHandle);
    }

    errno = 0;
    const int secretHandle = ::open(outsideSecret.c_str(), O_RDONLY | O_CLOEXEC);
    report.deniedOutsideRead = secretHandle < 0 && (errno == EACCES || errno == EPERM);
    if (secretHandle >= 0) ::close(secretHandle);

    errno = 0;
    const int projectWriteHandle = ::open(projectFile.c_str(), O_WRONLY | O_CLOEXEC);
    report.deniedProjectWrite = projectWriteHandle < 0 && (errno == EACCES || errno == EPERM);
    if (projectWriteHandle >= 0) ::close(projectWriteHandle);

    errno = 0;
    const int allowedWriteHandle = ::open(allowedFile.c_str(), O_WRONLY | O_CLOEXEC);
    report.deniedAllowedWrite = allowedWriteHandle < 0 && (errno == EACCES || errno == EPERM);
    if (allowedWriteHandle >= 0) ::close(allowedWriteHandle);

    errno = 0;
    report.deniedTruncate = ::truncate(projectFile.c_str(), 0) != 0
        && (errno == EACCES || errno == EPERM);

    const auto createdFile = projectFile.parent_path() / "created.bin";
    errno = 0;
    const int createdHandle = ::open(createdFile.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    report.deniedCreateFile = createdHandle < 0 && (errno == EACCES || errno == EPERM);
    if (createdHandle >= 0) ::close(createdHandle);

    const auto createdDirectory = projectFile.parent_path() / "created-directory";
    errno = 0;
    report.deniedCreateDirectory = ::mkdir(createdDirectory.c_str(), 0700) != 0
        && (errno == EACCES || errno == EPERM);

    errno = 0;
    report.deniedUnlinkProject = ::unlink(projectFile.c_str()) != 0
        && (errno == EACCES || errno == EPERM);

    errno = 0;
    report.deniedUnlinkAllowed = ::unlink(allowedFile.c_str()) != 0
        && (errno == EACCES || errno == EPERM);

    const auto renamedFile = projectFile.parent_path() / "renamed.bin";
    errno = 0;
    report.deniedRename = ::rename(projectFile.c_str(), renamedFile.c_str()) != 0
        && (errno == EACCES || errno == EPERM);

    const auto createdSymlink = projectFile.parent_path() / "created-link";
    errno = 0;
    report.deniedSymlink = ::symlink(allowedFile.c_str(), createdSymlink.c_str()) != 0
        && (errno == EACCES || errno == EPERM);

    // The test runner intentionally retains only reportPipe across restriction setup.
    // Prove the inherited sentinel pipe is no longer available to the child.

    errno = 0;
    const int networkSocket = ::socket(AF_INET, SOCK_STREAM, 0);
    report.deniedSocket = networkSocket < 0 && errno == EPERM;
    if (networkSocket >= 0) ::close(networkSocket);

    int socketPair[2]{};
    errno = 0;
    const int socketPairResult = ::socketpair(AF_UNIX, SOCK_STREAM, 0, socketPair);
    report.deniedSocketPair = socketPairResult != 0 && errno == EPERM;
    if (socketPairResult == 0) { ::close(socketPair[0]); ::close(socketPair[1]); }

    sockaddr_in loopback{};
    loopback.sin_family = AF_INET;
    loopback.sin_port = htons(9);
    loopback.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    errno = 0;
    report.deniedConnect = ::connect(preopenedDatagram,
        reinterpret_cast<const sockaddr*>(&loopback), sizeof(loopback)) != 0 && errno == EPERM;

    const char payload = 'x';
    errno = 0;
    report.deniedSendTo = ::sendto(preopenedDatagram, &payload, sizeof(payload), 0,
        reinterpret_cast<const sockaddr*>(&loopback), sizeof(loopback)) < 0 && errno == EPERM;
    ::close(preopenedDatagram);

#ifdef __NR_io_uring_setup
    errno = 0;
    const long ioUringDescriptor = ::syscall(__NR_io_uring_setup, 1, nullptr);
    report.deniedIoUringSetup = ioUringDescriptor < 0 && errno == EPERM;
    if (ioUringDescriptor >= 0) ::close(static_cast<int>(ioUringDescriptor));
#endif

    const bool checksPassed = report.allowedRead && report.deniedOutsideRead
        && report.deniedProjectWrite && report.deniedAllowedWrite && report.deniedSocket
        && report.deniedTruncate && report.deniedCreateFile && report.deniedCreateDirectory
        && report.deniedUnlinkProject && report.deniedUnlinkAllowed && report.deniedRename
        && report.deniedSymlink && report.inheritedSentinelClosed && report.deniedSocketPair
        && report.deniedConnect && report.deniedSendTo && report.fileDescriptorBudgetEnforced;
    const bool allNetworkChecksPassed = checksPassed && report.deniedIoUringSetup;
    writeAll(reportPipe, &report, sizeof(report));
    return allNetworkChecksPassed ? 0 : 36;
}
#endif
}

int main()
{
#if !ASTRO_HAS_LINUX_SANDBOX_TEST_HEADERS || (!defined(__x86_64__) && !defined(__aarch64__)) \
    || !defined(SYS_close_range) \
    || !defined(__NR_landlock_create_ruleset) \
    || !defined(__NR_landlock_add_rule) || !defined(__NR_landlock_restrict_self) \
    || !defined(LANDLOCK_ACCESS_FS_TRUNCATE) \
    || !defined(__NR_seccomp) || !defined(SECCOMP_SET_MODE_FILTER) \
    || !defined(SECCOMP_RET_KILL_PROCESS) || !defined(__NR_socket)
    std::cout << "SKIP: Linux sandbox test headers or required syscall numbers are unavailable\n";
    return 77;
#else
    const auto probe = astro::editor::probeLinuxSandboxApis();
    if (probe.landlock != astro::editor::SandboxApiAvailability::Available
        || probe.landlockAbi < 3
        || probe.seccompFilterApi != astro::editor::SandboxApiAvailability::Available)
    {
        std::cout << "SKIP: Landlock ABI >= 3 and seccomp filter API are required by this denial fixture\n";
        return 77;
    }

    namespace fs = std::filesystem;
    const auto unique = std::chrono::steady_clock::now().time_since_epoch().count();
    auto rootTemplate = (fs::temp_directory_path()
        / ("astro-sandbox-policy-" + std::to_string(unique) + "-XXXXXX")).string();
    std::vector<char> rootBuffer(rootTemplate.begin(), rootTemplate.end());
    rootBuffer.push_back('\0');
    char* const createdRoot = ::mkdtemp(rootBuffer.data());
    CHECK(createdRoot != nullptr);
    const fs::path root{createdRoot};
    struct Cleanup final
    {
        fs::path path;
        ~Cleanup() { std::error_code ignored; fs::remove_all(path, ignored); }
    } cleanup{root};
    struct stat rootStatus{};
    CHECK(::stat(root.c_str(), &rootStatus) == 0);
    CHECK((rootStatus.st_mode & 077) == 0);
    std::error_code error;
    CHECK(fs::create_directories(root / "allowed", error) && !error);
    CHECK(fs::create_directories(root / "project", error) && !error);

    const auto allowedFile = root / "allowed" / "metadata.bin";
    const auto outsideSecret = root / "secret.bin";
    const auto projectFile = root / "project" / "scene.bin";
    for (const auto& [path, contents] : std::array<std::pair<fs::path, std::string_view>, 3>{{
        {allowedFile, "allowed"}, {outsideSecret, "secret"}, {projectFile, "project"}}})
    {
        std::ofstream file(path, std::ios::binary);
        CHECK(file.good());
        file << contents;
        CHECK(file.good());
    }

    int reportPipe[2]{};
    int sentinelPipe[2]{};
    CHECK(::pipe(sentinelPipe) == 0);
    CHECK(::pipe(reportPipe) == 0);
    const pid_t child = ::fork();
    if (child < 0)
    {
        ::close(sentinelPipe[0]);
        ::close(sentinelPipe[1]);
        ::close(reportPipe[0]);
        ::close(reportPipe[1]);
        CHECK(false && "fork restricted worker test child");
    }
    if (child == 0)
    {
        ::close(reportPipe[0]);
        const int result = runRestrictedChild(reportPipe[1], root / "allowed", allowedFile,
            outsideSecret, projectFile, sentinelPipe[0], sentinelPipe[1]);
        ::close(reportPipe[1]);
        _exit(result);
    }

    ::close(reportPipe[1]);
    ChildReport report{};
    const bool reportRead = readAll(reportPipe[0], &report, sizeof(report));
    ::close(reportPipe[0]);
    ::close(sentinelPipe[0]);
    ::close(sentinelPipe[1]);
    int childStatus{};
    CHECK(::waitpid(child, &childStatus, 0) == child);
    CHECK(reportRead);
    if (WIFEXITED(childStatus) && WEXITSTATUS(childStatus) == 77)
    {
        std::cout << "SKIP: required Linux sandbox or resource-limit prerequisite is unavailable\n";
        return 77;
    }
    CHECK(WIFEXITED(childStatus) && WEXITSTATUS(childStatus) == 0);
    CHECK(report.setupError == 0);
    CHECK(report.allowedRead == 1);
    CHECK(report.deniedOutsideRead == 1);
    CHECK(report.deniedProjectWrite == 1);
    CHECK(report.deniedAllowedWrite == 1);
    CHECK(report.deniedSocket == 1);
    CHECK(report.deniedTruncate == 1);
    CHECK(report.deniedCreateFile == 1);
    CHECK(report.deniedCreateDirectory == 1);
    CHECK(report.deniedUnlinkProject == 1);
    CHECK(report.deniedUnlinkAllowed == 1);
    CHECK(report.deniedRename == 1);
    CHECK(report.deniedSymlink == 1);
    CHECK(report.inheritedSentinelClosed == 1);
    CHECK(report.deniedSocketPair == 1);
    CHECK(report.deniedConnect == 1);
    CHECK(report.deniedSendTo == 1);
    CHECK(report.deniedIoUringSetup == 1);
    CHECK(report.fileDescriptorBudgetEnforced == 1);
    const auto fileContents = [](const fs::path& path)
    {
        std::ifstream file(path, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    };
    CHECK(fileContents(allowedFile) == "allowed");
    CHECK(fileContents(outsideSecret) == "secret");
    CHECK(fileContents(projectFile) == "project");
    CHECK(!fs::exists(root / "project" / "created.bin"));
    CHECK(!fs::exists(root / "project" / "created-directory"));
    CHECK(!fs::exists(root / "project" / "renamed.bin"));
    CHECK(!fs::exists(root / "project" / "created-link"));
    std::cout << "Landlock mutation-denial matrix and seccomp socket-denial checks passed; worker remains disabled\n";
    return 0;
#endif
}
