#include "astro/ai/CodexProjectFiles.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <system_error>
#include <vector>

namespace
{
int failures = 0;
void check(const bool condition, const char* message)
{
    if (!condition) { std::cerr << "FAIL: " << message << '\n'; ++failures; }
}

class TemporaryProject final
{
public:
    TemporaryProject()
    {
        auto base = std::filesystem::temp_directory_path();
        for (int attempt = 0; attempt < 20; ++attempt)
        {
            const auto stamp = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())
                + "-" + std::to_string(attempt);
            container = base / ("AstroAI-09.16-" + stamp);
            std::error_code error;
            if (!std::filesystem::create_directory(container, error) || error) continue;
            created = true;
            root = container / "Project";
            outsideRoot = container / "External";
            if (std::filesystem::create_directory(root, error) && !error) return;
            std::filesystem::remove_all(container, error);
            created = false;
        }
    }

    ~TemporaryProject()
    {
        if (created)
        {
            std::error_code error;
            std::filesystem::remove_all(container, error);
        }
    }

    bool valid() const { return !root.empty() && std::filesystem::is_directory(root); }

    bool write(const std::filesystem::path& relative, const std::string& contents) const
    {
        std::error_code error;
        std::filesystem::create_directories((root / relative).parent_path(), error);
        if (error) return false;
        std::ofstream output(root / relative, std::ios::binary);
        output.write(contents.data(), static_cast<std::streamsize>(contents.size()));
        return static_cast<bool>(output);
    }

    std::filesystem::path root;
    std::filesystem::path outsideRoot;
    std::filesystem::path container;
    bool created = false;
};
}

