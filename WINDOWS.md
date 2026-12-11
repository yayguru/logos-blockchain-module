# Windows (x86_64) build of blockchain_module — unofficial

Unofficial Windows build, not an official Logos or Basecamp release and not endorsed by the Logos project.
Maintainer: OPDE.
It packages the Logos blockchain node as a Logos Basecamp module for Windows 10/11 x64
(`windows-x86_64` variant), which the official release does not ship yet.

## What is in the package

| File | Built by | Notes |
|---|---|---|
| `blockchain_module_plugin.dll` | this flake, Nix MinGW cross (`logos-module-builder` / `mkWindowsPkgs`, Qt 6.11.1, GCC 15.2) | same toolchain as Basecamp 0.4.0 for Windows |
| `logos_blockchain.dll` | `logos-blockchain` 0.4.2 `c-bindings` crate (`logos-blockchain-c`), native MSYS2 MinGW64 + Rust `x86_64-pc-windows-gnu` | C++ runtime and winpthreads linked statically, imports only Windows system DLLs |
| `libfyaml.dll` | libfyaml 0.9.6, CMake build | |

Basecamp provides Qt, OpenSSL, libstdc++/libgcc/mcfgthread, zstd etc.

## Changes against upstream

Node (`logos-blockchain` 0.4.2 — upstream release 0.4.2: during bootstrap only the local chain and the 16 highest forks keep ledger states in memory, IBD checks blocks with `has_block`, plus the 0.4.0 testnet changes — plus the Windows patches of
[logos-node-windows](https://github.com/yayguru/logos-node-windows), ported from 0.3.4):

* `tracing/src/logging/local.rs`: the rolling log file's `<prefix>.latest` symlink is not created on Windows.
  Creating a symlink needs an elevated token or Developer Mode; without it the node panicked at start
  with `os error 1314`. Basecamp always configures file logging, so every normal user hit this.
* Blend: the local-queue proposal budget fix of build 11 (pending/core/edge).
* PoW: claims left unsettled behind the node's own block are re-queued (`requeue_unsettled_claims`, ported to
  the 0.4.0 era schedule).
* C API extras for channels and SDP (`channel_ops.rs`, `sdp_ops.rs`), and a local rapidsnark build patch.
* Chain sync fixes (orphan download slot with timeouts, re-queue of failed orphans to another peer, tip poll).
* C API status queries are bounded (15 s) and `pow_claimable_rewards` always answers, so a stuck node call cannot hang the caller.
* Dropped against 0.3.4: the wallet/MMR memory fix and the leadership/epoch changes — both are upstream in 0.4.0.

Module (this repository, branch `windows-0.4.0`):

* `src/module_log.{h,cpp}` (0.4.2+windows.2): the module no longer writes to stderr from its own threads. Lines go to a bounded queue and one logger thread writes them (dropping and counting lines when stderr is not being read). Before, a stderr pipe that nobody drained blocked the node's block callback inside `fprintf` while it held the C runtime's stderr lock; the dispatch thread then blocked behind it, and the Blockchain app showed "No response from the node" for hours while the node kept running.
* `flake.nix`: exposes the `x86_64-windows` cross target; links the prebuilt MinGW node library
  (the upstream Nix node build does not cross-compile to MinGW: rapidsnark/circuits).
* libfyaml for MinGW is built with its CMake build (the autotools build cannot target MinGW), with two fixes:
  * `cmake/generate-def.cmake`: `LIBRARY libfyaml` — the generated `.def` named the module `fyaml.dll`
    while the file is `libfyaml.dll`, so the plugin imported a DLL that does not exist.
  * `patches/libfyaml-0.9.6-cxx-atomics.patch`: the 0.9.6 public headers cannot be included from C++
    with g++ (C11 `_Atomic`); C++ now maps them onto `<atomic>`. Headers only.
* `metadata.json`: Windows runtime files; libfyaml as an external library on Windows only.
* Every node call runs on a worker thread with a deadline (queries 18 s, actions 120 s). A call that does not return gives an error naming it instead of freezing the module, so the Node tab can no longer go silent for hours.
* `start()`: a relative `state.base_folder` (and the default `./state`) is resolved against the config
  file's directory, not the process cwd, via `STATE_PATH`. See the note below.
* Channel inscriptions, channel withdraw, and SDP (declaration / activity / withdrawal, plus status reads)
  are exposed through the node C API and the module. Inscribe uses a dedicated Ed25519 channel key (same
  `inscribe_key.json` shape as lxpost), estimates the fee the same way LogosMiner does (exec gas 646 +
  storage, then +12% priority), then funds and submits the signed `ChannelInscribe` transaction. A
  `dry_run` flag estimates and validates without funding or submitting.
* The Blockchain UI (`blockchain_ui`, branch `windows-0.4.1`) adds Inscribe, Channel Withdraw, and SDP
  screens. Fee preview and confirmation come before send.

## Build

```sh
# 1. node library on Windows (MSYS2 MINGW64 + rustup x86_64-pc-windows-gnu), see logos-node-windows for the toolchain
cargo build -p logos-blockchain-c --release --target x86_64-pc-windows-gnu          # dependencies
cargo rustc -p logos-blockchain-c --lib --release --target x86_64-pc-windows-gnu -- -L native=C:/lb/staticlibs
#    C:/lb/staticlibs: libstdc++.dll.a / libwinpthread.dll.a / libpthread.dll.a = copies of the STATIC .a archives
# 2. package (Linux + Nix)
nix build .#packages.x86_64-windows.lgx-portable
lgx sign result/*.lgx --key yayguru.jwk --name yayguru --url https://github.com/yayguru
```

## Install

Step-by-step user guide (download, install, back up keys, mining, stake, updating):
**[logos-blockchain-ui → WINDOWS.md](https://github.com/yayguru/logos-blockchain-ui/blob/windows-0.4.1/WINDOWS.md)**.

Short version:

1. Install Logos Basecamp for Windows (the official setup; the newest version, tested on 0.4.0 to 0.4.2-rc.1).
2. Download `blockchain_module-0.4.2-windows-x86_64.lgx` from the newest
   [module release](https://github.com/yayguru/logos-blockchain-module/releases)
   (current: [v0.4.2-windows.2](https://github.com/yayguru/logos-blockchain-module/releases/tag/v0.4.2-windows.2)) and
   `blockchain_ui-0.4.1-windows-x86_64.lgx` from the newest [UI release](https://github.com/yayguru/logos-blockchain-ui/releases)
   (current: [v0.4.1-windows.2](https://github.com/yayguru/logos-blockchain-ui/releases/tag/v0.4.1-windows.2)).
3. Basecamp → Package Manager → **Install Local Package** → the module `.lgx` first, then the UI `.lgx`.
   The first time, Basecamp shows **Trust & install** or **Trust & upgrade** for this unofficial package
   (the signer name shown is "yayguru"). That is expected for **this** build only — it is how the maintainer key is added.
   Do not Trust a package from anyone else or an unknown signer.
   After this signer is trusted: **Upgrade**, **Reinstall**, or in the Blockchain app **Settings → About → Update now**.
   **Basecamp 0.4.2 (Windows: 0.4.2-rc.1, 10.12.2026):** Package Manager refuses a local package named
   `blockchain_module` or `blockchain_ui` unless Logos signed it. Already installed copies keep loading.
   On 0.4.2 install or update with the UI release's one-click installer, **Update now**, or
   `windows/Install-LgxDirect.ps1` from the UI repo. Do not rename this package: other apps depend on
   `blockchain_module` by that name.
4. Applications → **Blockchain** → *Use an existing config* (existing node) or *Start a new node*.
5. Updating: from UI 0.4.0-windows.1 on, Blockchain app → **Update now** (banner, or Settings › About) installs a
   newer signed release in one click. By hand: **Stop Node → Reinstall module → Reinstall UI → Start Node**.

Do not install the node from Basecamp's official catalog on Windows: it has no `windows-x86_64` variant
("Package does not contain variant for platform windows-x86_64").

Notes

* **"Use an existing config" and the state folder:** a relative `state.base_folder` (and the default `./state` when the key is omitted) is resolved against the config file's directory, not Basecamp's current working directory. `logos_host` often inherits an unrelated cwd, and a cwd-relative `./state` would start a fresh chain in the wrong place. An already-absolute `state.base_folder` is left unchanged.
* **Another node on the same PC?** "Generate a new node" uses the default ports (UDP 3000, HTTP 127.0.0.1:8080).
  If a standalone node already uses them, generate the config with other ports (or edit `net_port`/blend port/`http`
  listen address in `user_config.yaml`) and use "Use an existing config".
* **After a restart** the node stays in `ProlongedBootstrapPeriod` for one hour when the config uses the
  usual 3600 s value (the v11 default; omitted in a migrated yaml, the node default is also one hour).
  Mining cannot start until the node is Online/Following. Do not shorten that period as a workaround.
* Windows Firewall asks about `logos_host.exe` on first start. Outbound works without a rule. Inbound peers
  need an allow rule for that program; on a per-user Basecamp install that change requires administrator
  rights. Without it the node still works outbound-only.

## Tested

Module v0.4.2-windows.1 (4 Dec 2026, CET): Windows 10 x64, Basecamp 0.4.0-rc.2, existing node. The exact release `.lgx` was installed with Package Manager → Reinstall (no Trust). Node Online/Following and advancing for 25 min, mining and auto-claim on, no `did not return within` errors, keys unchanged. That node was already at the chain tip, so this did not measure the faster bootstrap on Windows.


Windows 10 x64, Basecamp 0.4.0-rc.2 (per-user install, no admin), 14 Nov 2026:
package installed through Package Manager, node started from the Blockchain app,
`/cryptarchia/info` height 1811 and climbing (initial block download), `/network/info` 121 peers / 124 connections.
Also tested headless with `logosctl` 0.3.2 for Windows (install, load, generate_user_config, start).
