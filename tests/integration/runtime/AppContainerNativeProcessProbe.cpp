#include <winsock2.h>
#include <windows.h>

#include <iostream>
#include <vector>
#include <string_view>

namespace
{
bool isAppContainer()
{
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token)) return false;
    DWORD value = 0;
    DWORD bytes = 0;
    const auto ok = GetTokenInformation(token, TokenIsAppContainer, &value, sizeof(value), &bytes) != FALSE;
    CloseHandle(token);
    return ok && value != 0;
}

bool isInJob()
{
    BOOL value = FALSE;
    return IsProcessInJob(GetCurrentProcess(), nullptr, &value) != FALSE && value != FALSE;
}

bool outsideFileIsDenied(const wchar_t* path)
{
    const auto file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file != INVALID_HANDLE_VALUE)
    {
        CloseHandle(file);
        return false;
    }
    return GetLastError() == ERROR_ACCESS_DENIED;
}

bool loopbackIsDenied(const unsigned short port)
{
    WSADATA data{};
    if (WSAStartup(MAKEWORD(2, 2), &data) != 0) return false;
    const auto socketHandle = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (socketHandle == INVALID_SOCKET)
    {
        WSACleanup();
        return false;
    }
    sockaddr_in endpoint{};
    endpoint.sin_family = AF_INET;
    endpoint.sin_port = htons(port);
    endpoint.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    u_long nonBlocking = 1;
    if (ioctlsocket(socketHandle, FIONBIO, &nonBlocking) != 0)
    {
        closesocket(socketHandle);
        WSACleanup();
        return false;
    }
    auto connected = connect(socketHandle, reinterpret_cast<const sockaddr*>(&endpoint), sizeof(endpoint)) == 0;
    if (!connected && WSAGetLastError() == WSAEWOULDBLOCK)
    {
        fd_set writable{};
        FD_ZERO(&writable);
        FD_SET(socketHandle, &writable);
        timeval timeout{0, 500000};
        if (select(0, nullptr, &writable, nullptr, &timeout) > 0)
        {
            int socketError = 0;
            int errorSize = sizeof(socketError);
            connected = getsockopt(socketHandle, SOL_SOCKET, SO_ERROR,
                reinterpret_cast<char*>(&socketError), &errorSize) == 0 && socketError == 0;
        }
    }
    closesocket(socketHandle);
    WSACleanup();
    return !connected;
}

bool processCommitLimitIsEnforced(std::size_t& committedBeforeDenial)
{
    constexpr std::size_t chunkBytes = 16u * 1024u * 1024u;
    constexpr std::size_t maximumProbeBytes = 544u * 1024u * 1024u;
    constexpr std::size_t minimumObservedBytes = 384u * 1024u * 1024u;
    constexpr std::size_t configuredLimitBytes = 512u * 1024u * 1024u;
    std::vector<void*> allocations;
    DWORD denialError = ERROR_SUCCESS;
    while (committedBeforeDenial < maximumProbeBytes)
    {
        void* const allocation = VirtualAlloc(nullptr, chunkBytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!allocation)
        {
            denialError = GetLastError();
            break;
        }
        allocations.push_back(allocation);
        committedBeforeDenial += chunkBytes;
    }
    for (void* const allocation : allocations) VirtualFree(allocation, 0, MEM_RELEASE);

    return (denialError == ERROR_NOT_ENOUGH_QUOTA || denialError == ERROR_COMMITMENT_LIMIT)
        && committedBeforeDenial >= minimumObservedBytes
        && committedBeforeDenial < configuredLimitBytes;
}

