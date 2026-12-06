# AstroEngine Codex MCP bridge (Stage 09.39–09.76)

This optional local process connects a Codex MCP client to the project's bounded Scene-plan and source-proposal workflows. It uses .NET BCL only and MCP JSON-RPC over stdio. It is not started by AstroEngine or Codex until the user configures it.

## Build offline on Windows

The repository's local SDK is used; no global installation or NuGet package is required:

```powershell
$sdk = (Resolve-Path 'build/04.5-dotnet-sdk').Path
& (Join-Path $sdk 'dotnet.exe') build `
  'tools/csharp/codex-mcp/AstroEngine.CodexMcp.csproj' `
  -c Release `
  --configfile 'tools/csharp/NuGet.Config'
```

The server assembly is `tools/csharp/codex-mcp/bin/Release/net10.0/AstroEngine.CodexMcp.dll`.

## Connect Codex

Codex MCP servers are configured in `~/.codex/config.toml`; a trusted project may also use `.codex/config.toml`. The current checkout has a machine-local `.codex/config.toml` (ignored by Git) that uses the repository-local .NET SDK, grants only `README.md`, `docs`, `engine`, `editor`, `tests`, and `Scripts`, and sets `default_tools_approval_mode = "prompt"`. It enables five tools, including native proposal draft creation. Live read-only `list_project_files` and bounded `read_project_files` calls from the current desktop session succeeded in 09.95 (and were previously observed in 09.86). No draft was created and no Editor Apply was performed. Do not copy this machine-specific file to another checkout. For a fresh setup, the following example starts the server from the local SDK. Replace both `C:/...` paths with absolute paths for that checkout. Every `--allow-root` must already exist inside the project.

```toml
[mcp_servers.astroengine]
command = "C:/PATH/TO/AstroEngine/build/04.5-dotnet-sdk/dotnet.exe"
args = [
  "C:/PATH/TO/AstroEngine/tools/csharp/codex-mcp/bin/Release/net10.0/AstroEngine.CodexMcp.dll",
  "--project-root", "C:/PATH/TO/AstroEngine",
  "--allow-root", "README.md",
  "--allow-root", "docs",
  "--allow-root", "engine",
  "--allow-root", "tests",
  "--allow-root", "Scripts"
]
enabled = true
enabled_tools = ["list_project_files", "read_project_files", "create_change_plan", "create_csharp_change_proposal", "create_native_optimization_proposal"]
default_tools_approval_mode = "prompt"
```

Restart/reload Codex after editing the config, then check `codex mcp list` or the Codex `/mcp` view. Do not copy this example with placeholder paths. Project-scoped settings are loaded only for a trusted project; a new thread/reload may be needed before tools appear in the desktop session. User-level Codex settings were not changed.

## Tools and limits

- `list_project_files` lists supported text-file paths under the startup-granted roots; it does not read their contents. Recursion is limited to depth 8, 256 returned files and 4096 inspected entries.
- `read_project_files` reads only explicitly named UTF-8 text files under those roots. One call accepts at most 32 files, 128 KiB per file and 512 KiB total. It rejects path traversal, Windows drive/ADS syntax, symbolic links/junctions, generated/secret paths, binary content and common credential patterns. The content scanner is heuristic, so it can miss secrets and can reject ordinary text.
- `create_change_plan` writes a new `.astro-codex-plan` under `<project>/AI/Plans`. It creates these two directories on that explicit tool call if needed, writes atomically through a unique temporary file, and never overwrites an existing plan. Its preliminary header/size check is not the authoritative plan validator.
- `create_csharp_change_proposal` writes a new inert `.astro-csharp-change` for one existing relative `.cs` file under `Scripts`. The `Scripts` directory must be explicitly granted at startup. The bridge reads that source through the same bounded path/secret policy, calculates its UTF-8 SHA-256, and binds the proposal to that exact source version. It writes only a new file under `AI/Plans`; it never modifies the script, builds it, or executes it. The Editor performs authoritative parsing, stale-source validation, diff review and separate Apply confirmation.
- `create_native_optimization_proposal` writes a new inert native optimization draft under `AI/Plans`. Version 1 accepts one `.cpp`/`.hpp` below `engine/runtime` or `engine/scene`; version 2 permits one exact old/new UTF-8 fragment pair only for `editor/main.cpp`. Version 2 reads at most 2 MiB for that exact file, still requiring the `editor` startup root, strict UTF-8, path/link and credential checks, and an exact whole-file SHA-256. Its old fragment must be nonempty and occur exactly once. Both formats are create-new, bounded, and read-only; the bridge never edits/builds/executes source. The Editor validates and shows the computed diff only.

The Editor reviews Scene plans and C# proposals through their existing explicit confirmation paths. Native optimization proposals have a separate read-only preview: the current base source is shown only after its SHA matches the proposal, beside the replacement text (for v2, the C++ reader first expands the unique anchored patch in memory). The native preview has no apply, build, or run control. The bridge cannot execute code, run a build, modify a Scene/script/native source, read outside configured roots, or access the network.

This process itself does not send files over a network. When a Codex client calls `read_project_files`, returned content enters that client's context and may be sent to its configured model service. MCP tool approval and any model data policy still apply. The bridge runs with the same OS identity as its parent; path checks are application-level controls, not an OS sandbox, and do not defend against a hostile process racing filesystem changes.

Stage 09.41 adds an offline integration check that verifies the proposal's source hash and byte count, leaves the script unchanged, rejects ungranted/traversing/missing targets, and refuses to overwrite an existing proposal. The proposal still needs Editor review and build/test evidence; the MCP bridge does not validate C# semantics.

Protocol basis: [MCP stdio transport](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports) and [MCP tools](https://modelcontextprotocol.io/specification/2025-11-25/server/tools). Codex configuration details: [OpenAI Codex MCP documentation](https://developers.openai.com/codex/extend/mcp).
## Offline Editor handoff coverage (09.52)

The Windows CTest bridge scenario now invokes the native Editor handoff harness on the exact new plan draft it created. This exercises the production project-file read policy, plan parser, typed command dry-run and review cancellation. The test confirms no authoring Scene mutation and no Apply. It is local and offline: there is no model request or live desktop MCP call. See [09.52 report](reports/09.52-mcp-plan-handoff.md).
## Confirm and Undo/Redo integration test (09.53)

The handoff integration additionally confirms a newly reviewed plan through the Editor review model and checks that one Undo restores the fixture Scene and Redo restores the planned result. This exercises the normal Editor transaction history with the bridge's actual plan output. Changes are in-memory test state only; this does not add an MCP apply capability or invoke a model. See [09.53 report](reports/09.53-mcp-plan-confirm-undo.md).

## Native optimization proposal creation (09.76)

The offline MCP integration discovers the fifth tool, creates a Unicode native proposal in a temporary project, checks byte count and hash binding, confirms the source did not change, rejects stale/path/no-op/missing/duplicate requests, and invokes the production C++ proposal reader on the generated draft. It does not call an AI model or apply/build/run code. See [09.76 report](reports/09.76-mcp-native-proposal-writer.md).

## Live read-only tool verification (09.95)

From the current desktop session, `list_project_files` returned paths limited to the configured project roots and `read_project_files` returned UTF-8 `README.md`. These calls confirm local tool routing and bounded read behavior only; they do not prove a model-generated plan, Editor preview, human confirmation, Apply, network isolation of the Codex client, or candidate execution. No file was written by these verification calls. See [09.95 report](reports/09.95-live-mcp-read-check.md).