int main()
{
    using namespace astro::ai;
    TemporaryProject project;
    check(project.valid(), "create unique temporary Unicode project root");
    if (!project.valid()) return EXIT_FAILURE;

    const auto sourcePath = std::filesystem::path(std::u8string{u8"Scripts/Сцена.cs"});
    const std::string sourceText = "// Пример UTF-8\nclass Scene {}\n";
    check(project.write(sourcePath, sourceText), "write a UTF-8 project source fixture");
    check(project.write("Scripts/Second.cs", "class Second {}\n"), "write a second source fixture");
    check(project.write("Scripts/SmallA.txt", "123"), "write first aggregate budget fixture");
    check(project.write("Scripts/SmallB.txt", "456"), "write second aggregate budget fixture");
    check(project.write("Scripts/Large.cs", "123456"), "write a bounded-size fixture");
    check(project.write("Scripts/Binary.cs", std::string("a\0b", 3)), "write binary fixture");
    check(project.write("Scripts/InvalidUtf8.cs", std::string("\xc0\xaf", 2)), "write malformed UTF-8 fixture");
    check(project.write("Scripts/EmbeddedSecret.cs", "const string api_key = \"synthetic_fixture_value_12345\";\n"),
        "write an embedded credential fixture under a granted root");
    check(project.write("Scripts/PlaceholderConfig.cs", "const string api_key = \"YOUR_API_KEY_HERE\";\n"),
        "write a non-secret placeholder fixture under a granted root");
    check(project.write("Scripts/PrivateKey.cs", "-----BEGIN OPENSSH PRIVATE KEY-----\nfixture\n"),
        "write a private-key marker fixture under a granted root");
    const std::string providerToken = "const string token = \"ghp_" + std::string(24, 'a') + "\";\n";
    check(project.write("Scripts/ProviderToken.cs", providerToken),
        "write a common provider-token fixture under a granted root");
    check(project.write("Scripts/.env", "API_KEY=test"), "write a denied environment file inside the granted root");
    check(project.write("Scripts/.git/config", "remote = private"), "write denied repository metadata inside the granted root");
    check(project.write("Scripts/build/generated.txt", "generated"), "write a denied build file inside the granted root");
    check(project.write("Scripts/Secrets/API-Token.txt", "not for model"), "write a denied secret inside the granted root");
    check(project.write("Scenes/Hidden.astro-scene", "scene"), "write an ungranted project file");

    CodexProjectReadPolicy policy;
    policy.allowedRoots = {"Scripts"};
    const auto read = readCodexProjectFiles(project.root, {sourcePath}, policy);
    check(read && read.value().size() == 1, "read one explicitly requested file under a granted root");
    if (read && read.value().size() == 1)
    {
        check(read.value()[0].utf8Contents == sourceText, "preserve UTF-8 file contents exactly");
        check(read.value()[0].relativePathUtf8 == "Scripts/Сцена.cs", "report canonical relative UTF-8 path");
    }

    check(!readCodexProjectFiles(project.root, {"Scenes/Hidden.astro-scene"}, policy),
        "deny project files outside explicitly granted roots");
    check(!readCodexProjectFiles(project.root, {"Scripts/Secrets/API-Token.txt"}, policy),
        "deny sensitive paths even beneath a granted root");
    check(!readCodexProjectFiles(project.root, {"Scripts/.env"}, policy),
        "deny environment files even beneath a granted root");
    check(!readCodexProjectFiles(project.root, {"Scripts/.git/config"}, policy),
        "deny repository metadata even beneath a granted root");
    check(!readCodexProjectFiles(project.root, {"Scripts/build/generated.txt"}, policy),
        "deny generated build directories even beneath a granted root");
    check(!readCodexProjectFiles(project.root, {"Scripts/.env"}, CodexProjectReadPolicy{{"."}}),
        "deny a request to grant the entire project root");
    check(!readCodexProjectFiles(project.root, {"Scripts/../Secrets/API-Token.txt"}, policy),
        "reject parent traversal before file access");
    check(!readCodexProjectFiles(project.root, {project.root / sourcePath}, policy),
        "reject absolute paths");
    check(!readCodexProjectFiles(project.root, {sourcePath, sourcePath}, policy),
        "reject duplicate requests");
    check(!readCodexProjectFiles(project.root, {sourcePath}, CodexProjectReadPolicy{}),
        "default-deny reads without granted roots");

    auto perFileLimit = policy;
    perFileLimit.maxFileBytes = 5;
    perFileLimit.maxTotalBytes = 5;
    check(!readCodexProjectFiles(project.root, {"Scripts/Large.cs"}, perFileLimit),
        "enforce a per-file byte limit");

    auto aggregateLimit = policy;
    aggregateLimit.maxFileBytes = 4;
    aggregateLimit.maxTotalBytes = 5;
    check(!readCodexProjectFiles(project.root, {"Scripts/SmallA.txt", "Scripts/SmallB.txt"}, aggregateLimit),
        "enforce an aggregate byte limit across requested files");
    check(!readCodexProjectFiles(project.root, {"Scripts/Second.cs"}, CodexProjectReadPolicy{{"Scripts"}, 129}),
        "reject a policy that exceeds the hard file-count limit");
    check(!readCodexProjectFiles(project.root, {"Scripts/Binary.cs"}, policy),
        "reject binary files");
    check(!readCodexProjectFiles(project.root, {"Scripts/InvalidUtf8.cs"}, policy),
        "reject malformed UTF-8");
    const auto rejectedSecret = readCodexProjectFiles(project.root, {"Scripts/EmbeddedSecret.cs"}, policy);
    check(!rejectedSecret && rejectedSecret.error().message.find("synthetic_fixture_value_12345") == std::string::npos,
        "deny credential-like assignments without echoing their contents");
    check(static_cast<bool>(readCodexProjectFiles(project.root, {"Scripts/PlaceholderConfig.cs"}, policy)),
        "allow obvious placeholder values while screening credential-like assignments");
    check(!readCodexProjectFiles(project.root, {"Scripts/PrivateKey.cs"}, policy),
        "deny private-key material in otherwise allowed text files");
    check(!readCodexProjectFiles(project.root, {"Scripts/ProviderToken.cs"}, policy),
        "deny recognized provider-token prefixes in otherwise allowed source files");

    check(std::filesystem::create_directory(project.outsideRoot), "create isolated outside-project fixture directory");
    const auto outside = project.outsideRoot / "outside-secret.txt";
    {
        std::ofstream output(outside, std::ios::binary);
        output << "outside";
    }
    std::error_code symlinkError;
    std::filesystem::create_symlink(outside, project.root / "Scripts" / "outside-link.txt", symlinkError);
    if (!symlinkError)
        check(!readCodexProjectFiles(project.root, {"Scripts/outside-link.txt"}, policy),
            "reject an allowed-root symlink that resolves outside the project");
    else
        std::cout << "SKIP DETAIL: symlink escape test could not create a symlink on this host\n";
    std::error_code cleanupError;
    std::filesystem::remove(outside, cleanupError);

    if (failures != 0) return EXIT_FAILURE;
    std::cout << "Codex project file permission checks passed\n";
    return EXIT_SUCCESS;
}