bool aggregateJobCommitLimitIsEnforced(std::size_t& parentCommitted, std::size_t& childCommitted,
    DWORD& denialError)
{
    constexpr std::size_t chunkBytes = 4u * 1024u * 1024u;
    constexpr std::size_t parentTargetBytes = 448u * 1024u * 1024u;
    constexpr std::size_t minimumChildBytes = 128u * 1024u * 1024u;
    constexpr DWORD quotaExitBase = 100;
    constexpr DWORD commitExitBase = 250;
    std::vector<void*> allocations;
    while (parentCommitted < parentTargetBytes)
    {
        void* const allocation = VirtualAlloc(nullptr, chunkBytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!allocation)
        {
            denialError = GetLastError();
            break;
        }
        allocations.push_back(allocation);
        parentCommitted += chunkBytes;
    }
    if (parentCommitted != parentTargetBytes)
    {
        for (void* const allocation : allocations) VirtualFree(allocation, 0, MEM_RELEASE);
        return false;
    }

    std::wstring executable(32768, L'\0');
    const DWORD executableLength = GetModuleFileNameW(nullptr, executable.data(),
        static_cast<DWORD>(executable.size()));
    if (executableLength == 0 || executableLength >= executable.size())
    {
        for (void* const allocation : allocations) VirtualFree(allocation, 0, MEM_RELEASE);
        return false;
    }
    executable.resize(executableLength);
    std::wstring command = L"\"" + executable + L"\" --aggregate-memory-child";
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    bool enforced = false;
    if (CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
            CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process))
    {
        CloseHandle(process.hThread);
        if (WaitForSingleObject(process.hProcess, 5000) == WAIT_OBJECT_0)
        {
            DWORD exitCode = 0;
            if (GetExitCodeProcess(process.hProcess, &exitCode)
                && ((exitCode >= quotaExitBase && exitCode < quotaExitBase + 128)
                    || (exitCode >= commitExitBase && exitCode < commitExitBase + 128)))
            {
                const bool quotaDenied = exitCode < commitExitBase;
                childCommitted = static_cast<std::size_t>(exitCode
                    - (quotaDenied ? quotaExitBase : commitExitBase)) * chunkBytes;
                denialError = quotaDenied ? ERROR_NOT_ENOUGH_QUOTA : ERROR_COMMITMENT_LIMIT;
                enforced = childCommitted >= minimumChildBytes && childCommitted < 512u * 1024u * 1024u;
            }
        }
        else
        {
            TerminateProcess(process.hProcess, 1);
            WaitForSingleObject(process.hProcess, 2000);
        }
        CloseHandle(process.hProcess);
    }
    else
    {
        denialError = GetLastError();
    }
    for (void* const allocation : allocations) VirtualFree(allocation, 0, MEM_RELEASE);
    return enforced;
}

int aggregateMemoryChild()
{
    constexpr std::size_t chunkBytes = 4u * 1024u * 1024u;
    constexpr std::size_t maximumBytes = 512u * 1024u * 1024u;
    constexpr DWORD quotaExitBase = 100;
    constexpr DWORD commitExitBase = 250;
    std::vector<void*> allocations;
    std::size_t committed = 0;
    DWORD denialError = ERROR_SUCCESS;
    while (committed < maximumBytes)
    {
        void* const allocation = VirtualAlloc(nullptr, chunkBytes, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        if (!allocation)
        {
            denialError = GetLastError();
            break;
        }
        allocations.push_back(allocation);
        committed += chunkBytes;
    }
    const DWORD exitBase = denialError == ERROR_NOT_ENOUGH_QUOTA ? quotaExitBase
        : denialError == ERROR_COMMITMENT_LIMIT ? commitExitBase : 0;
    const DWORD exitCode = exitBase != 0 && committed < maximumBytes
        ? exitBase + static_cast<DWORD>(committed / chunkBytes) : 2;
    for (void* const allocation : allocations) VirtualFree(allocation, 0, MEM_RELEASE);
    return static_cast<int>(exitCode);
}

bool activeProcessLimitIsEnforced(std::size_t& childrenStarted, DWORD& denialError)
{
    constexpr std::size_t maximumChildrenToProbe = 12;
    std::wstring executable(32768, L'\0');
    const DWORD executableLength = GetModuleFileNameW(nullptr, executable.data(),
        static_cast<DWORD>(executable.size()));
    if (executableLength == 0 || executableLength >= executable.size()) return false;
    executable.resize(executableLength);

    std::vector<HANDLE> children;
    for (; childrenStarted < maximumChildrenToProbe;)
    {
        std::wstring command = L"\"" + executable + L"\" --process-limit-sleeper";
        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(executable.c_str(), command.data(), nullptr, nullptr, FALSE,
                CREATE_SUSPENDED | CREATE_NO_WINDOW, nullptr, nullptr, &startup, &process))
        {
            denialError = GetLastError();
            break;
        }
        CloseHandle(process.hThread);
        children.push_back(process.hProcess);
        ++childrenStarted;
    }

    bool childrenTerminated = true;
    for (const HANDLE child : children)
    {
        if (!TerminateProcess(child, 1) || WaitForSingleObject(child, 2000) != WAIT_OBJECT_0)
            childrenTerminated = false;
        CloseHandle(child);
    }

    return childrenTerminated && denialError == ERROR_NOT_ENOUGH_QUOTA
        && childrenStarted > 0 && childrenStarted < maximumChildrenToProbe;
}
}

int wmain(const int argumentCount, wchar_t** arguments)
{
    if (argumentCount == 2 && std::wstring_view(arguments[1]) == L"--aggregate-memory-child")
        return aggregateMemoryChild();
    if (argumentCount == 2 && std::wstring_view(arguments[1]) == L"--hang")
    {
        std::cout << "NATIVE_CHILD_HANG_READY" << std::endl;
        Sleep(INFINITE);
        return 2;
    }
    if (argumentCount == 2 && std::wstring_view(arguments[1]) == L"--process-limit-sleeper")
    {
        Sleep(INFINITE);
        return 2;
    }
    if (argumentCount != 4 || std::wstring_view(arguments[1]) != L"--probe")
    {
        std::cerr << "usage: --probe <outside-file> <loopback-port>" << std::endl;
        return 2;
    }
    wchar_t* end = nullptr;
    const auto parsedPort = std::wcstoul(arguments[3], &end, 10);
    if (end == arguments[3] || *end != L'\0' || parsedPort == 0 || parsedPort > 65535) return 2;

    const auto appContainer = isAppContainer();
    const auto inJob = isInJob();
    const auto fileDenied = outsideFileIsDenied(arguments[2]);
    const auto networkDenied = loopbackIsDenied(static_cast<unsigned short>(parsedPort));
    std::size_t committedBeforeDenial = 0;
    const auto memoryLimitEnforced = processCommitLimitIsEnforced(committedBeforeDenial);
    std::size_t childrenStarted = 0;
    DWORD processLimitDenialError = ERROR_SUCCESS;
    const auto activeProcessLimitEnforced = activeProcessLimitIsEnforced(
        childrenStarted, processLimitDenialError);
    std::size_t aggregateParentCommitted = 0;
    std::size_t aggregateChildCommitted = 0;
    DWORD aggregateDenialError = ERROR_SUCCESS;
    const auto aggregateMemoryLimitEnforced = aggregateJobCommitLimitIsEnforced(
        aggregateParentCommitted, aggregateChildCommitted, aggregateDenialError);
    std::cout << "{\"status\":\"probe\",\"appContainer\":" << (appContainer ? "true" : "false")
        << ",\"job\":" << (inJob ? "true" : "false")
        << ",\"outsideFileDenied\":" << (fileDenied ? "true" : "false")
        << ",\"networkDenied\":" << (networkDenied ? "true" : "false")
        << ",\"memoryLimitEnforced\":" << (memoryLimitEnforced ? "true" : "false")
        << ",\"committedBeforeDenialBytes\":" << committedBeforeDenial
        << ",\"activeProcessLimitEnforced\":" << (activeProcessLimitEnforced ? "true" : "false")
        << ",\"childrenStartedBeforeDenial\":" << childrenStarted
        << ",\"processLimitDenialError\":" << processLimitDenialError
        << ",\"aggregateLimitEnforced\":" << (aggregateMemoryLimitEnforced ? "true" : "false")
        << ",\"aggregateParentCommittedBytes\":" << aggregateParentCommitted
        << ",\"aggregateChildCommittedBytes\":" << aggregateChildCommitted
        << ",\"aggregateDenialError\":" << aggregateDenialError << '}' << std::endl;
    return appContainer && inJob && fileDenied && networkDenied && memoryLimitEnforced
        && activeProcessLimitEnforced && aggregateMemoryLimitEnforced ? 0 : 1;
}
